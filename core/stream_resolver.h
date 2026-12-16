#pragma once
#include <cstdint>
#include <string>

struct ResolvedStream {
    bool success = false;
    bool ytdlp_missing = false;
    std::string stream_url;
    std::string canonical_url;
    std::string source_type; // "youtube" ou "stream"
    std::string title;
    std::string artist;
    int64_t duration_ms = 0;
    std::string error_message;
};

std::string find_ytdlp_executable();
ResolvedStream resolve_stream_with_ytdlp(const std::string& page_url, bool audio_only);