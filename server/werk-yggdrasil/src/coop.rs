use crate::crypto::generate_token;
use crate::db::are_friends;
use crate::handlers::AppState;
use crate::social::authenticate_user;
use axum::{
    extract::{
        ws::{Message, WebSocket, WebSocketUpgrade},
        Path, Query, State,
    },
    http::{HeaderMap, StatusCode},
    response::{IntoResponse, Response},
    Json,
};
use futures_util::{SinkExt, StreamExt};
use serde::Deserialize;
use serde_json::json;
use std::collections::HashMap;
use std::sync::{Arc, RwLock};
use tokio::sync::mpsc;

pub const FRAME_OPEN: u8 = 0x01;
pub const FRAME_DATA: u8 = 0x02;
pub const FRAME_CLOSE: u8 = 0x03;

pub enum GuestMsg {
    Data(Vec<u8>),
    Close,
}

pub struct CoopRoom {
    pub room_id: String,
    pub host_id: String,
    pub host_username: String,
    pub instance_name: String,
    pub mc_version: String,
    pub max_players: u8,
    pub p2p_endpoint: Option<String>,
    pub host_tx: Option<mpsc::Sender<Vec<u8>>>,
    pub guests: HashMap<u32, mpsc::Sender<GuestMsg>>,
    pub next_stream_id: u32,
}

pub type CoopHub = Arc<RwLock<HashMap<String, CoopRoom>>>;

fn encode_frame(kind: u8, stream_id: u32, payload: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(5 + payload.len());
    out.push(kind);
    out.extend_from_slice(&stream_id.to_be_bytes());
    out.extend_from_slice(payload);
    out
}

#[derive(Deserialize)]
pub struct CreateRoomBody {
    pub instance_name: Option<String>,
    pub mc_version: Option<String>,
    pub max_players: Option<u8>,
    pub p2p_endpoint: Option<String>,
}

pub async fn create_room(
    State(state): State<AppState>,
    headers: HeaderMap,
    Json(req): Json<CreateRoomBody>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };

    let room_id = generate_token()[..12].to_string();
    let max_players = req.max_players.unwrap_or(50).clamp(1, 50);
    let instance_name = req
        .instance_name
        .unwrap_or_else(|| "Minecraft World".to_string())
        .chars()
        .take(64)
        .collect::<String>();
    let mc_version = req
        .mc_version
        .unwrap_or_else(|| "1.21".to_string())
        .chars()
        .take(32)
        .collect::<String>();
    let p2p_endpoint = req
        .p2p_endpoint
        .map(|s| s.trim().chars().take(64).collect::<String>())
        .filter(|s| !s.is_empty());

    let room = CoopRoom {
        room_id: room_id.clone(),
        host_id: user.id.clone(),
        host_username: user.username.clone(),
        instance_name: instance_name.clone(),
        mc_version: mc_version.clone(),
        max_players,
        p2p_endpoint: p2p_endpoint.clone(),
        host_tx: None,
        guests: HashMap::new(),
        next_stream_id: 1,
    };

    {
        let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
        // Remove any stale room owned by this host
        hub.retain(|_, r| r.host_id != user.id);
        if hub.len() >= 200 {
            return (
                StatusCode::SERVICE_UNAVAILABLE,
                Json(json!({"error":"Relay room capacity reached. Try again later."})),
            )
                .into_response();
        }
        hub.insert(room_id.clone(), room);
    }

    Json(json!({
        "room_id": room_id,
        "host_username": user.username,
        "instance_name": instance_name,
        "mc_version": mc_version,
        "max_players": max_players,
        "p2p_endpoint": p2p_endpoint,
        "tunnel_path": format!("/api/coop/tunnel/{}", room_id)
    }))
    .into_response()
}

pub async fn get_room(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(room_id): Path<String>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };

    let info = {
        let hub = state.coop_hub.read().unwrap_or_else(|e| e.into_inner());
        hub.get(&room_id).map(|r| {
            (
                r.host_id.clone(),
                r.host_username.clone(),
                r.instance_name.clone(),
                r.mc_version.clone(),
                r.max_players,
                r.guests.len(),
                r.p2p_endpoint.clone(),
            )
        })
    };

    let Some((host_id, host_username, instance_name, mc_version, max_players, guest_count, p2p)) = info else {
        return (StatusCode::NOT_FOUND, Json(json!({"error":"Room not found."}))).into_response();
    };

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let hid = host_id.clone();
    let allowed = tokio::task::spawn_blocking(move || are_friends(&pool, &uid, &hid))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or(false);
    if !allowed {
        return (StatusCode::FORBIDDEN, Json(json!({"error":"Friends only."}))).into_response();
    }

    Json(json!({
        "room_id": room_id,
        "host_id": host_id,
        "host_username": host_username,
        "instance_name": instance_name,
        "mc_version": mc_version,
        "max_players": max_players,
        "current_players": guest_count,
        "p2p_endpoint": p2p
    }))
    .into_response()
}

pub async fn close_room(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(room_id): Path<String>,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, None).await else {
        return (StatusCode::UNAUTHORIZED, Json(json!({"error":"Unauthorized"}))).into_response();
    };

    let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
    if let Some(room) = hub.get(&room_id) {
        if room.host_id != user.id {
            return (StatusCode::FORBIDDEN, Json(json!({"error":"Not room host."}))).into_response();
        }
        hub.remove(&room_id);
        return Json(json!({ "status": "closed" })).into_response();
    }
    (StatusCode::NOT_FOUND, Json(json!({"error":"Room not found."}))).into_response()
}

#[derive(Deserialize)]
pub struct TunnelQuery {
    pub role: Option<String>,
    pub token: Option<String>,
}

pub async fn tunnel_ws(
    State(state): State<AppState>,
    headers: HeaderMap,
    Path(room_id): Path<String>,
    Query(q): Query<TunnelQuery>,
    ws: WebSocketUpgrade,
) -> Response {
    let Some(user) = authenticate_user(&state.pool, &headers, q.token.as_deref()).await else {
        return StatusCode::UNAUTHORIZED.into_response();
    };

    let role = q.role.as_deref().unwrap_or("guest").to_string();
    let host_id_opt = {
        let hub = state.coop_hub.read().unwrap_or_else(|e| e.into_inner());
        hub.get(&room_id).map(|r| (r.host_id.clone(), r.guests.len(), r.max_players as usize))
    };

    let Some((host_id, guest_count, max_players)) = host_id_opt else {
        return StatusCode::NOT_FOUND.into_response();
    };

    if role == "host" {
        if user.id != host_id {
            return StatusCode::FORBIDDEN.into_response();
        }
        return ws.on_upgrade(move |socket| handle_host_tunnel(state, room_id, socket));
    }

    if guest_count >= max_players {
        return StatusCode::TOO_MANY_REQUESTS.into_response();
    }

    let pool = state.pool.clone();
    let uid = user.id.clone();
    let allowed = tokio::task::spawn_blocking(move || are_friends(&pool, &uid, &host_id))
        .await
        .ok()
        .and_then(|r| r.ok())
        .unwrap_or(false);
    if !allowed {
        return StatusCode::FORBIDDEN.into_response();
    }

    ws.on_upgrade(move |socket| handle_guest_tunnel(state, room_id, socket))
}

async fn handle_host_tunnel(state: AppState, room_id: String, socket: WebSocket) {
    let (mut ws_tx, mut ws_rx) = socket.split();
    let (host_tx, mut host_rx) = mpsc::channel::<Vec<u8>>(512);

    {
        let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
        if let Some(room) = hub.get_mut(&room_id) {
            room.host_tx = Some(host_tx);
        } else {
            return;
        }
    }

    let writer = tokio::spawn(async move {
        while let Some(frame) = host_rx.recv().await {
            if ws_tx.send(Message::Binary(frame)).await.is_err() {
                break;
            }
        }
    });

    while let Some(Ok(msg)) = ws_rx.next().await {
        let Message::Binary(data) = msg else {
            continue;
        };
        if data.len() < 5 {
            continue;
        }
        let kind = data[0];
        let stream_id = u32::from_be_bytes([data[1], data[2], data[3], data[4]]);
        let payload = &data[5..];

        let guest_tx = {
            let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
            if let Some(room) = hub.get_mut(&room_id) {
                if kind == FRAME_CLOSE {
                    room.guests.remove(&stream_id)
                } else {
                    room.guests.get(&stream_id).cloned()
                }
            } else {
                None
            }
        };

        if let Some(gtx) = guest_tx {
            if kind == FRAME_CLOSE {
                let _ = gtx.try_send(GuestMsg::Close);
            } else if kind == FRAME_DATA {
                let _ = gtx.send(GuestMsg::Data(payload.to_vec())).await;
            }
        }
    }

    {
        let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
        hub.remove(&room_id);
    }
    writer.abort();
}

async fn handle_guest_tunnel(state: AppState, room_id: String, socket: WebSocket) {
    let (mut ws_tx, mut ws_rx) = socket.split();
    let (guest_tx, mut guest_rx) = mpsc::channel::<GuestMsg>(256);

    let (stream_id, host_tx) = {
        let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
        let Some(room) = hub.get_mut(&room_id) else {
            return;
        };
        let Some(htx) = room.host_tx.clone() else {
            return;
        };
        let sid = room.next_stream_id;
        room.next_stream_id = room.next_stream_id.wrapping_add(1).max(1);
        room.guests.insert(sid, guest_tx);
        (sid, htx)
    };

    if host_tx
        .send(encode_frame(FRAME_OPEN, stream_id, &[]))
        .await
        .is_err()
    {
        return;
    }

    let writer = tokio::spawn(async move {
        while let Some(msg) = guest_rx.recv().await {
            match msg {
                GuestMsg::Close => {
                    let _ = ws_tx.close().await;
                    break;
                }
                GuestMsg::Data(chunk) => {
                    if ws_tx.send(Message::Binary(chunk)).await.is_err() {
                        break;
                    }
                }
            }
        }
    });

    while let Some(Ok(msg)) = ws_rx.next().await {
        let Message::Binary(data) = msg else {
            continue;
        };
        if data.is_empty() || data.len() > 65536 {
            continue;
        }
        if host_tx
            .send(encode_frame(FRAME_DATA, stream_id, &data))
            .await
            .is_err()
        {
            break;
        }
    }

    let _ = host_tx.send(encode_frame(FRAME_CLOSE, stream_id, &[])).await;
    {
        let mut hub = state.coop_hub.write().unwrap_or_else(|e| e.into_inner());
        if let Some(room) = hub.get_mut(&room_id) {
            room.guests.remove(&stream_id);
        }
    }
    writer.abort();
}
