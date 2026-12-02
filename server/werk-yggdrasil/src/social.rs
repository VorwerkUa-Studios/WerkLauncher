use crate::crypto::hash_token;
use crate::db::{
    are_friends, get_direct_messages, get_user_by_username, get_valid_session, list_friendships,
    remove_friendship, respond_friend_request, save_direct_message, send_friend_request, DbPool,
    UserRecord,
};
use crate::handlers::AppState;
use axum::{
    extract::{
        ws::{Message, WebSocket, WebSocketUpgrade},
        Path, Query, State,
    },
    http::{header, HeaderMap, StatusCode},
    response::{IntoResponse, Response},
    Json,
};
use futures_util::{SinkExt, StreamExt};
use serde::Deserialize;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::sync::{Arc, RwLock};
use tokio::sync::mpsc;

#[derive(Clone, Debug, serde::Serialize)]
pub struct PresenceInfo {
    pub status: String, // "online" | "playing"
    pub instance_name: Option<String>,
    pub mc_version: Option<String>,
    pub coop_room_id: Option<String>,
}

pub struct OnlineClient {
    pub username: String,
    pub presence: PresenceInfo,
    pub tx: mpsc::UnboundedSender<String>,
}

pub type PresenceMap = Arc<RwLock<HashMap<String, OnlineClient>>>;

fn extract_bearer_or_query(headers: &HeaderMap, query_token: Option<&str>) -> Option<String> {
    if let Some(raw) = headers.get(header::AUTHORIZATION).and_then(|v| v.to_str().ok()) {
        if let Some(t) = raw.strip_prefix("Bearer ") {
            let trimmed = t.trim();
            if !trimmed.is_empty() && trimmed.len() <= 256 {
                return Some(trimmed.to_string());
            }
        }
    }
    query_token
        .map(|s| s.trim())
        .filter(|s| !s.is_empty() && s.len() <= 256)
        .map(|s| s.to_string())
}

pub async fn authenticate_user(
    pool: &DbPool,
    headers: &HeaderMap,
    query_token: Option<&str>,
) -> Option<UserRecord> {
    let token = extract_bearer_or_query(headers, query_token)?;
    let token_h = hash_token(&token);
    let pool = pool.clone();
    tokio::task::spawn_blocking(move || get_valid_session(&pool, &token_h))
        .await
        .ok()
        .and_then(|r| r.ok())
        .flatten()
        .map(|(_, u)| u)
}

fn push_to_user(presence: &PresenceMap, user_id: &str, event: &Value) {
    let map = presence.read().unwrap_or_else(|e| e.into_inner());
    if let Some(client) = map.get(user_id) {
        let _ = client.tx.send(event.to_string());
    }
}

async fn notify_friends_presence(
    pool: &DbPool,
    presence: &PresenceMap,
    user_id: &str,
    username: &str,
    info: Option<&PresenceInfo>,
) {
    let pool_clone = pool.clone();
    let uid = user_id.to_string();
    let friends = tokio::task::spawn_blocking(move || list_friendships(&pool_clone, &uid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or_default();

    let payload = json!({
        "type": "presence_update",
        "user_id": user_id,
        "username": username,
        "online": info.is_some(),
        "status": info.map(|i| i.status.as_str()).unwrap_or("offline"),
        "instance_name": info.and_then(|i| i.instance_name.clone()),
        "mc_version": info.and_then(|i| i.mc_version.clone()),
        "coop_room_id": info.and_then(|i| i.coop_room_id.clone()),
    });

    for f in friends {
        if f.status == "accepted" {
            push_to_user(presence, &f.user_id, &payload);
        }
    }
}

pub async fn get_friends(State(state): State<AppState>, headers: HeaderMap) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };
    if !state.social_limiter.check(&format!("social:{}", user.id)) {
        return (StatusCode::TOO_MANY_REQUESTS, Json(json!({"error":"Too many requests. Please slow down."}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let rows = tokio::task::spawn_blocking(move || list_friendships(&pool, &uid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or_default();

    let pmap = state.presence.read().unwrap_or_else(|e| e.into_inner());
    let mut friends = Vec::new();
    let mut incoming = Vec::new();
    let mut outgoing = Vec::new();

    for r in rows {
        match r.status.as_str() {
            "accepted" => {
                let online = pmap.get(&r.user_id);
                friends.push(json!({
                    "user_id": r.user_id,
                    "username": r.username,
                    "online": online.is_some(),
                    "status": online.map(|o| o.presence.status.as_str()).unwrap_or("offline"),
                    "instance_name": online.and_then(|o| o.presence.instance_name.clone()),
                    "mc_version": online.and_then(|o| o.presence.mc_version.clone()),
                    "coop_room_id": online.and_then(|o| o.presence.coop_room_id.clone()),
                }));
            }
            "pending" => {
                let item = json!({
                    "user_id": r.user_id,
                    "username": r.username,
                    "created_at": r.created_at,
                });
                if r.requester_id == user.id {
                    outgoing.push(item);
                } else {
                    incoming.push(item);
                }
            }
            _ => {}
        }
    }

    Json(json!({
        "friends": friends,
        "incoming_requests": incoming,
        "outgoing_requests": outgoing
    }))
    .into_response()
}

#[derive(Deserialize)]
pub struct FriendRequestBody {
    pub username: String,
}

pub async fn request_friend(
    State(state): State<AppState>,
    headers: HeaderMap,
    Json(req): Json<FriendRequestBody>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };
    if !state.social_limiter.check(&format!("social:{}", user.id)) {
        return (StatusCode::TOO_MANY_REQUESTS, Json(json!({"error":"Too many requests. Please slow down."}))).into_response();
    }

    let target_name = req.username.trim().to_lowercase();
    if target_name.is_empty() {
        return (StatusCode::BAD_REQUEST, Json(json!({"error":"Username required"}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let res = tokio::task::spawn_blocking(move || -> Result<(String, String, &'static str), (StatusCode, String)> {
        let current = list_friendships(&pool, &uid).map_err(|e| (StatusCode::INTERNAL_SERVER_ERROR, e))?;
        if current.len() >= 200 {
            return Err((StatusCode::BAD_REQUEST, "Friend list limit (200) reached.".to_string()));
        }
        let Some(target) = get_user_by_username(&pool, &target_name).map_err(|e| (StatusCode::INTERNAL_SERVER_ERROR, e))? else {
            return Err((StatusCode::NOT_FOUND, "User not found.".to_string()));
        };
        let outcome = send_friend_request(&pool, &uid, &target.id).map_err(|e| (StatusCode::BAD_REQUEST, e))?;
        Ok((target.id, target.username, outcome))
    })
    .await;

    match res {
        Ok(Ok((target_id, target_username, outcome))) => {
            let ev = json!({
                "type": if outcome == "accepted" { "friend_update" } else { "friend_request" },
                "user_id": user.id,
                "username": user.username,
                "status": outcome
            });
            push_to_user(&state.presence, &target_id, &ev);
            Json(json!({ "status": outcome, "user_id": target_id, "username": target_username }))
                .into_response()
        }
        Ok(Err((code, msg))) => (code, Json(json!({ "error": msg }))).into_response(),
        Err(_) => StatusCode::INTERNAL_SERVER_ERROR.into_response(),
    }
}

#[derive(Deserialize)]
pub struct RespondFriendBody {
    pub user_id: String,
    pub action: String, // "accept" | "decline" | "block"
}

pub async fn respond_friend(
    State(state): State<AppState>,
    headers: HeaderMap,
    Json(req): Json<RespondFriendBody>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };
    if !state.social_limiter.check(&format!("social:{}", user.id)) {
        return (StatusCode::TOO_MANY_REQUESTS, Json(json!({"error":"Too many requests. Please slow down."}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let peer_id = req.user_id.clone();
    let action = req.action.clone();

    let ok = tokio::task::spawn_blocking(move || respond_friend_request(&pool, &uid, &peer_id, &action))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or(false);

    if !ok {
        return (StatusCode::BAD_REQUEST, Json(json!({"error":"Request not found or invalid action."}))).into_response();
    }

    push_to_user(
        &state.presence,
        &req.user_id,
        &json!({
            "type": "friend_update",
            "user_id": user.id,
            "username": user.username,
            "action": req.action
        }),
    );

    Json(json!({ "status": "ok" })).into_response()
}

pub async fn delete_friend(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(peer_id): Path<String>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };
    if !state.social_limiter.check(&format!("social:{}", user.id)) {
        return (StatusCode::TOO_MANY_REQUESTS, Json(json!({"error":"Too many requests. Please slow down."}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let pid = peer_id.clone();
    let _ = tokio::task::spawn_blocking(move || remove_friendship(&pool, &uid, &pid)).await;

    push_to_user(
        &state.presence,
        &peer_id,
        &json!({ "type": "friend_removed", "user_id": user.id }),
    );
    Json(json!({ "status": "ok" })).into_response()
}

pub async fn list_messages(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(peer_id): Path<String>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };
    if !state.social_limiter.check(&format!("social:{}", user.id)) {
        return (StatusCode::TOO_MANY_REQUESTS, Json(json!({"error":"Too many requests. Please slow down."}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let pid = peer_id.clone();
    let allowed = tokio::task::spawn_blocking(move || are_friends(&pool, &uid, &pid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or(false);
    if !allowed {
        return (StatusCode::FORBIDDEN, Json(json!({"error":"Not friends."}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let msgs = tokio::task::spawn_blocking(move || get_direct_messages(&pool, &uid, &peer_id, 100))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or_default();

    Json(json!({ "messages": msgs })).into_response()
}

#[derive(Deserialize)]
pub struct SendMessageBody {
    pub body: String,
    pub msg_type: Option<String>,
    pub room_id: Option<String>,
}

pub async fn post_message(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(peer_id): Path<String>,
    Json(req): Json<SendMessageBody>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };
    if !state.social_limiter.check(&format!("social:{}", user.id)) {
        return (StatusCode::TOO_MANY_REQUESTS, Json(json!({"error":"Too many requests. Please slow down."}))).into_response();
    }

    let body = req.body.trim().to_string();
    if body.is_empty() || body.len() > 1000 {
        return (StatusCode::BAD_REQUEST, Json(json!({"error":"Message must be 1..1000 chars."}))).into_response();
    }
    let msg_type = if req.msg_type.as_deref() == Some("coop_invite") {
        "coop_invite".to_string()
    } else {
        "text".to_string()
    };

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let pid = peer_id.clone();
    let allowed = tokio::task::spawn_blocking(move || are_friends(&pool, &uid, &pid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or(false);
    if !allowed {
        return (StatusCode::FORBIDDEN, Json(json!({"error":"Not friends."}))).into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let pid = peer_id.clone();
    let room_id = req.room_id.clone();
    let saved = tokio::task::spawn_blocking(move || {
        save_direct_message(&pool, &uid, &pid, &body, &msg_type, room_id.as_deref())
    })
    .await
    .ok()
    .and_then(|r| r.ok());

    let Some(msg) = saved else {
        return StatusCode::INTERNAL_SERVER_ERROR.into_response();
    };

    push_to_user(
        &state.presence,
        &peer_id,
        &json!({
            "type": "direct_message",
            "message": msg,
            "sender_username": user.username
        }),
    );

    Json(json!({ "message": msg })).into_response()
}

#[derive(Deserialize)]
pub struct WsTokenQuery {
    pub token: Option<String>,
}

pub async fn social_ws(
    State(state): State<AppState>,
    headers: HeaderMap,
    Query(q): Query<WsTokenQuery>,
    ws: WebSocketUpgrade,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, q.token.as_deref()).await else {
        return StatusCode::UNAUTHORIZED.into_response();
    };
    ws.on_upgrade(move |socket| handle_social_socket(state, user, socket))
}

async fn handle_social_socket(state: AppState, user: UserRecord, socket: WebSocket) {
    let (mut ws_tx, mut ws_rx) = socket.split();
    let (tx, mut rx) = mpsc::unbounded_channel::<String>();

    let initial_presence = PresenceInfo {
        status: "online".to_string(),
        instance_name: None,
        mc_version: None,
        coop_room_id: None,
    };

    {
        let mut map = state.presence.write().unwrap_or_else(|e| e.into_inner());
        map.insert(
            user.id.clone(),
            OnlineClient {
                username: user.username.clone(),
                presence: initial_presence.clone(),
                tx,
            },
        );
    }

    notify_friends_presence(
        &state.pool,
        &state.presence,
        &user.id,
        &user.username,
        Some(&initial_presence),
    )
    .await;

    let send_task = tokio::spawn(async move {
        while let Some(text) = rx.recv().await {
            if ws_tx.send(Message::Text(text)).await.is_err() {
                break;
            }
        }
    });

    while let Some(Ok(msg)) = ws_rx.next().await {
        let Message::Text(text) = msg else {
            continue;
        };
        let Ok(val) = serde_json::from_str::<Value>(&text) else {
            continue;
        };
        if val.get("type").and_then(|v| v.as_str()) == Some("presence") {
            let new_info = PresenceInfo {
                status: val
                    .get("status")
                    .and_then(|v| v.as_str())
                    .filter(|&s| s == "playing" || s == "online")
                    .unwrap_or("online")
                    .to_string(),
                instance_name: val
                    .get("instance_name")
                    .and_then(|v| v.as_str())
                    .map(|s| s.chars().take(64).collect()),
                mc_version: val
                    .get("mc_version")
                    .and_then(|v| v.as_str())
                    .map(|s| s.chars().take(32).collect()),
                coop_room_id: val
                    .get("coop_room_id")
                    .and_then(|v| v.as_str())
                    .map(|s| s.chars().take(32).collect()),
            };
            {
                let mut map = state.presence.write().unwrap_or_else(|e| e.into_inner());
                if let Some(c) = map.get_mut(&user.id) {
                    c.presence = new_info.clone();
                }
            }
            notify_friends_presence(
                &state.pool,
                &state.presence,
                &user.id,
                &user.username,
                Some(&new_info),
            )
            .await;
        }
    }

    {
        let mut map = state.presence.write().unwrap_or_else(|e| e.into_inner());
        map.remove(&user.id);
    }
    notify_friends_presence(&state.pool, &state.presence, &user.id, &user.username, None).await;
    send_task.abort();
}
