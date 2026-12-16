#pragma once
#include <cstdint>
#include <functional>
#include <string>

struct UpdateCheckResult {
    bool success = false;
    bool update_available = false;
    bool no_releases_yet = false;
    std::string current_version;
    std::string latest_version;
    std::string release_notes;
    std::string release_url;
    std::string asset_name;
    std::string download_url;
    std::string error_message;
};

using DownloadProgressCallback = std::function<bool(int64_t downloaded_bytes, int64_t total_bytes)>;

bool is_version_newer(const std::string& candidate, const std::string& current);

UpdateCheckResult check_github_updates(const std::string& owner,
                                       const std::string& repo,
                                       const std::string& current_version);

bool download_update_file(const std::string& url,
                          const std::string& dest_path,
                          DownloadProgressCallback on_progress,
                          std::string& error_out);