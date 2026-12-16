#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct MediaMetadata {
    std::string title;
    std::string artist;
    std::string album;
    std::string genre;
    std::string artwork_url;
    int64_t duration_ms = 0;
};

struct TrackInfo {
    int id = -1;
    std::string name;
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
    virtual void seek_ms(int64_t position_ms) = 0;

    virtual void set_volume(int percent) = 0;
    virtual int get_volume() const = 0;
    virtual void set_mute(bool mute) = 0;
    virtual bool is_muted() const = 0;
    virtual void set_rate(float rate) = 0;

    virtual std::vector<TrackInfo> get_audio_tracks() const = 0;
    virtual void set_audio_track(int track_id) = 0;
    virtual std::vector<TrackInfo> get_subtitle_tracks() const = 0;
    virtual void set_subtitle_track(int track_id) = 0;
    virtual bool add_subtitle_file(const std::string& path) = 0;

    virtual bool has_video_output() const = 0;
    virtual bool has_video_track() const = 0;

    virtual int64_t get_position_ms() const = 0;
    virtual int64_t get_duration_ms() const = 0;
    virtual bool is_playing() const = 0;
    virtual MediaMetadata get_metadata() const = 0;
};