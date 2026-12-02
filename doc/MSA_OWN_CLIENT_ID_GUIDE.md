# Гайд: Власний Microsoft Azure Client ID для WerkLauncher (відв'язка від Prism Launcher)

Зараз у [CMakeLists.txt](file:///CMakeLists.txt#L217) вказаний публічний Client ID Prism Launcher:
```cmake
set(Launcher_MSA_CLIENT_ID "c36a9fb6-4f2a-41ff-90bd-ae7cc92031eb")
```

Нижче — покрокова інструкція, як створити власний застосунок у Microsoft Entra ID (Azure) і чому авторизація Minecraft може не працювати без додаткового схвалення від Microsoft/Mojang.

---

## Крок 1. Реєстрація застосунку в Microsoft Entra (Azure Portal)

1. Перейдіть на [portal.azure.com](https://portal.azure.com/) (можна увійти звичайним особистим Microsoft акаунтом).
2. Відкрийте **Microsoft Entra ID** -> **App registrations** -> **New registration**.
3. Заповніть форму:
   - **Name**: `WerkLauncher` (або ваша назва).
   - **Supported account types**: обов'язково виберіть **Personal Microsoft accounts only** (інакше `/consumers/oauth2/v2.0/authorize` у `MSAStep.cpp` не прийме логін!).
   - **Redirect URI**:
     - Platform: **Mobile and desktop applications** (або Public client/native)
     - URI: `http://localhost` (у `MSAStep.cpp` використовується `QOAuthHttpServerReplyHandler(0, this)`, який слухає випадковий порт на `127.0.0.1` / `localhost` — Azure для native-клієнтів дозволяє будь-який порт при `http://localhost`).
4. Натисніть **Register**.
5. На сторінці **Overview** скопіюйте **Application (client) ID** (UUID вигляду `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`).

---

## Крок 2. Налаштування Authentication

1. У меню застосунку відкрийте **Authentication**.
2. Переконайтеся, що в секції **Mobile and desktop applications** додано `http://localhost`.
3. У секції **Advanced settings**:
   - **Allow public client flows**: встановіть **Yes** -> **Save**.
4. У **Certificates & secrets** НЕ створюйте Client Secret (лаунчер — public client, без секрету).

---

## Крок 3. Запит на доступ до Minecraft / Xbox Live API (Критично!)

> [!IMPORTANT]
> Навіть правильно створений Azure App **не зможе** отримати Minecraft-токен (`MinecraftStep` / `XboxUserStep` поверне `401` або `AADSTS650057`), поки Microsoft/Mojang не додадуть ваш `Client ID` у білий список для `XboxLive.SignIn` та Minecraft Services!
> Саме через це власні Client ID часто "відвалюються" при першій спробі відв'язатися від Prism Launcher.

1. Заповніть офіційну форму **Minecraft API Access Request** від Mojang / Microsoft:
   - Актуальне посилання: [aka.ms/minecraft-api-access](https://aka.ms/minecraft-api-access) (або форма в документації Xbox/Minecraft Services).
2. У формі вкажіть:
   - Ваш **Azure Application (Client) ID**.
   - Назву лаунчера (`WerkLauncher`), посилання на репозиторій/сайт.
   - Призначення: Custom Minecraft launcher authentication (`XboxLive.SignIn`, `XboxLive.offline_access`).
3. Очікуйте схвалення на пошту (зазвичай від кількох днів до кількох тижнів).

---

## Крок 4. Підстановка в код WerkLauncher

Після схвалення замініть рядок у [CMakeLists.txt](file:///CMakeLists.txt#L217):
```cmake
set(Launcher_MSA_CLIENT_ID "ВАШ-НОВИЙ-CLIENT-ID")
```
Або передавайте при збірці через CMake:
```bat
cmake -S . -B out/build/x64-Release -DLauncher_MSA_CLIENT_ID="ВАШ-НОВИЙ-CLIENT-ID" ...
```
Перевірте логін у `MSAStep`:
- Endpoint авторизації: `https://login.microsoftonline.com/consumers/oauth2/v2.0/authorize`
- Endpoint токена: `https://login.microsoftonline.com/consumers/oauth2/v2.0/token`
- Scope: `XboxLive.SignIn XboxLive.offline_access`
