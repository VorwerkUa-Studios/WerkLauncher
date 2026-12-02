#include "AccountVault.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <cstring>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <dpapi.h>
#else
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

namespace {

constexpr int kKeySize = 32;   // AES-256
constexpr int kNonceSize = 12; // 96-bit GCM nonce
constexpr int kTagSize = 16;   // 128-bit GCM auth tag

QByteArray buildAad(const QString &cipher, const QString &kdf) {
  return QString("WerkLauncher-Vault-v%1|%2|%3")
      .arg(AccountVault::FORMAT_VERSION)
      .arg(cipher, kdf)
      .toUtf8();
}

#ifdef Q_OS_WIN

bool randomBytes(QByteArray &out, int len) {
  out.resize(len);
  NTSTATUS status = BCryptGenRandom(
      nullptr, reinterpret_cast<PUCHAR>(out.data()),
      static_cast<ULONG>(len), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
  return BCRYPT_SUCCESS(status);
}

bool dpapiProtect(const QByteArray &plainKey, QByteArray &outWrapped) {
  DATA_BLOB inBlob{};
  inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(plainKey.data()));
  inBlob.cbData = static_cast<DWORD>(plainKey.size());

  const char kEntropy[] = "WerkLauncher-AccountVault-v4";
  DATA_BLOB entropyBlob{};
  entropyBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(kEntropy));
  entropyBlob.cbData = static_cast<DWORD>(sizeof(kEntropy) - 1);

  DATA_BLOB outBlob{};
  if (!CryptProtectData(&inBlob, L"WerkLauncher Account Vault", &entropyBlob,
                        nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
                        &outBlob)) {
    return false;
  }

  outWrapped = QByteArray(reinterpret_cast<const char *>(outBlob.pbData),
                          static_cast<int>(outBlob.cbData));
  SecureZeroMemory(outBlob.pbData, outBlob.cbData);
  LocalFree(outBlob.pbData);
  return true;
}

bool dpapiUnprotect(const QByteArray &wrappedKey, QByteArray &outPlainKey) {
  DATA_BLOB inBlob{};
  inBlob.pbData =
      reinterpret_cast<BYTE *>(const_cast<char *>(wrappedKey.data()));
  inBlob.cbData = static_cast<DWORD>(wrappedKey.size());

  const char kEntropy[] = "WerkLauncher-AccountVault-v4";
  DATA_BLOB entropyBlob{};
  entropyBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(kEntropy));
  entropyBlob.cbData = static_cast<DWORD>(sizeof(kEntropy) - 1);

  DATA_BLOB outBlob{};
  if (!CryptUnprotectData(&inBlob, nullptr, &entropyBlob, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
    return false;
  }

  outPlainKey = QByteArray(reinterpret_cast<const char *>(outBlob.pbData),
                           static_cast<int>(outBlob.cbData));
  SecureZeroMemory(outBlob.pbData, outBlob.cbData);
  LocalFree(outBlob.pbData);
  return outPlainKey.size() == kKeySize;
}

bool aes256GcmEncrypt(const QByteArray &key, const QByteArray &nonce,
                      const QByteArray &aad, const QByteArray &plaintext,
                      QByteArray &outCiphertext, QByteArray &outTag) {
  BCRYPT_ALG_HANDLE hAlg = nullptr;
  BCRYPT_KEY_HANDLE hKey = nullptr;
  bool ok = false;

  if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(
          &hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0))) {
    return false;
  }

  do {
    if (!BCRYPT_SUCCESS(BCryptSetProperty(
            hAlg, BCRYPT_CHAINING_MODE,
            reinterpret_cast<PUCHAR>(const_cast<wchar_t *>(BCRYPT_CHAIN_MODE_GCM)),
            static_cast<ULONG>((wcslen(BCRYPT_CHAIN_MODE_GCM) + 1) * sizeof(wchar_t)),
            0))) {
      break;
    }

    if (!BCRYPT_SUCCESS(BCryptGenerateSymmetricKey(
            hAlg, &hKey, nullptr, 0,
            reinterpret_cast<PUCHAR>(const_cast<char *>(key.data())),
            static_cast<ULONG>(key.size()), 0))) {
      break;
    }

    outTag.resize(kTagSize);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
    BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
    authInfo.pbNonce = reinterpret_cast<PUCHAR>(const_cast<char *>(nonce.data()));
    authInfo.cbNonce = static_cast<ULONG>(nonce.size());
    authInfo.pbAuthData =
        reinterpret_cast<PUCHAR>(const_cast<char *>(aad.data()));
    authInfo.cbAuthData = static_cast<ULONG>(aad.size());
    authInfo.pbTag = reinterpret_cast<PUCHAR>(outTag.data());
    authInfo.cbTag = static_cast<ULONG>(outTag.size());

    ULONG cbCiphertext = 0;
    outCiphertext.resize(plaintext.size());
    NTSTATUS status = BCryptEncrypt(
        hKey,
        reinterpret_cast<PUCHAR>(const_cast<char *>(plaintext.data())),
        static_cast<ULONG>(plaintext.size()),
        &authInfo,
        nullptr,
        0,
        reinterpret_cast<PUCHAR>(outCiphertext.data()),
        static_cast<ULONG>(outCiphertext.size()),
        &cbCiphertext,
        0);
    if (!BCRYPT_SUCCESS(status)) {
      break;
    }
    outCiphertext.resize(static_cast<int>(cbCiphertext));
    ok = true;
  } while (false);

  if (hKey)
    BCryptDestroyKey(hKey);
  if (hAlg)
    BCryptCloseAlgorithmProvider(hAlg, 0);
  return ok;
}

bool aes256GcmDecrypt(const QByteArray &key, const QByteArray &nonce,
                      const QByteArray &aad, const QByteArray &ciphertext,
                      const QByteArray &tag, QByteArray &outPlaintext) {
  BCRYPT_ALG_HANDLE hAlg = nullptr;
  BCRYPT_KEY_HANDLE hKey = nullptr;
  bool ok = false;

  if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(
          &hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0))) {
    return false;
  }

  do {
    if (!BCRYPT_SUCCESS(BCryptSetProperty(
            hAlg, BCRYPT_CHAINING_MODE,
            reinterpret_cast<PUCHAR>(const_cast<wchar_t *>(BCRYPT_CHAIN_MODE_GCM)),
            static_cast<ULONG>((wcslen(BCRYPT_CHAIN_MODE_GCM) + 1) * sizeof(wchar_t)),
            0))) {
      break;
    }

    if (!BCRYPT_SUCCESS(BCryptGenerateSymmetricKey(
            hAlg, &hKey, nullptr, 0,
            reinterpret_cast<PUCHAR>(const_cast<char *>(key.data())),
            static_cast<ULONG>(key.size()), 0))) {
      break;
    }

    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
    BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
    authInfo.pbNonce = reinterpret_cast<PUCHAR>(const_cast<char *>(nonce.data()));
    authInfo.cbNonce = static_cast<ULONG>(nonce.size());
    authInfo.pbAuthData =
        reinterpret_cast<PUCHAR>(const_cast<char *>(aad.data()));
    authInfo.cbAuthData = static_cast<ULONG>(aad.size());
    authInfo.pbTag = reinterpret_cast<PUCHAR>(const_cast<char *>(tag.data()));
    authInfo.cbTag = static_cast<ULONG>(tag.size());

    ULONG cbPlaintext = 0;
    outPlaintext.resize(ciphertext.size());
    NTSTATUS status = BCryptDecrypt(
        hKey,
        reinterpret_cast<PUCHAR>(const_cast<char *>(ciphertext.data())),
        static_cast<ULONG>(ciphertext.size()),
        &authInfo,
        nullptr,
        0,
        reinterpret_cast<PUCHAR>(outPlaintext.data()),
        static_cast<ULONG>(outPlaintext.size()),
        &cbPlaintext,
        0);
    if (!BCRYPT_SUCCESS(status)) {
      AccountVault::secureWipe(outPlaintext);
      break;
    }
    outPlaintext.resize(static_cast<int>(cbPlaintext));
    ok = true;
  } while (false);

  if (hKey)
    BCryptDestroyKey(hKey);
  if (hAlg)
    BCryptCloseAlgorithmProvider(hAlg, 0);
  return ok;
}

#else

bool randomBytes(QByteArray &out, int len) {
  out.resize(len);
  return RAND_bytes(reinterpret_cast<unsigned char *>(out.data()), len) == 1;
}

QString posixKeyPath() {
  QString dir =
      QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
  QDir().mkpath(dir);
  return QDir(dir).filePath("vault.key");
}

bool getOrCreatePosixKek(QByteArray &outKek) {
  QString path = posixKeyPath();
  QFile f(path);
  if (f.exists() && f.open(QIODevice::ReadOnly)) {
    outKek = f.readAll();
    f.close();
    if (outKek.size() == kKeySize) {
      return true;
    }
  }
  if (!randomBytes(outKek, kKeySize)) {
    return false;
  }
  if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  f.write(outKek);
  f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
  f.close();
  return true;
}

bool aes256GcmEncrypt(const QByteArray &key, const QByteArray &nonce,
                      const QByteArray &aad, const QByteArray &plaintext,
                      QByteArray &outCiphertext, QByteArray &outTag) {
  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
  if (!ctx)
    return false;
  bool ok = false;
  do {
    if (EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1)
      break;
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, nonce.size(), nullptr) != 1)
      break;
    if (EVP_EncryptInit_ex(
            ctx, nullptr, nullptr,
            reinterpret_cast<const unsigned char *>(key.constData()),
            reinterpret_cast<const unsigned char *>(nonce.constData())) != 1)
      break;

    int len = 0;
    if (!aad.isEmpty() &&
        EVP_EncryptUpdate(
            ctx, nullptr, &len,
            reinterpret_cast<const unsigned char *>(aad.constData()),
            aad.size()) != 1)
      break;

    outCiphertext.resize(plaintext.size());
    if (EVP_EncryptUpdate(
            ctx, reinterpret_cast<unsigned char *>(outCiphertext.data()), &len,
            reinterpret_cast<const unsigned char *>(plaintext.constData()),
            plaintext.size()) != 1)
      break;
    int total = len;
    if (EVP_EncryptFinal_ex(
            ctx,
            reinterpret_cast<unsigned char *>(outCiphertext.data()) + total,
            &len) != 1)
      break;
    total += len;
    outCiphertext.resize(total);

    outTag.resize(kTagSize);
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, kTagSize,
                            outTag.data()) != 1)
      break;
    ok = true;
  } while (false);
  EVP_CIPHER_CTX_free(ctx);
  return ok;
}

bool aes256GcmDecrypt(const QByteArray &key, const QByteArray &nonce,
                      const QByteArray &aad, const QByteArray &ciphertext,
                      const QByteArray &tag, QByteArray &outPlaintext) {
  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
  if (!ctx)
    return false;
  bool ok = false;
  do {
    if (EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1)
      break;
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, nonce.size(), nullptr) != 1)
      break;
    if (EVP_DecryptInit_ex(
            ctx, nullptr, nullptr,
            reinterpret_cast<const unsigned char *>(key.constData()),
            reinterpret_cast<const unsigned char *>(nonce.constData())) != 1)
      break;

    int len = 0;
    if (!aad.isEmpty() &&
        EVP_DecryptUpdate(
            ctx, nullptr, &len,
            reinterpret_cast<const unsigned char *>(aad.constData()),
            aad.size()) != 1)
      break;

    outPlaintext.resize(ciphertext.size());
    if (EVP_DecryptUpdate(
            ctx, reinterpret_cast<unsigned char *>(outPlaintext.data()), &len,
            reinterpret_cast<const unsigned char *>(ciphertext.constData()),
            ciphertext.size()) != 1)
      break;
    int total = len;

    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, tag.size(),
                            const_cast<char *>(tag.constData())) != 1)
      break;
    if (EVP_DecryptFinal_ex(
            ctx,
            reinterpret_cast<unsigned char *>(outPlaintext.data()) + total,
            &len) != 1) {
      AccountVault::secureWipe(outPlaintext);
      break;
    }
    total += len;
    outPlaintext.resize(total);
    ok = true;
  } while (false);
  EVP_CIPHER_CTX_free(ctx);
  return ok;
}

#endif

} // namespace

void AccountVault::secureWipe(QByteArray &buf) {
  if (!buf.isEmpty()) {
#ifdef Q_OS_WIN
    SecureZeroMemory(buf.data(), static_cast<SIZE_T>(buf.size()));
#else
    OPENSSL_cleanse(buf.data(), static_cast<size_t>(buf.size()));
#endif
    buf.clear();
  }
}

void AccountVault::secureWipe(QString &str) {
  if (!str.isEmpty()) {
#ifdef Q_OS_WIN
    SecureZeroMemory(str.data(),
                     static_cast<SIZE_T>(str.size()) * sizeof(QChar));
#else
    OPENSSL_cleanse(str.data(),
                    static_cast<size_t>(str.size()) * sizeof(QChar));
#endif
    str.clear();
  }
}

bool AccountVault::encrypt(const QByteArray &plaintext, QJsonObject &outVault,
                           QString *errorOut) {
  QByteArray dek;
  QByteArray nonce;
  if (!randomBytes(dek, kKeySize) || !randomBytes(nonce, kNonceSize)) {
    secureWipe(dek);
    if (errorOut)
      *errorOut = "CSPRNG failure";
    return false;
  }

#ifdef Q_OS_WIN
  const QString kdf = "DPAPI-User";
  QByteArray wrappedKey;
  if (!dpapiProtect(dek, wrappedKey)) {
    secureWipe(dek);
    if (errorOut)
      *errorOut = "Windows DPAPI key protection failed";
    return false;
  }
#else
  const QString kdf = "POSIX-Keyfile-AES256GCM";
  QByteArray kek;
  QByteArray keyNonce;
  QByteArray keyTag;
  QByteArray keyCipher;
  if (!getOrCreatePosixKek(kek) || !randomBytes(keyNonce, kNonceSize) ||
      !aes256GcmEncrypt(kek, keyNonce, buildAad("AES-256-GCM", kdf), dek,
                        keyCipher, keyTag)) {
    secureWipe(dek);
    secureWipe(kek);
    if (errorOut)
      *errorOut = "POSIX key wrapping failed";
    return false;
  }
  secureWipe(kek);
  QByteArray wrappedKey = keyNonce + keyTag + keyCipher;
#endif

  const QString cipher = "AES-256-GCM";
  const QByteArray aad = buildAad(cipher, kdf);
  QByteArray ciphertext;
  QByteArray tag;

  bool ok = aes256GcmEncrypt(dek, nonce, aad, plaintext, ciphertext, tag);
  secureWipe(dek);

  if (!ok) {
    if (errorOut)
      *errorOut = "AES-256-GCM encryption failed";
    return false;
  }

  outVault["cipher"] = cipher;
  outVault["kdf"] = kdf;
  outVault["key"] = QString::fromLatin1(wrappedKey.toBase64());
  outVault["iv"] = QString::fromLatin1(nonce.toBase64());
  outVault["tag"] = QString::fromLatin1(tag.toBase64());
  outVault["ciphertext"] = QString::fromLatin1(ciphertext.toBase64());
  return true;
}

bool AccountVault::decrypt(const QJsonObject &vault, QByteArray &outPlaintext,
                           QString *errorOut) {
  const QString cipher = vault.value("cipher").toString();
  const QString kdf = vault.value("kdf").toString();
  if (cipher != "AES-256-GCM") {
    if (errorOut)
      *errorOut = "Unsupported vault cipher: " + cipher;
    return false;
  }

  QByteArray wrappedKey =
      QByteArray::fromBase64(vault.value("key").toString().toLatin1());
  QByteArray nonce =
      QByteArray::fromBase64(vault.value("iv").toString().toLatin1());
  QByteArray tag =
      QByteArray::fromBase64(vault.value("tag").toString().toLatin1());
  QByteArray ciphertext =
      QByteArray::fromBase64(vault.value("ciphertext").toString().toLatin1());

  if (nonce.size() != kNonceSize || tag.size() != kTagSize ||
      wrappedKey.isEmpty()) {
    if (errorOut)
      *errorOut = "Malformed vault parameters";
    return false;
  }

  QByteArray dek;
#ifdef Q_OS_WIN
  if (kdf != "DPAPI-User" || !dpapiUnprotect(wrappedKey, dek)) {
    secureWipe(dek);
    if (errorOut)
      *errorOut = "Windows DPAPI key unwrap failed";
    return false;
  }
#else
  if (kdf != "POSIX-Keyfile-AES256GCM" ||
      wrappedKey.size() != kNonceSize + kTagSize + kKeySize) {
    if (errorOut)
      *errorOut = "Invalid POSIX wrapped key";
    return false;
  }
  QByteArray kek;
  if (!getOrCreatePosixKek(kek)) {
    secureWipe(kek);
    if (errorOut)
      *errorOut = "Failed to load POSIX KEK";
    return false;
  }
  QByteArray keyNonce = wrappedKey.left(kNonceSize);
  QByteArray keyTag = wrappedKey.mid(kNonceSize, kTagSize);
  QByteArray keyCipher = wrappedKey.mid(kNonceSize + kTagSize);
  bool keyOk = aes256GcmDecrypt(kek, keyNonce, buildAad(cipher, kdf), keyCipher,
                                keyTag, dek);
  secureWipe(kek);
  if (!keyOk) {
    secureWipe(dek);
    if (errorOut)
      *errorOut = "POSIX key unwrap failed";
    return false;
  }
#endif

  const QByteArray aad = buildAad(cipher, kdf);
  bool ok = aes256GcmDecrypt(dek, nonce, aad, ciphertext, tag, outPlaintext);
  secureWipe(dek);

  if (!ok && errorOut) {
    *errorOut = "Vault authentication failed (data corrupted or tampered)";
  }
  return ok;
}
