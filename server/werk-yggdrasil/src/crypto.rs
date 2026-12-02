use argon2::{
    password_hash::{rand_core::OsRng, PasswordHash, PasswordHasher, PasswordVerifier, SaltString},
    Algorithm, Argon2, Params, Version,
};
use base64::{engine::general_purpose::STANDARD as BASE64, Engine as _};
use md5::{Digest as Md5Digest, Md5};
use pkcs8::{DecodePrivateKey, EncodePrivateKey, EncodePublicKey, LineEnding};
use rand::RngCore;
use rsa::{pkcs1v15::SigningKey, signature::SignatureEncoding, signature::Signer, RsaPrivateKey};
use sha1::Sha1;
use sha2::Sha256;
use std::fs;
use std::path::Path;

pub struct SigningKeys {
    private_key: RsaPrivateKey,
    pub public_key_pem: String,
}

impl SigningKeys {
    pub fn load_or_generate(key_path: &Path) -> Result<Self, String> {
        let private_key = if key_path.exists() {
            let pem = fs::read_to_string(key_path)
                .map_err(|e| format!("Failed to read signing key: {e}"))?;
            RsaPrivateKey::from_pkcs8_pem(&pem)
                .map_err(|e| format!("Failed to parse signing key: {e}"))?
        } else {
            tracing::info!("Generating new RSA-4096 Yggdrasil signing keypair...");
            let mut rng = OsRng;
            let key = RsaPrivateKey::new(&mut rng, 4096)
                .map_err(|e| format!("RSA keygen failed: {e}"))?;
            let pem = key
                .to_pkcs8_pem(LineEnding::LF)
                .map_err(|e| format!("RSA PEM encode failed: {e}"))?;
            fs::write(key_path, pem.as_bytes())
                .map_err(|e| format!("Failed to write signing key: {e}"))?;
            #[cfg(unix)]
            {
                use std::os::unix::fs::PermissionsExt;
                let _ = fs::set_permissions(key_path, fs::Permissions::from_mode(0o600));
            }
            key
        };

        let public_key_pem = private_key
            .to_public_key()
            .to_public_key_pem(LineEnding::LF)
            .map_err(|e| format!("RSA public PEM encode failed: {e}"))?;

        Ok(Self {
            private_key,
            public_key_pem,
        })
    }

    /// Sign base64-encoded texture payload using RSA-SHA1 (authlib-injector / Mojang Yggdrasil spec).
    pub fn sign_texture_value(&self, base64_value: &str) -> String {
        let signing_key = SigningKey::<Sha1>::new(self.private_key.clone());
        let signature = signing_key.sign(base64_value.as_bytes());
        BASE64.encode(signature.to_bytes())
    }
}

fn argon2_instance() -> Argon2<'static> {
    // OWASP Argon2id baseline: 64 MiB memory, 3 iterations, 1 lane (safe for 1 GB Oracle Free Tier)
    let params = Params::new(65536, 3, 1, None).expect("valid Argon2id params");
    Argon2::new(Algorithm::Argon2id, Version::V0x13, params)
}

pub fn hash_password(password: &str) -> Result<String, String> {
    let salt = SaltString::generate(&mut OsRng);
    argon2_instance()
        .hash_password(password.as_bytes(), &salt)
        .map(|h| h.to_string())
        .map_err(|e| format!("Password hashing failed: {e}"))
}

pub fn verify_password(stored_hash: &str, password: &str) -> bool {
    let Ok(parsed) = PasswordHash::new(stored_hash) else {
        return false;
    };
    argon2_instance()
        .verify_password(password.as_bytes(), &parsed)
        .is_ok()
}

pub fn generate_token() -> String {
    let mut bytes = [0u8; 32];
    OsRng.fill_bytes(&mut bytes);
    hex::encode(bytes)
}

pub fn hash_token(token: &str) -> String {
    let mut hasher = Sha256::new();
    hasher.update(token.as_bytes());
    hex::encode(hasher.finalize())
}

pub fn generate_offline_uuid(username: &str) -> String {
    let mut hasher = Md5::new();
    hasher.update(format!("OfflinePlayer:{username}").as_bytes());
    let mut bytes: [u8; 16] = hasher.finalize().into();
    bytes[6] = (bytes[6] & 0x0F) | 0x30;
    bytes[8] = (bytes[8] & 0x3F) | 0x80;
    hex::encode(bytes)
}

pub fn validate_username(username: &str) -> Result<(), &'static str> {
    if username.len() < 3 || username.len() > 16 {
        return Err("Username must be 3 to 16 characters long.");
    }
    if !username
        .chars()
        .all(|c| c.is_ascii_alphanumeric() || c == '_')
    {
        return Err("Username may only contain letters, numbers, and underscores.");
    }
    Ok(())
}

pub fn validate_password(password: &str) -> Result<(), &'static str> {
    if password.len() < 8 || password.len() > 128 {
        return Err("Password must be 8 to 128 characters long.");
    }
    let lower = password.to_lowercase();
    if matches!(
        lower.as_str(),
        "12345678" | "123456789" | "1234567890" | "password" | "qwerty123" | "qwertyui"
    ) {
        return Err("Password is too common. Please choose a stronger password.");
    }
    if password.chars().all(|c| c == password.chars().next().unwrap_or('\0')) {
        return Err("Password cannot consist of a single repeated character.");
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn offline_uuid_matches_minecraft_spec() {
        // OfflinePlayer:notch -> 7e102e9a... (UUID v3)
        let id = generate_offline_uuid("Steve");
        assert_eq!(id.len(), 32);
        // version nibble is 3
        assert_eq!(&id[12..13], "3");
    }

    #[test]
    fn password_hash_and_verify() {
        let hash = hash_password("StrongPass123!").unwrap();
        assert!(hash.starts_with("$argon2id$"));
        assert!(verify_password(&hash, "StrongPass123!"));
        assert!(!verify_password(&hash, "WrongPass123!"));
    }

    #[test]
    fn token_hashing_is_deterministic_and_hidden() {
        let t = generate_token();
        assert_eq!(t.len(), 64);
        let h1 = hash_token(&t);
        let h2 = hash_token(&t);
        assert_eq!(h1, h2);
        assert_ne!(t, h1);
    }
}
