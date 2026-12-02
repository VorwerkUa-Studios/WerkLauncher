use std::env;
use std::path::PathBuf;

#[derive(Clone, Debug)]
pub struct Config {
    pub bind_addr: String,
    pub data_dir: PathBuf,
    pub public_url: String,
    pub skin_domains: Vec<String>,
    pub allow_auto_register: bool,
    pub access_token_ttl_secs: i64,
    pub rate_limit_per_min: u32,
    pub trust_proxy: bool,
    pub server_name: String,
    pub admin_api_token: Option<String>,
}

impl Config {
    pub fn from_env() -> Self {
        let bind_addr = env::var("BIND_ADDR").unwrap_or_else(|_| "127.0.0.1:8080".to_string());
        let data_dir = PathBuf::from(env::var("DATA_DIR").unwrap_or_else(|_| "./data".to_string()));
        let public_url = env::var("PUBLIC_URL")
            .unwrap_or_else(|_| "http://127.0.0.1:8080".to_string())
            .trim_end_matches('/')
            .to_string();

        let skin_domains = env::var("SKIN_DOMAINS")
            .ok()
            .map(|s| {
                s.split(',')
                    .map(|d| d.trim().to_string())
                    .filter(|d| !d.is_empty())
                    .collect::<Vec<_>>()
            })
            .filter(|v| !v.is_empty())
            .unwrap_or_else(|| {
                let host = public_url
                    .split("://")
                    .nth(1)
                    .unwrap_or("127.0.0.1")
                    .split('/')
                    .next()
                    .unwrap_or("127.0.0.1")
                    .split(':')
                    .next()
                    .unwrap_or("127.0.0.1")
                    .to_string();
                vec![host]
            });

        let allow_auto_register = env::var("ALLOW_AUTO_REGISTER")
            .map(|v| matches!(v.to_lowercase().as_str(), "1" | "true" | "yes"))
            .unwrap_or(false);

        let access_token_ttl_secs = env::var("ACCESS_TOKEN_TTL_SECS")
            .ok()
            .and_then(|v| v.parse::<i64>().ok())
            .filter(|&v| v >= 300)
            .unwrap_or(30 * 24 * 3600); // 30 days default

        let rate_limit_per_min = env::var("RATE_LIMIT_PER_MIN")
            .ok()
            .and_then(|v| v.parse::<u32>().ok())
            .filter(|&v| v >= 1)
            .unwrap_or(20);

        let trust_proxy = env::var("TRUST_PROXY")
            .map(|v| matches!(v.to_lowercase().as_str(), "1" | "true" | "yes"))
            .unwrap_or(true);

        let server_name =
            env::var("SERVER_NAME").unwrap_or_else(|_| "WerkLauncher Yggdrasil".to_string());

        let admin_api_token = env::var("ADMIN_API_TOKEN")
            .ok()
            .map(|s| s.trim().to_string())
            .filter(|s| s.len() >= 32);

        Self {
            bind_addr,
            data_dir,
            public_url,
            skin_domains,
            allow_auto_register,
            access_token_ttl_secs,
            rate_limit_per_min,
            trust_proxy,
            server_name,
            admin_api_token,
        }
    }
}
