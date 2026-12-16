#pragma once
#include "backend_interface.h"
#include <string>
#include <cstdint>

struct sqlite3;

class WrappedDB {
public:
    WrappedDB() = default;
    ~WrappedDB();

    bool open(const std::string& db_path);
    void log_play(const std::string& uri, const std::string& source_type,
                  const MediaMetadata& meta, int64_t listened_ms,
                  const std::string& os_platform);
    std::string generate_wrapped_summary(int year);

private:
    sqlite3* db_ = nullptr;
};