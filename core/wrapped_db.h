#pragma once
#include "backend_interface.h"
#include <string>
#include <vector>
#include <cstdint>

struct sqlite3;

struct WrappedEntry {
    std::string primary;
    std::string secondary;
    double minutes = 0.0;
    int plays = 0;
};

struct WrappedReport {
    std::string period_label;
    double total_minutes = 0.0;
    int total_plays = 0;
    int unique_tracks = 0;
    int unique_artists = 0;
    std::vector<WrappedEntry> top_artists;
    std::vector<WrappedEntry> top_tracks;
    std::vector<WrappedEntry> top_platforms;
    std::vector<WrappedEntry> top_sources;
};

class WrappedDB {
public:
    WrappedDB() = default;
    ~WrappedDB();

    bool open(const std::string& db_path);
    void log_play(const std::string& uri, const std::string& source_type,
                  const MediaMetadata& meta, int64_t listened_ms,
                  const std::string& os_platform);

    WrappedReport get_wrapped_report(int days_back, const std::string& period_label);
    std::string generate_wrapped_summary(int year);

    int get_wrapped_interval_days();
    void set_wrapped_interval_days(int days);
    int64_t get_last_wrapped_shown_at();
    void set_last_wrapped_shown_at(int64_t ts);
    bool should_auto_show_wrapped(int64_t now_ts);

    void add_library_folder(const std::string& path);
    void remove_library_folder(const std::string& path);
    std::vector<std::string> get_library_folders();

private:
    std::string get_setting(const std::string& key, const std::string& default_val);
    void set_setting(const std::string& key, const std::string& value);
    sqlite3* db_ = nullptr;
};