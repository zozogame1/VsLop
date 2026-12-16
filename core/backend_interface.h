#pragma once
#include <string>
#include <cstdint>

struct MediaMetadata {
    std::string title;
    std::string artist;
    std::string album;
    std::string genre;
    int64_t duration_ms = 0;
};

class IMediaBackend {
public:
    virtual ~IMediaBackend() = default;

    virtual bool init(void* native_window_handle) = 0;
    virtual bool open_file(const std::string& path) = 0;
    virtual bool open_disc(const std::string& disc_uri) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;

    virtual int64_t get_position_ms() const = 0;
    virtual int64_t get_duration_ms() const = 0;
    virtual bool is_playing() const = 0;
    virtual MediaMetadata get_metadata() const = 0;
};