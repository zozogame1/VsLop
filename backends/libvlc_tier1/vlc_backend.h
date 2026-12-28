#pragma once
#ifdef _MSC_VER
#include <BaseTsd.h>
#endif
#include "backend_interface.h"
#if defined(_MSC_VER) && !defined(_WIN64)
#  include <BaseTsd.h>
#  define ssize_t vlc_msvc_ssize_t
#  include <vlc/vlc.h>
#  undef ssize_t
#else
#  include <vlc/vlc.h>
#endif

class VlcBackend : public IMediaBackend {
public:
    VlcBackend() = default;
    ~VlcBackend() override;

    bool init(void* native_window_handle) override;
    bool open_file(const std::string& path) override;
    bool open_disc(const std::string& disc_uri) override;
    void play() override;
    void pause() override;
    void stop() override;
    void seek_ms(int64_t position_ms) override;

    void set_volume(int percent) override;
    int get_volume() const override;
    void set_mute(bool mute) override;
    bool is_muted() const override;
    void set_rate(float rate) override;

    std::vector<TrackInfo> get_audio_tracks() const override;
    void set_audio_track(int track_id) override;
    std::vector<TrackInfo> get_subtitle_tracks() const override;
    void set_subtitle_track(int track_id) override;
    bool add_subtitle_file(const std::string& path) override;

    bool take_snapshot(const std::string& output_path) override;
    std::string get_engine_version() const override;

    std::vector<std::string> get_eq_presets() const override;
    std::vector<float> get_eq_band_frequencies() const override;
    void set_eq_enabled(bool enabled) override;
    bool is_eq_enabled() const override;
    void apply_eq_preset(unsigned int preset_index) override;
    void set_eq_preamp(float db) override;
    float get_eq_preamp() const override;
    void set_eq_band(unsigned int band_index, float db) override;
    float get_eq_band(unsigned int band_index) const override;

    bool has_video_output() const override;
    bool has_video_track() const override;
    bool is_ended() const override;

    int64_t get_position_ms() const override;
    int64_t get_duration_ms() const override;
    bool is_playing() const override;
    MediaMetadata get_metadata() const override;

private:
    bool load_media(libvlc_media_t* media);
    void ensure_equalizer();
    libvlc_instance_t* vlc_ = nullptr;
    libvlc_media_player_t* player_ = nullptr;
    libvlc_media_t* current_media_ = nullptr;
    libvlc_equalizer_t* equalizer_ = nullptr;
    bool eq_enabled_ = false;
};