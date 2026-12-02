use crate::config::Config;
use crate::crypto::{
    generate_offline_uuid, generate_token, hash_password, hash_token, validate_password,
    validate_username, verify_password, SigningKeys,
};
use crate::db::{
    create_session, create_user, delete_all_user_sessions, delete_session,
    delete_skin_history_item, get_admin_stats, get_skin_history, get_user_by_id,
    get_user_by_username, get_valid_session, now_unix, rotate_session, set_user_skin, DbPool,
    UserRecord,
};
use subtle::ConstantTimeEq;
use crate::ratelimit::RateLimiter;
use crate::skin::{is_safe_skin_filename, validate_skin_png, MAX_SKIN_BYTES};
use axum::{
    body::Body,
    extract::{ConnectInfo, Multipart, Path, Query, State},
    http::{header, HeaderMap, StatusCode},
    response::{IntoResponse, Response},
    Json,
};
use base64::{engine::general_purpose::STANDARD as BASE64, Engine as _};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::net::SocketAddr;
use std::path::PathBuf;
use std::sync::{Arc, RwLock};
use std::time::{Duration, Instant};

#[derive(Clone)]
pub struct JoinRecord {
    pub user_id: String,
    pub username: String,
    pub server_id: String,
    pub client_ip: String,
    pub expires_at: Instant,
}

#[derive(Clone)]
pub struct AppState {
    pub config: Config,
    pub pool: DbPool,
    pub keys: Arc<SigningKeys>,
    pub skins_dir: PathBuf,
    pub auth_limiter: Arc<RateLimiter>,
    pub register_limiter: Arc<RateLimiter>,
    pub social_limiter: Arc<RateLimiter>,
    pub join_sessions: Arc<RwLock<HashMap<String, JoinRecord>>>,
    pub started_at: Instant,
    pub presence: crate::social::PresenceMap,
    pub coop_hub: crate::coop::CoopHub,
}

fn api_error(status: StatusCode, error: &str, message: &str) -> Response {
    (
        status,
        Json(json!({
            "error": error,
            "errorMessage": message
        })),
    )
        .into_response()
}

fn extract_client_ip(headers: &HeaderMap, addr: Option<SocketAddr>, trust_proxy: bool) -> String {
    if trust_proxy {
        if let Some(xff) = headers.get("x-forwarded-for").and_then(|v| v.to_str().ok()) {
            if let Some(first) = xff.split(',').next() {
                let trimmed = first.trim();
                if !trimmed.is_empty() {
                    return trimmed.to_string();
                }
            }
        }
        if let Some(xri) = headers.get("x-real-ip").and_then(|v| v.to_str().ok()) {
            let trimmed = xri.trim();
            if !trimmed.is_empty() {
                return trimmed.to_string();
            }
        }
    }
    addr.map(|a| a.ip().to_string())
        .unwrap_or_else(|| "unknown".to_string())
}

fn extract_bearer(headers: &HeaderMap) -> Option<String> {
    let raw = headers.get(header::AUTHORIZATION)?.to_str().ok()?;
    let token = raw.strip_prefix("Bearer ")?.trim();
    if token.is_empty() || token.len() > 256 {
        return None;
    }
    Some(token.to_string())
}

fn build_profile_properties(
    state: &AppState,
    user: &UserRecord,
    signed: bool,
) -> Vec<Value> {
    let Some(ref filename) = user.skin_filename else {
        return vec![];
    };
    let ts = (now_unix() as u64) * 1000;
    let skin_url = format!("{}/skins/{}", state.config.public_url, filename);
    let model = if user.skin_variant == "SLIM" {
        "slim"
    } else {
        "classic"
    };

    let textures_obj = json!({
        "timestamp": ts,
        "profileId": user.id,
        "profileName": user.username,
        "textures": {
            "SKIN": {
                "url": skin_url,
                "metadata": {
                    "model": model
                }
            }
        }
    });

    let encoded = BASE64.encode(textures_obj.to_string().as_bytes());
    if signed {
        let sig = state.keys.sign_texture_value(&encoded);
        vec![json!({
            "name": "textures",
            "value": encoded,
            "signature": sig
        })]
    } else {
        vec![json!({
            "name": "textures",
            "value": encoded
        })]
    }
}

pub async fn health() -> impl IntoResponse {
    Json(json!({ "status": "ok" }))
}

pub async fn metadata(State(state): State<AppState>) -> impl IntoResponse {
    Json(json!({
        "meta": {
            "serverName": state.config.server_name,
            "implementationName": "werk-yggdrasil",
            "implementationVersion": env!("CARGO_PKG_VERSION"),
            "feature.non_email_login": true,
            "feature.no_mojang_namespace": false
        },
        "skinDomains": state.config.skin_domains,
        "signaturePublickey": state.keys.public_key_pem
    }))
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct AuthRequest {
    pub username: Option<String>,
    pub password: Option<String>,
    pub client_token: Option<String>,
}

pub async fn register(
    State(state): State<AppState>,
    ConnectInfo(addr): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
    Json(req): Json<AuthRequest>,
) -> Response {
    let ip = extract_client_ip(&headers, Some(addr), state.config.trust_proxy);
    if !state.register_limiter.check(&format!("reg:{ip}")) {
        return api_error(
            StatusCode::TOO_MANY_REQUESTS,
            "TooManyRequestsException",
            "Too many registration attempts from this IP. Please wait 10 minutes.",
        );
    }

    let username = req.username.unwrap_or_default().trim().to_lowercase();
    let password = req.password.unwrap_or_default();

    if let Err(msg) = validate_username(&username) {
        return api_error(StatusCode::BAD_REQUEST, "IllegalArgumentException", msg);
    }
    if let Err(msg) = validate_password(&password) {
        return api_error(StatusCode::BAD_REQUEST, "IllegalArgumentException", msg);
    }

    let client_token = req
        .client_token
        .filter(|s| !s.is_empty() && s.len() <= 128)
        .unwrap_or_else(generate_token);

    let pool = state.pool.clone();
    let ttl = state.config.access_token_ttl_secs;
    let uname = username.clone();

    let ct_clone = client_token.clone();
    let res = tokio::task::spawn_blocking(move || -> Result<(UserRecord, String, i64), (StatusCode, &'static str, &'static str)> {
        if get_user_by_username(&pool, &uname)
            .map_err(|_| (StatusCode::INTERNAL_SERVER_ERROR, "InternalError", "Database error."))?
            .is_some()
        {
            return Err((
                StatusCode::CONFLICT,
                "ForbiddenOperationException",
                "Username is already registered.",
            ));
        }

        let pwd_hash = hash_password(&password)
            .map_err(|_| (StatusCode::INTERNAL_SERVER_ERROR, "InternalError", "Crypto error."))?;
        let profile_id = generate_offline_uuid(&uname);

        create_user(&pool, &profile_id, &uname, &pwd_hash).map_err(|_| {
            (
                StatusCode::CONFLICT,
                "ForbiddenOperationException",
                "Username is already registered.",
            )
        })?;

        let token = generate_token();
        let token_h = hash_token(&token);
        let expires_at = create_session(&pool, &token_h, &ct_clone, &profile_id, ttl)
            .map_err(|_| (StatusCode::INTERNAL_SERVER_ERROR, "InternalError", "Session error."))?;

        let user = UserRecord {
            id: profile_id,
            username: uname,
            password_hash: String::new(),
            skin_variant: "CLASSIC".to_string(),
            skin_filename: None,
        };
        Ok((user, token, expires_at))
    })
    .await;

    match res {
        Ok(Ok((user, token, expires_at))) => {
            let properties = build_profile_properties(&state, &user, true);
            Json(json!({
                "accessToken": token,
                "clientToken": client_token,
                "expiresAt": expires_at,
                "selectedProfile": {
                    "id": user.id,
                    "name": user.username,
                    "properties": properties
                },
                "availableProfiles": [{
                    "id": user.id,
                    "name": user.username
                }]
            }))
            .into_response()
        }
        Ok(Err((status, err, msg))) => api_error(status, err, msg),
        Err(_) => api_error(
            StatusCode::INTERNAL_SERVER_ERROR,
            "InternalError",
            "Internal server error.",
        ),
    }
}

pub async fn authenticate(
    State(state): State<AppState>,
    ConnectInfo(addr): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
    Json(req): Json<AuthRequest>,
) -> Response {
    let ip = extract_client_ip(&headers, Some(addr), state.config.trust_proxy);
    if !state.auth_limiter.check(&format!("auth:{ip}")) {
        return api_error(
            StatusCode::TOO_MANY_REQUESTS,
            "TooManyRequestsException",
            "Too many login attempts. Please try again later.",
        );
    }

    let username = req.username.unwrap_or_default().trim().to_lowercase();
    let password = req.password.unwrap_or_default();

    if username.is_empty() || password.is_empty() {
        return api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid credentials.",
        );
    }
    if let Err(msg) = validate_username(&username) {
        return api_error(StatusCode::FORBIDDEN, "ForbiddenOperationException", msg);
    }

    if !state.auth_limiter.check(&format!("user:{username}")) {
        return api_error(
            StatusCode::TOO_MANY_REQUESTS,
            "TooManyRequestsException",
            "Too many login attempts for this account. Please wait.",
        );
    }

    let client_token = req
        .client_token
        .filter(|s| !s.is_empty() && s.len() <= 128)
        .unwrap_or_else(generate_token);

    let pool = state.pool.clone();
    let ttl = state.config.access_token_ttl_secs;
    let allow_auto = state.config.allow_auto_register;
    let reg_limiter = state.register_limiter.clone();
    let ip_for_reg = ip.clone();
    let ct_clone = client_token.clone();

    let res = tokio::task::spawn_blocking(
        move || -> Result<(UserRecord, String, i64), (StatusCode, &'static str, &'static str)> {
            let existing = get_user_by_username(&pool, &username).map_err(|_| {
                (
                    StatusCode::INTERNAL_SERVER_ERROR,
                    "InternalError",
                    "Database error.",
                )
            })?;

            let user = match existing {
                Some(u) => {
                    if !verify_password(&u.password_hash, &password) {
                        return Err((
                            StatusCode::FORBIDDEN,
                            "ForbiddenOperationException",
                            "Invalid nickname or password.",
                        ));
                    }
                    u
                }
                None => {
                    if !allow_auto {
                        return Err((
                            StatusCode::FORBIDDEN,
                            "ForbiddenOperationException",
                            "Account not found. Please register first.",
                        ));
                    }
                    if !reg_limiter.check(&format!("reg:{ip_for_reg}")) {
                        return Err((
                            StatusCode::TOO_MANY_REQUESTS,
                            "TooManyRequestsException",
                            "Too many new accounts created from this IP. Please wait.",
                        ));
                    }
                    if let Err(msg) = validate_password(&password) {
                        return Err((StatusCode::FORBIDDEN, "ForbiddenOperationException", msg));
                    }
                    let pwd_hash = hash_password(&password).map_err(|_| {
                        (
                            StatusCode::INTERNAL_SERVER_ERROR,
                            "InternalError",
                            "Crypto error.",
                        )
                    })?;
                    let profile_id = generate_offline_uuid(&username);
                    create_user(&pool, &profile_id, &username, &pwd_hash).map_err(|_| {
                        (
                            StatusCode::FORBIDDEN,
                            "ForbiddenOperationException",
                            "Could not create account.",
                        )
                    })?;
                    UserRecord {
                        id: profile_id,
                        username,
                        password_hash: String::new(),
                        skin_variant: "CLASSIC".to_string(),
                        skin_filename: None,
                    }
                }
            };

            let token = generate_token();
            let token_h = hash_token(&token);
            let expires_at =
                create_session(&pool, &token_h, &ct_clone, &user.id, ttl).map_err(|_| {
                    (
                        StatusCode::INTERNAL_SERVER_ERROR,
                        "InternalError",
                        "Session creation error.",
                    )
                })?;

            Ok((user, token, expires_at))
        },
    )
    .await;

    match res {
        Ok(Ok((user, token, expires_at))) => {
            let properties = build_profile_properties(&state, &user, true);
            Json(json!({
                "accessToken": token,
                "clientToken": client_token,
                "expiresAt": expires_at,
                "selectedProfile": {
                    "id": user.id,
                    "name": user.username,
                    "properties": properties
                },
                "availableProfiles": [{
                    "id": user.id,
                    "name": user.username
                }]
            }))
            .into_response()
        }
        Ok(Err((status, err, msg))) => api_error(status, err, msg),
        Err(_) => api_error(
            StatusCode::INTERNAL_SERVER_ERROR,
            "InternalError",
            "Internal server error.",
        ),
    }
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct TokenRequest {
    pub access_token: Option<String>,
    pub client_token: Option<String>,
}

pub async fn refresh(
    State(state): State<AppState>,
    Json(req): Json<TokenRequest>,
) -> Response {
    let Some(old_token) = req.access_token.filter(|s| !s.is_empty()) else {
        return api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid token.",
        );
    };

    let old_hash = hash_token(&old_token);
    let pool = state.pool.clone();
    let ttl = state.config.access_token_ttl_secs;
    let req_ct = req.client_token;

    let res = tokio::task::spawn_blocking(
        move || -> Result<(UserRecord, String, String, i64), (StatusCode, &'static str, &'static str)> {
            let Some((sess, user)) = get_valid_session(&pool, &old_hash).map_err(|_| {
                (
                    StatusCode::INTERNAL_SERVER_ERROR,
                    "InternalError",
                    "Database error.",
                )
            })?
            else {
                return Err((
                    StatusCode::FORBIDDEN,
                    "ForbiddenOperationException",
                    "Invalid or expired token.",
                ));
            };

            if let Some(ref ct) = req_ct {
                if !ct.is_empty() && ct != &sess.client_token {
                    return Err((
                        StatusCode::FORBIDDEN,
                        "ForbiddenOperationException",
                        "Client token mismatch.",
                    ));
                }
            }

            let new_token = generate_token();
            let new_hash = hash_token(&new_token);
            let expires_at = rotate_session(&pool, &old_hash, &new_hash, ttl).map_err(|_| {
                (
                    StatusCode::INTERNAL_SERVER_ERROR,
                    "InternalError",
                    "Session rotation error.",
                )
            })?;

            Ok((user, new_token, sess.client_token, expires_at))
        },
    )
    .await;

    match res {
        Ok(Ok((user, new_token, client_token, expires_at))) => {
            let properties = build_profile_properties(&state, &user, true);
            Json(json!({
                "accessToken": new_token,
                "clientToken": client_token,
                "expiresAt": expires_at,
                "selectedProfile": {
                    "id": user.id,
                    "name": user.username,
                    "properties": properties
                }
            }))
            .into_response()
        }
        Ok(Err((status, err, msg))) => api_error(status, err, msg),
        Err(_) => api_error(
            StatusCode::INTERNAL_SERVER_ERROR,
            "InternalError",
            "Internal server error.",
        ),
    }
}

pub async fn validate(
    State(state): State<AppState>,
    Json(req): Json<TokenRequest>,
) -> Response {
    let Some(token) = req.access_token.filter(|s| !s.is_empty()) else {
        return api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid token.",
        );
    };
    let token_h = hash_token(&token);
    let pool = state.pool.clone();
    let req_ct = req.client_token;

    let valid = tokio::task::spawn_blocking(move || match get_valid_session(&pool, &token_h) {
        Ok(Some((sess, _))) => {
            if let Some(ref ct) = req_ct {
                ct.is_empty() || ct == &sess.client_token
            } else {
                true
            }
        }
        _ => false,
    })
    .await
    .unwrap_or(false);

    if valid {
        StatusCode::NO_CONTENT.into_response()
    } else {
        api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid or expired token.",
        )
    }
}

pub async fn invalidate(
    State(state): State<AppState>,
    Json(req): Json<TokenRequest>,
) -> Response {
    if let Some(token) = req.access_token.filter(|s| !s.is_empty()) {
        let token_h = hash_token(&token);
        let pool = state.pool.clone();
        let _ = tokio::task::spawn_blocking(move || delete_session(&pool, &token_h)).await;
    }
    StatusCode::NO_CONTENT.into_response()
}

pub async fn signout(
    State(state): State<AppState>,
    Json(req): Json<AuthRequest>,
) -> Response {
    let username = req.username.unwrap_or_default().trim().to_lowercase();
    let password = req.password.unwrap_or_default();
    if username.is_empty() || password.is_empty() {
        return api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid credentials.",
        );
    }

    let pool = state.pool.clone();
    let ok = tokio::task::spawn_blocking(move || -> bool {
        let Ok(Some(user)) = get_user_by_username(&pool, &username) else {
            return false;
        };
        if !verify_password(&user.password_hash, &password) {
            return false;
        }
        delete_all_user_sessions(&pool, &user.id).is_ok()
    })
    .await
    .unwrap_or(false);

    if ok {
        StatusCode::NO_CONTENT.into_response()
    } else {
        api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid credentials.",
        )
    }
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct JoinRequest {
    pub access_token: Option<String>,
    pub selected_profile: Option<String>,
    pub server_id: Option<String>,
}

pub async fn session_join(
    State(state): State<AppState>,
    ConnectInfo(addr): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
    Json(req): Json<JoinRequest>,
) -> Response {
    let Some(token) = req.access_token.filter(|s| !s.is_empty()) else {
        return api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid token.",
        );
    };
    let Some(server_id) = req.server_id.filter(|s| !s.is_empty() && s.len() <= 128) else {
        return api_error(
            StatusCode::BAD_REQUEST,
            "IllegalArgumentException",
            "Missing serverId.",
        );
    };

    let token_h = hash_token(&token);
    let pool = state.pool.clone();
    let user_opt = tokio::task::spawn_blocking(move || get_valid_session(&pool, &token_h))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten()
        .map(|(_, u)| u);

    let Some(user) = user_opt else {
        return api_error(
            StatusCode::FORBIDDEN,
            "ForbiddenOperationException",
            "Invalid or expired token.",
        );
    };

    if let Some(ref sp) = req.selected_profile {
        if sp.replace('-', "") != user.id {
            return api_error(
                StatusCode::FORBIDDEN,
                "ForbiddenOperationException",
                "Profile mismatch.",
            );
        }
    }

    let ip = extract_client_ip(&headers, Some(addr), state.config.trust_proxy);
    let now = Instant::now();
    let mut map = state.join_sessions.write().unwrap_or_else(|e| e.into_inner());
    map.retain(|_, v| v.expires_at > now);
    map.insert(
        user.username.to_lowercase(),
        JoinRecord {
            user_id: user.id,
            username: user.username,
            server_id,
            client_ip: ip,
            expires_at: now + Duration::from_secs(30),
        },
    );

    StatusCode::NO_CONTENT.into_response()
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct HasJoinedQuery {
    pub username: String,
    pub server_id: String,
    pub ip: Option<String>,
}

pub async fn session_has_joined(
    State(state): State<AppState>,
    Query(q): Query<HasJoinedQuery>,
) -> Response {
    let key = q.username.trim().to_lowercase();
    let record_opt = {
        let mut map = state.join_sessions.write().unwrap_or_else(|e| e.into_inner());
        let rec = map.remove(&key);
        rec.filter(|r| {
            r.expires_at > Instant::now()
                && r.server_id == q.server_id
                && q.ip.as_ref().map(|ip| ip == &r.client_ip).unwrap_or(true)
        })
    };

    let Some(rec) = record_opt else {
        return StatusCode::NO_CONTENT.into_response();
    };

    let pool = state.pool.clone();
    let uid = rec.user_id.clone();
    let user_opt = tokio::task::spawn_blocking(move || get_user_by_id(&pool, &uid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten();

    let Some(user) = user_opt else {
        return StatusCode::NO_CONTENT.into_response();
    };

    let properties = build_profile_properties(&state, &user, true);
    Json(json!({
        "id": user.id,
        "name": user.username,
        "properties": properties
    }))
    .into_response()
}

#[derive(Deserialize)]
pub struct ProfileQuery {
    pub unsigned: Option<bool>,
}

pub async fn get_profile(
    State(state): State<AppState>,
    Path(raw_uuid): Path<String>,
    Query(q): Query<ProfileQuery>,
) -> Response {
    let clean_uuid = raw_uuid.replace('-', "").to_lowercase();
    if clean_uuid.len() != 32 || !clean_uuid.chars().all(|c| c.is_ascii_hexdigit()) {
        return api_error(StatusCode::BAD_REQUEST, "IllegalArgumentException", "Invalid UUID.");
    }

    let pool = state.pool.clone();
    let uid = clean_uuid.clone();
    let user_opt = tokio::task::spawn_blocking(move || get_user_by_id(&pool, &uid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten();

    let Some(user) = user_opt else {
        return StatusCode::NO_CONTENT.into_response();
    };

    let signed = !q.unsigned.unwrap_or(true);
    let properties = build_profile_properties(&state, &user, signed);
    Json(json!({
        "id": user.id,
        "name": user.username,
        "properties": properties
    }))
    .into_response()
}

pub async fn lookup_profiles(
    State(state): State<AppState>,
    Json(names): Json<Vec<String>>,
) -> Response {
    let limited: Vec<String> = names.into_iter().take(100).collect();
    let pool = state.pool.clone();
    let results = tokio::task::spawn_blocking(move || {
        let mut out = Vec::new();
        for name in limited {
            let clean = name.trim().to_lowercase();
            if validate_username(&clean).is_ok() {
                if let Ok(Some(u)) = get_user_by_username(&pool, &clean) {
                    out.push(json!({ "id": u.id, "name": u.username }));
                }
            }
        }
        out
    })
    .await
    .unwrap_or_default();

    Json(results).into_response()
}

pub async fn upload_skin(
    State(state): State<AppState>,
    headers: HeaderMap,
    mut multipart: Multipart,
) -> Response {
    let Some(token) = extract_bearer(&headers) else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "No Bearer token.");
    };

    let token_h = hash_token(&token);
    let pool = state.pool.clone();
    let sess = tokio::task::spawn_blocking(move || get_valid_session(&pool, &token_h))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten();

    let Some((_, user)) = sess else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "Invalid or expired token.");
    };

    let mut variant = "CLASSIC".to_string();
    let mut file_bytes: Option<Vec<u8>> = None;

    while let Ok(Some(field)) = multipart.next_field().await {
        let name = field.name().unwrap_or("").to_string();
        if name == "variant" || name == "model" {
            if let Ok(text) = field.text().await {
                let up = text.trim().to_uppercase();
                if up == "SLIM" {
                    variant = "SLIM".to_string();
                } else {
                    variant = "CLASSIC".to_string();
                }
            }
        } else if name == "file" {
            if let Ok(bytes) = field.bytes().await {
                if bytes.len() > MAX_SKIN_BYTES {
                    return api_error(
                        StatusCode::PAYLOAD_TOO_LARGE,
                        "IllegalArgumentException",
                        "Skin file exceeds 512 KiB limit.",
                    );
                }
                file_bytes = Some(bytes.to_vec());
            }
        }
    }

    let Some(data) = file_bytes else {
        return api_error(
            StatusCode::BAD_REQUEST,
            "IllegalArgumentException",
            "Missing skin file.",
        );
    };

    if let Err(msg) = validate_skin_png(&data) {
        return api_error(StatusCode::BAD_REQUEST, "IllegalArgumentException", msg);
    }

    let rand_suffix = &generate_token()[..8];
    let ts = (now_unix() as u64) * 1000;
    let filename = format!("{}_{}_{}.png", user.id, ts, rand_suffix);
    let filepath = state.skins_dir.join(&filename);

    if tokio::fs::write(&filepath, &data).await.is_err() {
        return api_error(
            StatusCode::INTERNAL_SERVER_ERROR,
            "InternalError",
            "Failed to store skin file.",
        );
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let fname = filename.clone();
    let var = variant.clone();
    let db_ok = tokio::task::spawn_blocking(move || set_user_skin(&pool, &uid, Some(&fname), &var))
        .await
        .ok()
        .and_then(|r| r.ok())
        .is_some();

    if !db_ok {
        return api_error(
            StatusCode::INTERNAL_SERVER_ERROR,
            "InternalError",
            "Failed to update skin metadata.",
        );
    }

    Json(json!({ "status": "ok", "filename": filename, "variant": variant })).into_response()
}

pub async fn delete_skin(State(state): State<AppState>, headers: HeaderMap) -> Response {
    let Some(token) = extract_bearer(&headers) else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "No Bearer token.");
    };
    let token_h = hash_token(&token);
    let pool = state.pool.clone();
    let sess = tokio::task::spawn_blocking(move || get_valid_session(&pool, &token_h))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten();

    let Some((_, user)) = sess else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "Invalid or expired token.");
    };

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let _ = tokio::task::spawn_blocking(move || set_user_skin(&pool, &uid, None, "CLASSIC")).await;
    StatusCode::NO_CONTENT.into_response()
}

#[derive(Serialize)]
struct HistoryItem {
    url: String,
    filename: String,
    variant: String,
    uploaded_at: i64,
}

pub async fn skin_history(State(state): State<AppState>, headers: HeaderMap) -> Response {
    let Some(token) = extract_bearer(&headers) else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "No Bearer token.");
    };
    let token_h = hash_token(&token);
    let pool = state.pool.clone();
    let sess = tokio::task::spawn_blocking(move || get_valid_session(&pool, &token_h))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten();

    let Some((_, user)) = sess else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "Invalid or expired token.");
    };

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let rows = tokio::task::spawn_blocking(move || get_skin_history(&pool, &uid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or_default();

    let items: Vec<HistoryItem> = rows
        .into_iter()
        .map(|r| HistoryItem {
            url: format!("{}/skins/{}", state.config.public_url, r.filename),
            filename: r.filename,
            variant: r.variant,
            uploaded_at: r.uploaded_at,
        })
        .collect();

    Json(items).into_response()
}

pub async fn delete_skin_history(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(filename): Path<String>,
) -> Response {
    if !is_safe_skin_filename(&filename) {
        return api_error(StatusCode::BAD_REQUEST, "IllegalArgumentException", "Invalid filename.");
    }
    let Some(token) = extract_bearer(&headers) else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "No Bearer token.");
    };
    let token_h = hash_token(&token);
    let pool = state.pool.clone();
    let sess = tokio::task::spawn_blocking(move || get_valid_session(&pool, &token_h))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten();

    let Some((_, user)) = sess else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "Invalid or expired token.");
    };

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let fname = filename.clone();
    let deleted = tokio::task::spawn_blocking(move || delete_skin_history_item(&pool, &uid, &fname))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or(false);

    if !deleted {
        return api_error(StatusCode::NOT_FOUND, "NotFound", "Skin not found.");
    }

    let filepath = state.skins_dir.join(&filename);
    let _ = tokio::fs::remove_file(filepath).await;

    Json(json!({ "status": "ok" })).into_response()
}

pub async fn serve_skin(
    State(state): State<AppState>,
    Path(filename): Path<String>,
) -> Response {
    if !is_safe_skin_filename(&filename) {
        return StatusCode::NOT_FOUND.into_response();
    }
    let filepath = state.skins_dir.join(&filename);
    match tokio::fs::read(&filepath).await {
        Ok(bytes) => Response::builder()
            .status(StatusCode::OK)
            .header(header::CONTENT_TYPE, "image/png")
            .header(header::CACHE_CONTROL, "public, max-age=86400, immutable")
            .header("X-Content-Type-Options", "nosniff")
            .body(Body::from(bytes))
            .unwrap_or_else(|_| StatusCode::INTERNAL_SERVER_ERROR.into_response()),
        Err(_) => StatusCode::NOT_FOUND.into_response(),
    }
}

pub async fn admin_stats(State(state): State<AppState>, headers: HeaderMap) -> Response {
    let Some(ref expected) = state.config.admin_api_token else {
        return StatusCode::NOT_FOUND.into_response();
    };
    let Some(provided) = extract_bearer(&headers) else {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "Missing Bearer token.");
    };
    let valid = provided.as_bytes().len() == expected.as_bytes().len()
        && bool::from(provided.as_bytes().ct_eq(expected.as_bytes()));
    if !valid {
        return api_error(StatusCode::UNAUTHORIZED, "Unauthorized", "Invalid admin token.");
    }

    let online_join_sessions = {
        let now = Instant::now();
        let map = state.join_sessions.read().unwrap_or_else(|e| e.into_inner());
        map.values().filter(|v| v.expires_at > now).count()
    };

    let pool = state.pool.clone();
    match tokio::task::spawn_blocking(move || get_admin_stats(&pool)).await {
        Ok(Ok(stats)) => Json(json!({
            "total_users": stats.total_users,
            "users_with_skins": stats.users_with_skins,
            "total_skins_uploaded": stats.total_skins_uploaded,
            "active_sessions": stats.active_sessions,
            "active_users_24h": stats.active_users_24h,
            "active_users_7d": stats.active_users_7d,
            "new_users_24h": stats.new_users_24h,
            "new_users_7d": stats.new_users_7d,
            "online_join_sessions": online_join_sessions,
            "uptime_seconds": state.started_at.elapsed().as_secs()
        }))
        .into_response(),
        _ => api_error(
            StatusCode::INTERNAL_SERVER_ERROR,
            "InternalError",
            "Failed to query stats.",
        ),
    }
}
