<div align="center">
  <br>
  <img src="branding/logo.svg" alt="WerkLauncher Logo" width="128">
  <h1>WerkLauncher</h1>
  <p><i>A Modern, High-Performance, and Heavily Customized Minecraft Launcher</i></p>

  [![Build](https://github.com/VorwerkUa-Studios/WerkLauncher/actions/workflows/build.yml/badge.svg)](https://github.com/VorwerkUa-Studios/WerkLauncher/actions)
  [![Release](https://img.shields.io/github/v/release/VorwerkUa-Studios/WerkLauncher?label=Latest&color=2ecc71)](https://github.com/VorwerkUa-Studios/WerkLauncher/releases/latest)
  [![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](COPYING.md)
  [![Discord](https://img.shields.io/badge/Discord-Join%20Server-5865F2?logo=discord&logoColor=white)](https://discord.gg/PmkmWHRW8G)
</div>

<hr>

## 🌐 Language / Мова
[English](#-english-description) | [Українська](#-український-опис)

<hr>

## 🇺🇸 English Description

**WerkLauncher** is a performance-oriented, customized fork of [MultiMC](https://multimc.org/) built for users who want a sleeker interface, native OS integration, and seamless support for custom authentication and skin systems.

### 📥 Downloads
Grab the latest installer from [**GitHub Releases**](https://github.com/VorwerkUa-Studios/WerkLauncher/releases/latest):
- **Windows**: `WerkLauncher_Setup_*.exe`
- **Linux (Debian/Ubuntu)**: `werklauncher_*_amd64.deb`
- **Linux (Universal)**: `WerkLauncher-*-x86_64.AppImage`
- Checksums: `SHA256SUMS.txt`

### ✨ Key Features
- **Modern UI Experience**:
  - **Native Custom Title Bar**: Supports Windows **Aero Snap**, high-DPI scaling, and native dragging on Linux/macOS.
  - **Dynamic Theming**: Interface adapts smoothly to Dark, Fusion, and Bright modes with consistent branding.
  - **Optimized Layout**: Smart `instanceToolBar` replaces the bulky side panel and appears only when needed.
- **Advanced Authentication**:
  - **Modern MSA Flow**: Browser-based OAuth Authorization Code flow for Microsoft Accounts (migrated from legacy Device Flow).
  - **Custom Ecosystem**: Built-in support for **Minecraft Skin System Server (MSSS)** with Yggdrasil API and RSA key handling.
- **Performance & Automation**:
  - Accelerated instance grid rendering.
  - Automated Inno Setup, `.deb`, and `AppImage` builds via GitHub Actions.

### 🛠️ Building from Source
#### Windows (Recommended)
Uses `Ninja` and `vcpkg` for fast builds.
```bash
cmake -S . -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=[path/to/vcpkg.cmake]
cmake --build build
```

<hr>

## 🇺🇦 Український опис

**WerkLauncher** — це сучасний, оптимізований форк лаунчера [MultiMC](https://multimc.org/) від команди **VorwerkUa Studios**. Він поєднує стабільність оригіналу з оновленим дизайном та інтеграцією в екосистему кастомних серверів.

### 📥 Завантаження
Останню версію завжди можна завантажити на сторінці [**GitHub Releases**](https://github.com/VorwerkUa-Studios/WerkLauncher/releases/latest):
- **Windows**: `WerkLauncher_Setup_*.exe`
- **Linux (Debian/Ubuntu)**: `werklauncher_*_amd64.deb`
- **Linux (Універсальний)**: `WerkLauncher-*-x86_64.AppImage`
- Контрольні суми: `SHA256SUMS.txt`

### ✨ Ключові особливості
- **Сучасний інтерфейс**:
  - **Кастомний заголовок вікна**: Підтримка **Windows Aero Snap**, нативного перетягування та коректного масштабування на HiDPI/4K моніторах.
  - **Динамічні теми**: Підтримка Dark, Fusion та Bright тем в єдиному стилі бренду.
  - **Розумна панель інструментів**: Компактний `instanceToolBar`, який з’являється лише тоді, коли вибрано збірку.
- **Сучасна авторизація**:
  - **Microsoft Accounts**: Браузерний Authorization Code Flow замість застарілого Device Flow.
  - **Інтеграція MSSS**: Вбудована підтримка кастомної системи скінів через Yggdrasil API.
- **Швидкість і CI/CD**:
  - Оптимізований рендеринг сітки збірок.
  - Автоматична збірка інсталяторів у GitHub Actions.

### 🛠️ Як зібрати проєкт
#### Windows
```bash
# Debug версія:
build_multimc.bat

# Релізна версія:
build_release.bat
```

<hr>

<div align="center">
  <p>Made with ❤️ by <b>VorwerkUa Studios</b></p>
  <p><i>Licensed under Apache 2.0. See <a href="COPYING.md">COPYING.md</a> for more details.</i></p>
</div>
