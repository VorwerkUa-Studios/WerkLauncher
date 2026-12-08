# Security Policy

## Supported Versions

Security fixes and signed releases are provided for the latest minor release of **WerkLauncher**.

| Version | Supported |
| --- | --- |
| Latest release (`v1.1.x`) | Yes |
| Older releases | No |

## Reporting a Vulnerability

If you discover a security vulnerability (for example, in OAuth token handling, updater verification, archive extraction, or native process execution), please **do not** open a public issue with exploit details.

Instead:
- Use GitHub **Private Vulnerability Reporting** (Security tab -> Report a vulnerability), or
- Contact the maintainers directly via the project Discord listed in `README.md`.

Please include steps to reproduce, affected version/platform, and potential impact. We aim to acknowledge reports within 72 hours.

## Privacy & Authentication Transparency

- **Microsoft Account (MSA) Login:** Authentication uses the official browser-based OAuth 2.0 Authorization Code flow. Credentials are entered directly on Microsoft's login page; WerkLauncher only stores OAuth/Minecraft session tokens locally in the user's launcher configuration directory.
- **Custom Auth / Skin Systems (MSSS / Yggdrasil):** Only communicated with endpoints explicitly configured by the user or instance.
- **Telemetry:** WerkLauncher does not collect hidden analytics or send background telemetry outside explicit update checks against GitHub Releases (`VorwerkUa-Studios/WerkLauncher`).

## Build Verification & Code Signing

- Official release binaries are built exclusively via public GitHub Actions workflows in `.github/workflows/build.yml`.
- Every release publishes `SHA256SUMS.txt` along with GitHub Build Provenance Attestations (SLSA provenance via Sigstore), verifiable with:
  ```bash
  gh attestation verify <downloaded-file> --repo VorwerkUa-Studios/WerkLauncher
  ```
- Windows code signing via **SignPath Foundation** is integrated in CI (activated once `SIGNPATH_ENABLED=true` and SignPath Foundation approval is completed).
