#include "wrapped_db.h"
#include "sqlite3.h"
#include <ctime>
#include <sstream>

WrappedDB::~WrappedDB() {
    if (db_) sqlite3_close(db_);
}

bool WrappedDB::open(const std::string& db_path) {
    if (sqlite3_open(db_path.c_str(), &db_) != SQLITE_OK) return false;

    const char* schema =
        "CREATE TABLE IF NOT EXISTS media_items ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  source_type TEXT NOT NULL,"
        "  source_uri TEXT UNIQUE NOT NULL,"
        "  title TEXT NOT NULL,"
        "  artist TEXT DEFAULT 'Artiste inconnu',"
        "  album TEXT DEFAULT '',"
        "  duration_ms INTEGER DEFAULT 0,"
        "  first_seen_at INTEGER NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS play_history ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  media_id INTEGER NOT NULL,"
        "  started_at INTEGER NOT NULL,"
        "  listened_ms INTEGER NOT NULL,"
        "  completed INTEGER NOT NULL,"
        "  os_platform TEXT NOT NULL,"
        "  FOREIGN KEY (media_id) REFERENCES media_items(id)"
        ");";

    return sqlite3_exec(db_, schema, nullptr, nullptr, nullptr) == SQLITE_OK;
}

void WrappedDB::log_play(const std::string& uri, const std::string& source_type,
                         const MediaMetadata& meta, int64_t listened_ms,
                         const std::string& os_platform) {
    if (!db_ || listened_ms < 5000) return;

    int64_t now = static_cast<int64_t>(std::time(nullptr));
    std::string title = meta.title.empty() ? uri : meta.title;
    std::string artist = meta.artist.empty() ? "Artiste inconnu" : meta.artist;

    const char* upsert_sql =
        "INSERT INTO media_items (source_type, source_uri, title, artist, album, duration_ms, first_seen_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(source_uri) DO UPDATE SET title=excluded.title, artist=excluded.artist;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, upsert_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, source_type.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, uri.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, artist.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 5, meta.album.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 6, meta.duration_ms);
        sqlite3_bind_int64(stmt, 7, now);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    int64_t media_id = -1;
    if (sqlite3_prepare_v2(db_, "SELECT id FROM media_items WHERE source_uri = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, uri.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) media_id = sqlite3_column_int64(stmt, 0);
        sqlite3_finalize(stmt);
    }
    if (media_id < 0) return;

    int completed = (meta.duration_ms > 0 && listened_ms * 2 >= meta.duration_ms) || (listened_ms >= 180000) ? 1 : 0;
    const char* hist_sql =
        "INSERT INTO play_history (media_id, started_at, listened_ms, completed, os_platform) "
        "VALUES (?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(db_, hist_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, media_id);
        sqlite3_bind_int64(stmt, 2, now);
        sqlite3_bind_int64(stmt, 3, listened_ms);
        sqlite3_bind_int(stmt, 4, completed);
        sqlite3_bind_text(stmt, 5, os_platform.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

std::string WrappedDB::generate_wrapped_summary(int year) {
    if (!db_) return "Base de donnÃ©es non initialisÃ©e.";

    std::ostringstream out;
    out << "=== VsLop Wrapped " << year << " ===\n\n";

    const char* top_artists_sql =
        "SELECT m.artist, SUM(h.listened_ms) / 60000.0 AS mins, COUNT(*) AS plays "
        "FROM play_history h JOIN media_items m ON h.media_id = m.id "
        "WHERE strftime('%Y', h.started_at, 'unixepoch') = ? "
        "GROUP BY m.artist ORDER BY mins DESC LIMIT 5;";

    sqlite3_stmt* stmt = nullptr;
    std::string year_str = std::to_string(year);

    out << "Top Artistes :\n";
    if (sqlite3_prepare_v2(db_, top_artists_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, year_str.c_str(), -1, SQLITE_TRANSIENT);
        int rank = 1;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            out << rank++ << ". " << sqlite3_column_text(stmt, 0)
                << " (" << static_cast<int>(sqlite3_column_double(stmt, 1)) << " min, "
                << sqlite3_column_int(stmt, 2) << " Ã©coutes)\n";
        }
        sqlite3_finalize(stmt);
    }

    const char* top_tracks_sql =
        "SELECT m.title, m.artist, COUNT(*) AS plays "
        "FROM play_history h JOIN media_items m ON h.media_id = m.id "
        "WHERE strftime('%Y', h.started_at, 'unixepoch') = ? "
        "GROUP BY m.id ORDER BY plays DESC LIMIT 5;";

    out << "\nTop Titres :\n";
    if (sqlite3_prepare_v2(db_, top_tracks_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, year_str.c_str(), -1, SQLITE_TRANSIENT);
        int rank = 1;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            out << rank++ << ". " << sqlite3_column_text(stmt, 0)
                << " - " << sqlite3_column_text(stmt, 1)
                << " (" << sqlite3_column_int(stmt, 2) << " Ã©coutes)\n";
        }
        sqlite3_finalize(stmt);
    }

    return out.str();
}