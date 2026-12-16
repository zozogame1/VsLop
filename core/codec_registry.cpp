#include "codec_registry.h"
#include <algorithm>
#include <cctype>
#include <vector>

struct FormatRule {
    const char* ext;
    const char* name;
    int max_supported_tier;
    const char* min_os_hint;
};

static const std::vector<FormatRule> kRules = {
    {"mp3",  "MP3 Audio",          3, "Windows 95 / Classic Mac OS / Linux"},
    {"wav",  "WAV Audio",          3, "Windows 95 / Classic Mac OS / Linux"},
    {"avi",  "AVI Video",          2, "Windows 98SE / Mac OS X 10.4 / Linux"},
    {"ogg",  "Ogg Vorbis",         2, "Windows 98SE / Mac OS X 10.4 / Linux"},
    {"flac", "FLAC Lossless",      1, "Windows XP SP3 / macOS 10.10 / Linux (Tier 1)"},
    {"opus", "Opus Audio",         1, "Windows XP SP3 / macOS 10.10 / Linux (Tier 1)"},
    {"mkv",  "Matroska Video",     1, "Windows XP SP3 / macOS 10.10 / Linux (Tier 1)"},
    {"webm", "WebM / VP9 / AV1",   1, "Windows XP SP3 / macOS 10.10 / Linux (Tier 1)"},
    {"mp4",  "MP4 / H.264 / HEVC", 1, "Windows XP SP3 / macOS 10.10 / Linux (Tier 1)"}
};

CompatibilityResult check_format_support(const std::string& extension, int current_tier) {
    std::string ext = extension;
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    for (const auto& rule : kRules) {
        if (ext == rule.ext) {
            if (current_tier <= rule.max_supported_tier) {
                return {true, ""};
            }
            return {
                false,
                std::string("Format non supportÃ© sur cette version rÃ©tro : ") + rule.name +
                ".\nVersion minimale requise : " + rule.min_os_hint
            };
        }
    }
    return {current_tier == 1, "Format non reconnu par ce build rÃ©tro."};
}