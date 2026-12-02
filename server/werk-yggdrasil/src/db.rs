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
        CREATE INDEX IF NOT EXISTS idx_skin_history_user ON skin_history(user_id);",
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
