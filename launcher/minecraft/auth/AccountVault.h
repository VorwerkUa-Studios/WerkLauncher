#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

/**
 * @brief Bitwarden-grade authenticated encryption (AES-256-GCM) for accounts.json.
 *
 * - Generates a fresh 256-bit Data Encryption Key (DEK) and 96-bit random nonce per save.
 * - Wraps the DEK with OS-level user protection (Windows DPAPI CryptProtectData, or
 *   0600 per-user keyfile on POSIX).
 * - Binds header metadata via Additional Authenticated Data (AAD) to prevent tampering
 *   or downgrade attacks.
 * - Securely wipes sensitive key and plaintext buffers from memory after use.
 */
class AccountVault {
public:
  static constexpr int FORMAT_VERSION = 4;

  static bool encrypt(const QByteArray &plaintext, QJsonObject &outVault,
                      QString *errorOut = nullptr);

  static bool decrypt(const QJsonObject &vault, QByteArray &outPlaintext,
                      QString *errorOut = nullptr);

  static void secureWipe(QByteArray &buf);
  static void secureWipe(QString &str);
};
