#include "wrapped_db.h"
#include "sqlite3.h"
#include <ctime>
#include <cstdlib>
#include <sstream>

static std::string safe_col_text(sqlite3_stmt* stmt, int col) {
    const unsigned char* raw = sqlite3_column_text(stmt, col);
    return raw ? reinterpret_cast<const char*>(raw) : "";
}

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
        ");"
        "CREATE TABLE IF NOT EXISTS settings ("
        "  key TEXT PRIMARY KEY,"
        "  value TEXT NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS library_folders ("
        "  path TEXT PRIMARY KEY,"
        "  added_at INTEGER NOT NULL"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_history_started ON play_history(started_at);";

    return sqlite3_exec(db_, schema, nullptr, nullptr, nullptr) == SQLITE_OK;
}

std::string WrappedDB::get_setting(const std::string& key, const std::string& default_val) {
    if (!db_) return default_val;
    sqlite3_stmt* stmt = nullptr;
    std::string result = default_val;
    if (sqlite3_prepare_v2(db_, "SELECT value FROM settings WHERE key = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            result = safe_col_text(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return result;
}

void WrappedDB::set_setting(const std::string& key, const std::string& value) {
    if (!db_) return;
    const char* sql =
        "INSERT INTO settings (key, value) VALUES (?, ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, value.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

int WrappedDB::get_wrapped_interval_days() {
    std::string val = get_setting("wrapped_interval_days", "7");
    return std::atoi(val.c_str());
}

void WrappedDB::set_wrapped_interval_days(int days) {
    set_setting("wrapped_interval_days", std::to_string(days));
}

int64_t WrappedDB::get_last_wrapped_shown_at() {
    std::string val = get_setting("last_wrapped_shown_at", "0");
    return static_cast<int64_t>(std::strtoll(val.c_str(), nullptr, 10));
}

void WrappedDB::set_last_wrapped_shown_at(int64_t ts) {
    set_setting("last_wrapped_shown_at", std::to_string(ts));
}

bool WrappedDB::should_auto_show_wrapped(int64_t now_ts) {
    if (!db_) return false;
    int interval_days = get_wrapped_interval_days();
    if (interval_days <= 0) return false;

    int64_t interval_sec = static_cast<int64_t>(interval_days) * 86400LL;
    int64_t last_shown = get_last_wrapped_shown_at();
    int64_t reference_ts = last_shown;

    if (reference_ts <= 0) {
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db_, "SELECT MIN(started_at) FROM play_history;", -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_type(stmt, 0) != SQLITE_NULL) {
                reference_ts = sqlite3_column_int64(stmt, 0);
            }
            sqlite3_finalize(stmt);
        }
        if (reference_ts <= 0) return false;
    }

    if (now_ts - reference_ts < interval_sec) return false;

    int plays_in_period = 0;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM play_history WHERE started_at >= ?;", -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, now_ts - interval_sec);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            plays_in_period = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    return plays_in_period > 0;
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
        "ON CONFLICT(source_uri) DO UPDATE SET title=excluded.title, artist=excluded.artist, album=excluded.album;";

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

WrappedReport WrappedDB::get_wrapped_report(int days_back, const std::string& period_label) {
    WrappedReport report;
    report.period_label = period_label;
    if (!db_) return report;

    int64_t now = static_cast<int64_t>(std::time(nullptr));
    int64_t since_ts = (days_back > 0) ? (now - static_cast<int64_t>(days_back) * 86400LL) : 0;

    sqlite3_stmt* stmt = nullptr;
    const char* totals_sql =
        "SELECT COALESCE(SUM(h.listened_ms), 0) / 60000.0, COUNT(*), "
        "       COUNT(DISTINCT h.media_id), COUNT(DISTINCT m.artist) "
        "FROM play_history h JOIN media_items m ON h.media_id = m.id "
        "WHERE h.started_at >= ?;";
    if (sqlite3_prepare_v2(db_, totals_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, since_ts);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            report.total_minutes = sqlite3_column_double(stmt, 0);
            report.total_plays = sqlite3_column_int(stmt, 1);
            report.unique_tracks = sqlite3_column_int(stmt, 2);
            report.unique_artists = sqlite3_column_int(stmt, 3);
        }
        sqlite3_finalize(stmt);
    }

    const char* artists_sql =
        "SELECT m.artist, SUM(h.listened_ms) / 60000.0 AS mins, COUNT(*) AS plays "
        "FROM play_history h JOIN media_items m ON h.media_id = m.id "
        "WHERE h.started_at >= ? "
        "GROUP BY m.artist ORDER BY mins DESC LIMIT 5;";
    if (sqlite3_prepare_v2(db_, artists_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, since_ts);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            WrappedEntry e;
            e.primary = safe_col_text(stmt, 0);
            e.minutes = sqlite3_column_double(stmt, 1);
            e.plays = sqlite3_column_int(stmt, 2);
            report.top_artists.push_back(e);
        }
        sqlite3_finalize(stmt);
    }

    const char* tracks_sql =
        "SELECT m.title, m.artist, SUM(h.listened_ms) / 60000.0 AS mins, COUNT(*) AS plays "
        "FROM play_history h JOIN media_items m ON h.media_id = m.id "
        "WHERE h.started_at >= ? "
        "GROUP BY m.id ORDER BY plays DESC, mins DESC LIMIT 5;";
    if (sqlite3_prepare_v2(db_, tracks_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, since_ts);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            WrappedEntry e;
            e.primary = safe_col_text(stmt, 0);
            e.secondary = safe_col_text(stmt, 1);
            e.minutes = sqlite3_column_double(stmt, 2);
            e.plays = sqlite3_column_int(stmt, 3);
            report.top_tracks.push_back(e);
        }
        sqlite3_finalize(stmt);
    }

    const char* os_sql =
        "SELECT h.os_platform, SUM(h.listened_ms) / 60000.0 AS mins, COUNT(*) AS plays "
        "FROM play_history h WHERE h.started_at >= ? "
        "GROUP BY h.os_platform ORDER BY mins DESC;";
    if (sqlite3_prepare_v2(db_, os_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, since_ts);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            WrappedEntry e;
            e.primary = safe_col_text(stmt, 0);
            e.minutes = sqlite3_column_double(stmt, 1);
            e.plays = sqlite3_column_int(stmt, 2);
            report.top_platforms.push_back(e);
        }
        sqlite3_finalize(stmt);
    }

    const char* src_sql =
        "SELECT m.source_type, SUM(h.listened_ms) / 60000.0 AS mins, COUNT(*) AS plays "
        "FROM play_history h JOIN media_items m ON h.media_id = m.id "
        "WHERE h.started_at >= ? "
        "GROUP BY m.source_type ORDER BY mins DESC;";
    if (sqlite3_prepare_v2(db_, src_sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, since_ts);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            WrappedEntry e;
            e.primary = safe_col_text(stmt, 0);
            e.minutes = sqlite3_column_double(stmt, 1);
            e.plays = sqlite3_column_int(stmt, 2);
            report.top_sources.push_back(e);
        }
        sqlite3_finalize(stmt);
    }

    return report;
}

std::string WrappedDB::generate_wrapped_summary(int year) {
    WrappedReport r = get_wrapped_report(365, std::to_string(year));
    std::ostringstream out;
    out << "=== VsLop Wrapped (" << r.period_label << ") ===\n";
    out << "Total: " << static_cast<int>(r.total_minutes) << " min, " << r.total_plays << " lectures\n\n";
    out << "Top Artistes:\n";
    for (size_t i = 0; i < r.top_artists.size(); ++i) {
        out << (i + 1) << ". " << r.top_artists[i].primary
            << " (" << static_cast<int>(r.top_artists[i].minutes) << " min, "
            << r.top_artists[i].plays << ")\n";
    }
    return out.str();
}
void WrappedDB::add_library_folder(const std::string& path) {
    if (!db_ || path.empty()) return;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "INSERT OR IGNORE INTO library_folders (path, added_at) VALUES (?, ?);", -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, static_cast<int64_t>(std::time(nullptr)));
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void WrappedDB::remove_library_folder(const std::string& path) {
    if (!db_ || path.empty()) return;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "DELETE FROM library_folders WHERE path = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

std::vector<std::string> WrappedDB::get_library_folders() {
    std::vector<std::string> folders;
    if (!db_) return folders;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT path FROM library_folders ORDER BY added_at ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            folders.push_back(safe_col_text(stmt, 0));
        }
        sqlite3_finalize(stmt);
    }
    return folders;
}