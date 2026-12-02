# Розгортання `werk-yggdrasil` на Oracle Cloud (HTTPS + Hardened Rust Server)

Цей гайд описує розгортання нового, захищеного сервера авторизації та скінів `werk-yggdrasil` (написаного на Rust) на Oracle Cloud VM (ARM64 Ampere A1 або AMD x86_64).

## 1. Що змінено порівняно зі старим `yggdrasil_server.py`
- **Паролі**: Argon2id (64 MiB, 3 ітерації) замість `SHA-256(salt + password)`.
- **Токени в БД**: у SQLite (режим WAL) зберігаються лише **SHA-256 геші** токенів (`sessions`), підтримується багатосесійність (до 10 пристроїв), ротація токенів при `/refresh` та `/invalidate` / `/signout`.
- **Скіни**: сувора валідація PNG (перевірка сигнатури, IHDR, декодування кадру, дозволені розміри `64x32`, `64x64` або HD кратні 1:1 / 2:1, ліміт 512 KiB), захист від Path Traversal.
- **Підпис текстур**: автоматично генерується **RSA-4096** ключ (`signing_key.pem`, права `0600`), яким підписуються `textures` у відповідях для `authlib-injector` і Minecraft-серверів.
- **Мультиплеєр**: реалізовано повний `SessionServer` (`/join`, `/hasJoined`, `/profile/:uuid`).
- **Rate Limiting**: лімітер запитів по IP та по нікнейму на `/authenticate` і `/register`.
- **Адмін-статистика**: захищений ендпоінт `GET /api/admin/stats` (для вашого майбутнього сайту/адмін-панелі).

---

## 2. Налаштування Oracle Cloud VM та Firewall

1. В **Oracle Cloud Console** -> **Networking** -> **Virtual Cloud Networks** -> ваша VCN -> **Security Lists** -> **Ingress Rules**:
   Додайте правила для TCP портів **80** та **443** з джерелом `0.0.0.0/0`.
2. На самій VM (Ubuntu / Oracle Linux) відкрийте порти у локальному фаєрволі:
   ```bash
   sudo iptables -I INPUT 6 -m state --state NEW -p tcp --dport 80 -j ACCEPT
   sudo iptables -I INPUT 6 -m state --state NEW -p tcp --dport 443 -j ACCEPT
   sudo netfilter-persistent save   # або firewall-cmd --permanent --add-service={http,https} && sudo firewall-cmd --reload
   ```
3. Направте ваш домен (наприклад `auth.yourdomain.com`) A-записом на публічну IP-адресу Oracle VM.

---

## 3. Запуск через Docker Compose + Caddy (Рекомендовано)

Caddy автоматично отримає та оновлюватиме SSL-сертифікат Let's Encrypt (TLS 1.2 / 1.3).

```bash
cd server/werk-yggdrasil

# 1. Згенеруйте надійний токен для адмін-статистики
export ADMIN_API_TOKEN=$(openssl rand -hex 32)
echo "ADMIN_API_TOKEN=$ADMIN_API_TOKEN" > .env
chmod 600 .env

# 2. Вкажіть ваш домен у Caddyfile та docker-compose.yml (замініть auth.yourdomain.com)
# 3. Запустіть
docker compose up -d --build
```

Перевірка:
```bash
curl -s https://auth.yourdomain.com/health
# {"status":"ok"}

curl -s https://auth.yourdomain.com/
# Поверне meta, skinDomains, signaturePublickey
```

---

## 4. Адмін-статистика (`GET /api/admin/stats`)

Щоб отримати статистику для сайту або адмін-бота (ніколи не світьте `ADMIN_API_TOKEN` у фронтенд-коді браузера, викликайте лише з бекенду сайту!):

```bash
curl -s -H "Authorization: Bearer $ADMIN_API_TOKEN" https://auth.yourdomain.com/api/admin/stats
```

Приклад відповіді:
```json
{
  "total_users": 142,
  "users_with_skins": 98,
  "total_skins_uploaded": 310,
  "active_sessions": 85,
  "active_users_24h": 41,
  "active_users_7d": 103,
  "new_users_24h": 5,
  "new_users_7d": 24,
  "online_join_sessions": 3,
  "uptime_seconds": 86420
}
```

---

## 5. Підключення WerkLauncher до Oracle-сервера

У коді лаунчера адреса за замовчуванням задається в одному місці:
- [AccountData.cpp](file:///launcher/minecraft/auth/AccountData.cpp) -> `AccountData::defaultSyncUrl()`

Замініть URL на ваш домен (наприклад `https://auth.yourdomain.com/api/yggdrasil`), або задайте `GlobalSkinSyncUrl` у налаштуваннях лаунчера. Лаунчер автоматично блокує небезпечні `http://` адреси для віддалених серверів.
