mod config;
mod coop;
mod crypto;
mod db;
mod handlers;
mod ratelimit;
mod skin;
mod social;

use crate::config::Config;
use crate::crypto::SigningKeys;
use crate::handlers::AppState;
use crate::ratelimit::RateLimiter;
use axum::{
    extract::DefaultBodyLimit,
    http::{header, HeaderValue},
    routing::{delete, get, post, put},
    Router,
};
use std::collections::HashMap;
use std::fs;
use std::net::SocketAddr;
use std::sync::{Arc, RwLock};
use std::time::Instant;
use tower_http::set_header::SetResponseHeaderLayer;
use tracing_subscriber::EnvFilter;

pub fn build_router(state: AppState) -> Router {
    let upload_routes = Router::new()
        .route("/minecraft/profile/skins", post(handlers::upload_skin))
        .route("/api/yggdrasil/minecraft/profile/skins", post(handlers::upload_skin))
        .route("/api/user/profile/:uuid/skin", put(handlers::upload_skin))
        .layer(DefaultBodyLimit::max(1024 * 1024)); // 1 MiB max for skin uploads

    Router::new()
        .route("/health", get(handlers::health))
        .route("/", get(handlers::metadata))
        .route("/api/yggdrasil", get(handlers::metadata))
        // Auth endpoints (both standard Yggdrasil and /api/yggdrasil prefix)
        .route("/authserver/register", post(handlers::register))
        .route("/api/yggdrasil/register", post(handlers::register))
        .route("/authserver/authenticate", post(handlers::authenticate))
        .route("/api/yggdrasil/authenticate", post(handlers::authenticate))
        .route("/authserver/refresh", post(handlers::refresh))
        .route("/api/yggdrasil/refresh", post(handlers::refresh))
        .route("/authserver/validate", post(handlers::validate))
        .route("/api/yggdrasil/validate", post(handlers::validate))
        .route("/authserver/invalidate", post(handlers::invalidate))
        .route("/api/yggdrasil/invalidate", post(handlers::invalidate))
        .route("/authserver/signout", post(handlers::signout))
        .route("/api/yggdrasil/signout", post(handlers::signout))
        // SessionServer endpoints
        .route("/sessionserver/session/minecraft/join", post(handlers::session_join))
        .route("/api/yggdrasil/sessionserver/session/minecraft/join", post(handlers::session_join))
        .route("/sessionserver/session/minecraft/hasJoined", get(handlers::session_has_joined))
        .route("/api/yggdrasil/sessionserver/session/minecraft/hasJoined", get(handlers::session_has_joined))
        .route("/sessionserver/session/minecraft/profile/:uuid", get(handlers::get_profile))
        .route("/api/yggdrasil/sessionserver/session/minecraft/profile/:uuid", get(handlers::get_profile))
        // Profile lookup & skin management
        .route("/api/profiles/minecraft", post(handlers::lookup_profiles))
        .route("/api/yggdrasil/api/profiles/minecraft", post(handlers::lookup_profiles))
        .route("/minecraft/profile/skins", delete(handlers::delete_skin))
        .route("/api/yggdrasil/minecraft/profile/skins", delete(handlers::delete_skin))
        .route("/minecraft/profile/skins/history", get(handlers::skin_history))
        .route("/api/yggdrasil/minecraft/profile/skins/history", get(handlers::skin_history))
        .route("/minecraft/profile/skins/history/:filename", delete(handlers::delete_skin_history))
        .route("/api/yggdrasil/minecraft/profile/skins/history/:filename", delete(handlers::delete_skin_history))
        .route("/skins/:filename", get(handlers::serve_skin))
        .route("/api/admin/stats", get(handlers::admin_stats))
        // Social, Friends & Chat
        .route("/api/social/ws", get(social::social_ws))
        .route("/api/social/friends", get(social::get_friends))
        .route("/api/social/friends/request", post(social::request_friend))
        .route("/api/social/friends/respond", post(social::respond_friend))
        .route("/api/social/friends/:user_id", delete(social::delete_friend))
        .route("/api/social/messages/:user_id", get(social::list_messages).post(social::post_message))
        // Co-op Tunnel Relay
        .route("/api/coop/rooms", post(coop::create_room))
        .route("/api/coop/rooms/:room_id", get(coop::get_room).delete(coop::close_room))
        .route("/api/coop/tunnel/:room_id", get(coop::tunnel_ws))
        .merge(upload_routes)
        .layer(DefaultBodyLimit::max(64 * 1024)) // 64 KiB max for JSON endpoints
        .layer(SetResponseHeaderLayer::overriding(
            header::X_CONTENT_TYPE_OPTIONS,
            HeaderValue::from_static("nosniff"),
        ))
        .layer(SetResponseHeaderLayer::overriding(
            header::X_FRAME_OPTIONS,
            HeaderValue::from_static("DENY"),
        ))
        .with_state(state)
}

#[tokio::main]
async fn main() {
    tracing_subscriber::fmt()
        .with_env_filter(
            EnvFilter::try_from_default_env().unwrap_or_else(|_| EnvFilter::new("info")),
        )
        .init();

    let config = Config::from_env();
    fs::create_dir_all(&config.data_dir).expect("Failed to create DATA_DIR");
    let skins_dir = config.data_dir.join("skins");
    fs::create_dir_all(&skins_dir).expect("Failed to create skins dir");

    let db_path = config.data_dir.join("yggdrasil.db");
    let pool = db::init_pool(&db_path).expect("Failed to initialize SQLite database");

    let key_path = config.data_dir.join("signing_key.pem");
    let keys = Arc::new(
        SigningKeys::load_or_generate(&key_path).expect("Failed to load/generate RSA signing key"),
    );

    let state = AppState {
        auth_limiter: Arc::new(RateLimiter::new(config.rate_limit_per_min, 60)),
        register_limiter: Arc::new(RateLimiter::new(3, 600)),
        social_limiter: Arc::new(RateLimiter::new(25, 60)),
        config: config.clone(),
        pool,
        keys,
        skins_dir,
        join_sessions: Arc::new(RwLock::new(HashMap::new())),
        started_at: Instant::now(),
        presence: Arc::new(RwLock::new(HashMap::new())),
        coop_hub: Arc::new(RwLock::new(HashMap::new())),
    };

    let app = build_router(state);
    let addr: SocketAddr = config
        .bind_addr
        .parse()
        .expect("Invalid BIND_ADDR (expected ip:port)");
    tracing::info!("werk-yggdrasil listening on {}", addr);

    let listener = tokio::net::TcpListener::bind(addr)
        .await
        .expect("Failed to bind address");
    axum::serve(
        listener,
        app.into_make_service_with_connect_info::<SocketAddr>(),
    )
    .await
    .expect("Server error");
}
