use r2d2::Pool;
use r2d2_sqlite::SqliteConnectionManager;
use rusqlite::{params, OptionalExtension};
use std::path::Path;
use std::time::{SystemTime, UNIX_EPOCH};

pub type DbPool = Pool<SqliteConnectionManager>;

#[derive(Clone, Debug)]
pub struct UserRecord {
    pub id: String,
    pub username: String,
    pub password_hash: String,
    pub skin_variant: String,
    pub skin_filename: Option<String>,
}

#[derive(Clone, Debug)]
#[allow(dead_code)]
pub struct SessionRecord {
    pub token_hash: String,
    pub client_token: String,
    pub user_id: String,
    pub expires_at: i64,
}

#[derive(Clone, Debug)]
pub struct SkinHistoryEntry {
    pub filename: String,
    pub variant: String,
    pub uploaded_at: i64,
}

pub fn now_unix() -> i64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0)
}

pub fn init_pool(db_path: &Path) -> Result<DbPool, String> {
    let manager = SqliteConnectionManager::file(db_path).with_init(|conn| {
        conn.execute_batch(
            "PRAGMA journal_mode = WAL;
             PRAGMA synchronous = NORMAL;
             PRAGMA foreign_keys = ON;
             PRAGMA busy_timeout = 5000;",
        )
    });

    let pool = Pool::builder()
        .max_size(16)
        .build(manager)
        .map_err(|e| format!("Failed to create SQLite pool: {e}"))?;

    let conn = pool.get().map_err(|e| format!("DB connection error: {e}"))?;
    conn.execute_batch(
        "CREATE TABLE IF NOT EXISTS users (
            id TEXT PRIMARY KEY,
            username TEXT UNIQUE NOT NULL COLLATE NOCASE,
            password_hash TEXT NOT NULL,
            skin_variant TEXT NOT NULL DEFAULT 'CLASSIC',
            skin_filename TEXT,
            created_at INTEGER NOT NULL
        );
        CREATE TABLE IF NOT EXISTS sessions (
            token_hash TEXT PRIMARY KEY,
            client_token TEXT NOT NULL,
            user_id TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            expires_at INTEGER NOT NULL,
            last_used_at INTEGER NOT NULL,
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
        );
        CREATE INDEX IF NOT EXISTS idx_sessions_user ON sessions(user_id);
        CREATE INDEX IF NOT EXISTS idx_sessions_exp ON sessions(expires_at);
        CREATE TABLE IF NOT EXISTS skin_history (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id TEXT NOT NULL,
            filename TEXT NOT NULL,
            variant TEXT NOT NULL,
            uploaded_at INTEGER NOT NULL,
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
        );
        CREATE INDEX IF NOT EXISTS idx_skin_history_user ON skin_history(user_id);
        CREATE TABLE IF NOT EXISTS friendships (
            user_a TEXT NOT NULL,
            user_b TEXT NOT NULL,
            status TEXT NOT NULL,
            requester_id TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            PRIMARY KEY (user_a, user_b),
            FOREIGN KEY (user_a) REFERENCES users(id) ON DELETE CASCADE,
            FOREIGN KEY (user_b) REFERENCES users(id) ON DELETE CASCADE
        );
        CREATE TABLE IF NOT EXISTS direct_messages (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            sender_id TEXT NOT NULL,
            recipient_id TEXT NOT NULL,
            body TEXT NOT NULL,
            msg_type TEXT NOT NULL DEFAULT 'text',
            room_id TEXT,
            created_at INTEGER NOT NULL,
            FOREIGN KEY (sender_id) REFERENCES users(id) ON DELETE CASCADE,
            FOREIGN KEY (recipient_id) REFERENCES users(id) ON DELETE CASCADE
        );
        CREATE INDEX IF NOT EXISTS idx_dm_pair ON direct_messages(sender_id, recipient_id, created_at);",
    )
    .map_err(|e| format!("Failed to initialize schema: {e}"))?;

    Ok(pool)
}

pub fn get_user_by_username(pool: &DbPool, username: &str) -> Result<Option<UserRecord>, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    conn.query_row(
        "SELECT id, username, password_hash, skin_variant, skin_filename FROM users WHERE username = ?1 COLLATE NOCASE",
        params![username],
        |row| {
            Ok(UserRecord {
                id: row.get(0)?,
                username: row.get(1)?,
                password_hash: row.get(2)?,
                skin_variant: row.get(3)?,
                skin_filename: row.get(4)?,
            })
        },
    )
    .optional()
    .map_err(|e| e.to_string())
}

pub fn get_user_by_id(pool: &DbPool, id: &str) -> Result<Option<UserRecord>, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    conn.query_row(
        "SELECT id, username, password_hash, skin_variant, skin_filename FROM users WHERE id = ?1",
        params![id],
        |row| {
            Ok(UserRecord {
                id: row.get(0)?,
                username: row.get(1)?,
                password_hash: row.get(2)?,
                skin_variant: row.get(3)?,
                skin_filename: row.get(4)?,
            })
        },
    )
    .optional()
    .map_err(|e| e.to_string())
}

pub fn create_user(
    pool: &DbPool,
    id: &str,
    username: &str,
    password_hash: &str,
) -> Result<(), String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let now = now_unix();
    conn.execute(
        "INSERT INTO users (id, username, password_hash, created_at) VALUES (?1, ?2, ?3, ?4)",
        params![id, username, password_hash, now],
    )
    .map_err(|e| e.to_string())?;
    Ok(())
}

pub fn create_session(
    pool: &DbPool,
    token_hash: &str,
    client_token: &str,
    user_id: &str,
    ttl_secs: i64,
) -> Result<i64, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let now = now_unix();
    let expires_at = now + ttl_secs;

    // Prune expired sessions and cap active sessions per user at 10
    conn.execute("DELETE FROM sessions WHERE expires_at <= ?1", params![now])
        .map_err(|e| e.to_string())?;
    conn.execute(
        "DELETE FROM sessions WHERE user_id = ?1 AND token_hash NOT IN (
            SELECT token_hash FROM sessions WHERE user_id = ?1 ORDER BY last_used_at DESC LIMIT 9
        )",
        params![user_id],
    )
    .map_err(|e| e.to_string())?;

    conn.execute(
        "INSERT INTO sessions (token_hash, client_token, user_id, created_at, expires_at, last_used_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?4)",
        params![token_hash, client_token, user_id, now, expires_at],
    )
    .map_err(|e| e.to_string())?;

    Ok(expires_at)
}

pub fn get_valid_session(
    pool: &DbPool,
    token_hash: &str,
) -> Result<Option<(SessionRecord, UserRecord)>, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let now = now_unix();
    let res = conn
        .query_row(
            "SELECT s.token_hash, s.client_token, s.user_id, s.expires_at,
                    u.id, u.username, u.password_hash, u.skin_variant, u.skin_filename
             FROM sessions s
             JOIN users u ON u.id = s.user_id
             WHERE s.token_hash = ?1 AND s.expires_at > ?2",
            params![token_hash, now],
            |row| {
                Ok((
                    SessionRecord {
                        token_hash: row.get(0)?,
                        client_token: row.get(1)?,
                        user_id: row.get(2)?,
                        expires_at: row.get(3)?,
                    },
                    UserRecord {
                        id: row.get(4)?,
                        username: row.get(5)?,
                        password_hash: row.get(6)?,
                        skin_variant: row.get(7)?,
                        skin_filename: row.get(8)?,
                    },
                ))
            },
        )
        .optional()
        .map_err(|e| e.to_string())?;

    if res.is_some() {
        let _ = conn.execute(
            "UPDATE sessions SET last_used_at = ?1 WHERE token_hash = ?2",
            params![now, token_hash],
        );
    }
    Ok(res)
}

pub fn rotate_session(
    pool: &DbPool,
    old_token_hash: &str,
    new_token_hash: &str,
    ttl_secs: i64,
) -> Result<i64, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let now = now_unix();
    let expires_at = now + ttl_secs;
    conn.execute(
        "UPDATE sessions SET token_hash = ?1, expires_at = ?2, last_used_at = ?3 WHERE token_hash = ?4",
        params![new_token_hash, expires_at, now, old_token_hash],
    )
    .map_err(|e| e.to_string())?;
    Ok(expires_at)
}

pub fn delete_session(pool: &DbPool, token_hash: &str) -> Result<(), String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    conn.execute(
        "DELETE FROM sessions WHERE token_hash = ?1",
        params![token_hash],
    )
    .map_err(|e| e.to_string())?;
    Ok(())
}

pub fn delete_all_user_sessions(pool: &DbPool, user_id: &str) -> Result<(), String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    conn.execute("DELETE FROM sessions WHERE user_id = ?1", params![user_id])
        .map_err(|e| e.to_string())?;
    Ok(())
}

pub fn set_user_skin(
    pool: &DbPool,
    user_id: &str,
    filename: Option<&str>,
    variant: &str,
) -> Result<(), String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    conn.execute(
        "UPDATE users SET skin_filename = ?1, skin_variant = ?2 WHERE id = ?3",
        params![filename, variant, user_id],
    )
    .map_err(|e| e.to_string())?;
    if let Some(fname) = filename {
        let now = now_unix();
        conn.execute(
            "INSERT INTO skin_history (user_id, filename, variant, uploaded_at) VALUES (?1, ?2, ?3, ?4)",
            params![user_id, fname, variant, now],
        )
        .map_err(|e| e.to_string())?;
    }
    Ok(())
}

pub fn get_skin_history(pool: &DbPool, user_id: &str) -> Result<Vec<SkinHistoryEntry>, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let mut stmt = conn
        .prepare(
            "SELECT filename, variant, uploaded_at FROM skin_history WHERE user_id = ?1 ORDER BY uploaded_at DESC LIMIT 50",
        )
        .map_err(|e| e.to_string())?;
    let rows = stmt
        .query_map(params![user_id], |row| {
            Ok(SkinHistoryEntry {
                filename: row.get(0)?,
                variant: row.get(1)?,
                uploaded_at: row.get(2)?,
            })
        })
        .map_err(|e| e.to_string())?;
    let mut list = Vec::new();
    for r in rows {
        list.push(r.map_err(|e| e.to_string())?);
    }
    Ok(list)
}

pub fn delete_skin_history_item(
    pool: &DbPool,
    user_id: &str,
    filename: &str,
) -> Result<bool, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let affected = conn
        .execute(
            "DELETE FROM skin_history WHERE user_id = ?1 AND filename = ?2",
            params![user_id, filename],
        )
        .map_err(|e| e.to_string())?;
    Ok(affected > 0)
}

#[derive(serde::Serialize)]
pub struct AdminStats {
    pub total_users: i64,
    pub users_with_skins: i64,
    pub total_skins_uploaded: i64,
    pub active_sessions: i64,
    pub active_users_24h: i64,
    pub active_users_7d: i64,
    pub new_users_24h: i64,
    pub new_users_7d: i64,
}

pub fn get_admin_stats(pool: &DbPool) -> Result<AdminStats, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let now = now_unix();
    let day_ago = now - 86_400;
    let week_ago = now - 7 * 86_400;

    let total_users: i64 = conn
        .query_row("SELECT COUNT(*) FROM users", [], |r| r.get(0))
        .map_err(|e| e.to_string())?;
    let users_with_skins: i64 = conn
        .query_row(
            "SELECT COUNT(*) FROM users WHERE skin_filename IS NOT NULL",
            [],
            |r| r.get(0),
        )
        .map_err(|e| e.to_string())?;
    let total_skins_uploaded: i64 = conn
        .query_row("SELECT COUNT(*) FROM skin_history", [], |r| r.get(0))
        .map_err(|e| e.to_string())?;
    let active_sessions: i64 = conn
        .query_row(
            "SELECT COUNT(*) FROM sessions WHERE expires_at > ?1",
            params![now],
            |r| r.get(0),
        )
        .map_err(|e| e.to_string())?;
    let active_users_24h: i64 = conn
        .query_row(
            "SELECT COUNT(DISTINCT user_id) FROM sessions WHERE last_used_at > ?1",
            params![day_ago],
            |r| r.get(0),
        )
        .map_err(|e| e.to_string())?;
    let active_users_7d: i64 = conn
        .query_row(
            "SELECT COUNT(DISTINCT user_id) FROM sessions WHERE last_used_at > ?1",
            params![week_ago],
            |r| r.get(0),
        )
        .map_err(|e| e.to_string())?;
    let new_users_24h: i64 = conn
        .query_row(
            "SELECT COUNT(*) FROM users WHERE created_at > ?1",
            params![day_ago],
            |r| r.get(0),
        )
        .map_err(|e| e.to_string())?;
    let new_users_7d: i64 = conn
        .query_row(
            "SELECT COUNT(*) FROM users WHERE created_at > ?1",
            params![week_ago],
            |r| r.get(0),
        )
        .map_err(|e| e.to_string())?;

    Ok(AdminStats {
        total_users,
        users_with_skins,
        total_skins_uploaded,
        active_sessions,
        active_users_24h,
        active_users_7d,
        new_users_24h,
        new_users_7d,
    })
}

fn ordered_pair<'a>(u1: &'a str, u2: &'a str) -> (&'a str, &'a str) {
    if u1 < u2 {
        (u1, u2)
    } else {
        (u2, u1)
    }
}

#[derive(Clone, Debug, serde::Serialize)]
pub struct FriendRow {
    pub user_id: String,
    pub username: String,
    pub status: String,
    pub requester_id: String,
    pub created_at: i64,
}

pub fn list_friendships(pool: &DbPool, user_id: &str) -> Result<Vec<FriendRow>, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let mut stmt = conn
        .prepare(
            "SELECT CASE WHEN f.user_a = ?1 THEN f.user_b ELSE f.user_a END AS peer_id,
                    u.username, f.status, f.requester_id, f.created_at
             FROM friendships f
             JOIN users u ON u.id = (CASE WHEN f.user_a = ?1 THEN f.user_b ELSE f.user_a END)
             WHERE f.user_a = ?1 OR f.user_b = ?1
             ORDER BY u.username ASC",
        )
        .map_err(|e| e.to_string())?;
    let rows = stmt
        .query_map(params![user_id], |r| {
            Ok(FriendRow {
                user_id: r.get(0)?,
                username: r.get(1)?,
                status: r.get(2)?,
                requester_id: r.get(3)?,
                created_at: r.get(4)?,
            })
        })
        .map_err(|e| e.to_string())?;
    let mut out = Vec::new();
    for r in rows {
        out.push(r.map_err(|e| e.to_string())?);
    }
    Ok(out)
}

pub fn are_friends(pool: &DbPool, u1: &str, u2: &str) -> Result<bool, String> {
    if u1 == u2 {
        return Ok(true);
    }
    let (a, b) = ordered_pair(u1, u2);
    let conn = pool.get().map_err(|e| e.to_string())?;
    let status: Option<String> = conn
        .query_row(
            "SELECT status FROM friendships WHERE user_a = ?1 AND user_b = ?2",
            params![a, b],
            |r| r.get(0),
        )
        .optional()
        .map_err(|e| e.to_string())?;
    Ok(status.as_deref() == Some("accepted"))
}

pub fn send_friend_request(pool: &DbPool, from_id: &str, to_id: &str) -> Result<&'static str, String> {
    if from_id == to_id {
        return Err("Cannot add yourself as a friend.".to_string());
    }
    let (a, b) = ordered_pair(from_id, to_id);
    let conn = pool.get().map_err(|e| e.to_string())?;
    let existing: Option<(String, String)> = conn
        .query_row(
            "SELECT status, requester_id FROM friendships WHERE user_a = ?1 AND user_b = ?2",
            params![a, b],
            |r| Ok((r.get(0)?, r.get(1)?)),
        )
        .optional()
        .map_err(|e| e.to_string())?;

    if let Some((status, req_id)) = existing {
        if status == "blocked" {
            return Err("Cannot send friend request.".to_string());
        }
        if status == "accepted" {
            return Ok("already_friends");
        }
        if status == "pending" && req_id != from_id {
            // Mutual request -> auto-accept!
            conn.execute(
                "UPDATE friendships SET status = 'accepted' WHERE user_a = ?1 AND user_b = ?2",
                params![a, b],
            )
            .map_err(|e| e.to_string())?;
            return Ok("accepted");
        }
        return Ok("already_pending");
    }

    let now = now_unix();
    conn.execute(
        "INSERT INTO friendships (user_a, user_b, status, requester_id, created_at) VALUES (?1, ?2, 'pending', ?3, ?4)",
        params![a, b, from_id, now],
    )
    .map_err(|e| e.to_string())?;
    Ok("pending")
}

pub fn respond_friend_request(
    pool: &DbPool,
    actor_id: &str,
    peer_id: &str,
    action: &str,
) -> Result<bool, String> {
    let (a, b) = ordered_pair(actor_id, peer_id);
    let conn = pool.get().map_err(|e| e.to_string())?;
    let affected = match action {
        "accept" => conn
            .execute(
                "UPDATE friendships SET status = 'accepted'
                 WHERE user_a = ?1 AND user_b = ?2 AND status = 'pending' AND requester_id != ?3",
                params![a, b, actor_id],
            )
            .map_err(|e| e.to_string())?,
        "decline" => conn
            .execute(
                "DELETE FROM friendships WHERE user_a = ?1 AND user_b = ?2 AND status = 'pending'",
                params![a, b],
            )
            .map_err(|e| e.to_string())?,
        "block" => conn
            .execute(
                "INSERT INTO friendships (user_a, user_b, status, requester_id, created_at)
                 VALUES (?1, ?2, 'blocked', ?3, ?4)
                 ON CONFLICT(user_a, user_b) DO UPDATE SET status = 'blocked', requester_id = ?3",
                params![a, b, actor_id, now_unix()],
            )
            .map_err(|e| e.to_string())?,
        _ => return Err("Invalid action.".to_string()),
    };
    Ok(affected > 0)
}

pub fn remove_friendship(pool: &DbPool, u1: &str, u2: &str) -> Result<bool, String> {
    let (a, b) = ordered_pair(u1, u2);
    let conn = pool.get().map_err(|e| e.to_string())?;
    let affected = conn
        .execute(
            "DELETE FROM friendships WHERE user_a = ?1 AND user_b = ?2",
            params![a, b],
        )
        .map_err(|e| e.to_string())?;
    Ok(affected > 0)
}

#[derive(Clone, Debug, serde::Serialize)]
pub struct DirectMessageRow {
    pub id: i64,
    pub sender_id: String,
    pub recipient_id: String,
    pub body: String,
    pub msg_type: String,
    pub room_id: Option<String>,
    pub created_at: i64,
}

pub fn save_direct_message(
    pool: &DbPool,
    sender_id: &str,
    recipient_id: &str,
    body: &str,
    msg_type: &str,
    room_id: Option<&str>,
) -> Result<DirectMessageRow, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let now = now_unix();
    conn.execute(
        "INSERT INTO direct_messages (sender_id, recipient_id, body, msg_type, room_id, created_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6)",
        params![sender_id, recipient_id, body, msg_type, room_id, now],
    )
    .map_err(|e| e.to_string())?;
    let id = conn.last_insert_rowid();
    Ok(DirectMessageRow {
        id,
        sender_id: sender_id.to_string(),
        recipient_id: recipient_id.to_string(),
        body: body.to_string(),
        msg_type: msg_type.to_string(),
        room_id: room_id.map(|s| s.to_string()),
        created_at: now,
    })
}

pub fn get_direct_messages(
    pool: &DbPool,
    u1: &str,
    u2: &str,
    limit: i64,
) -> Result<Vec<DirectMessageRow>, String> {
    let conn = pool.get().map_err(|e| e.to_string())?;
    let mut stmt = conn
        .prepare(
            "SELECT id, sender_id, recipient_id, body, msg_type, room_id, created_at
             FROM direct_messages
             WHERE (sender_id = ?1 AND recipient_id = ?2)
                OR (sender_id = ?2 AND recipient_id = ?1)
             ORDER BY id DESC LIMIT ?3",
        )
        .map_err(|e| e.to_string())?;
    let rows = stmt
        .query_map(params![u1, u2, limit], |r| {
            Ok(DirectMessageRow {
                id: r.get(0)?,
                sender_id: r.get(1)?,
                recipient_id: r.get(2)?,
                body: r.get(3)?,
                msg_type: r.get(4)?,
                room_id: r.get(5)?,
                created_at: r.get(6)?,
            })
        })
        .map_err(|e| e.to_string())?;
    let mut list = Vec::new();
    for r in rows {
        list.push(r.map_err(|e| e.to_string())?);
    }
    list.reverse();
    Ok(list)
}
