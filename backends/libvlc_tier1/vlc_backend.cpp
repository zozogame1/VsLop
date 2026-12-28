#include "vlc_backend.h"
#include <cstdint>
#include <sstream>
#include <iomanip>

VlcBackend::~VlcBackend() {
    if (player_) {
        libvlc_media_player_stop(player_);
        libvlc_media_player_release(player_);
    }
    if (equalizer_) libvlc_audio_equalizer_release(equalizer_);
    if (current_media_) libvlc_media_release(current_media_);
    if (vlc_) libvlc_release(vlc_);
}

bool VlcBackend::init(void* native_window_handle) {
    vlc_ = libvlc_new(0, nullptr);
    if (!vlc_) return false;

    player_ = libvlc_media_player_new(vlc_);
    if (!player_) return false;

    if (native_window_handle) {
#if defined(_WIN32)
        libvlc_media_player_set_hwnd(player_, native_window_handle);
#elif defined(__APPLE__)
        libvlc_media_player_set_nsobject(player_, native_window_handle);
#else
        libvlc_media_player_set_xwindow(
            player_, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(native_window_handle)));
#endif
    }
    return true;
}

bool VlcBackend::load_media(libvlc_media_t* media) {
    if (!media || !player_) return false;
    if (current_media_) libvlc_media_release(current_media_);
    current_media_ = media;
    libvlc_media_parse_with_options(
        current_media_,
        static_cast<libvlc_media_parse_flag_t>(libvlc_media_parse_local | libvlc_media_fetch_local),
        2000);
    libvlc_media_player_set_media(player_, current_media_);
    if (eq_enabled_ && equalizer_) {
        libvlc_media_player_set_equalizer(player_, equalizer_);
    }
    return true;
}

bool VlcBackend::open_file(const std::string& path) {
    return load_media(libvlc_media_new_path(vlc_, path.c_str()));
}

bool VlcBackend::open_disc(const std::string& disc_uri) {
    return load_media(libvlc_media_new_location(vlc_, disc_uri.c_str()));
}

void VlcBackend::play()  { if (player_) libvlc_media_player_play(player_); }
void VlcBackend::pause() { if (player_) libvlc_media_player_pause(player_); }
void VlcBackend::stop()  { if (player_) libvlc_media_player_stop(player_); }

void VlcBackend::seek_ms(int64_t position_ms) {
    if (player_) libvlc_media_player_set_time(player_, static_cast<libvlc_time_t>(position_ms));
}

void VlcBackend::set_volume(int percent) {
    if (player_) libvlc_audio_set_volume(player_, percent);
}

int VlcBackend::get_volume() const {
    return player_ ? libvlc_audio_get_volume(player_) : 100;
}

void VlcBackend::set_mute(bool mute) {
    if (player_) libvlc_audio_set_mute(player_, mute ? 1 : 0);
}

bool VlcBackend::is_muted() const {
    return player_ && libvlc_audio_get_mute(player_) > 0;
}

void VlcBackend::set_rate(float rate) {
    if (player_) libvlc_media_player_set_rate(player_, rate);
}

static std::vector<TrackInfo> collect_tracks(libvlc_track_description_t* desc) {
    std::vector<TrackInfo> list;
    for (auto* cur = desc; cur != nullptr; cur = cur->p_next) {
        TrackInfo info;
        info.id = cur->i_id;
        info.name = cur->psz_name ? cur->psz_name : "Piste";
        list.push_back(info);
    }
    if (desc) libvlc_track_description_list_release(desc);
    return list;
}

std::vector<TrackInfo> VlcBackend::get_audio_tracks() const {
    return player_ ? collect_tracks(libvlc_audio_get_track_description(player_)) : std::vector<TrackInfo>{};
}

void VlcBackend::set_audio_track(int track_id) {
    if (player_) libvlc_audio_set_track(player_, track_id);
}

std::vector<TrackInfo> VlcBackend::get_subtitle_tracks() const {
    return player_ ? collect_tracks(libvlc_video_get_spu_description(player_)) : std::vector<TrackInfo>{};
}

void VlcBackend::set_subtitle_track(int track_id) {
    if (player_) libvlc_video_set_spu(player_, track_id);
}

static std::string path_to_file_uri(const std::string& path) {
    std::ostringstream out;
#ifdef _WIN32
    out << "file:///";
#else
    out << "file://";
#endif
    for (unsigned char c : path) {
        if (c == '\\') out << '/';
        else if (c == ' ' || c == '#' || c == '%' || c == '?')
            out << '%' << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c);
        else out << static_cast<char>(c);
    }
    return out.str();
}

bool VlcBackend::add_subtitle_file(const std::string& path) {
    if (!player_) return false;
    std::string uri = path_to_file_uri(path);
    return libvlc_media_player_add_slave(player_, libvlc_media_slave_type_subtitle, uri.c_str(), true) == 0;
}

bool VlcBackend::take_snapshot(const std::string& output_path) {
    if (!player_ || !has_video_output()) return false;
    return libvlc_video_take_snapshot(player_, 0, output_path.c_str(), 0, 0) == 0;
}

std::string VlcBackend::get_engine_version() const {
    const char* v = libvlc_get_version();
    return v ? std::string("libvlc ") + v : "libvlc 3.0";
}

void VlcBackend::ensure_equalizer() {
    if (!equalizer_) equalizer_ = libvlc_audio_equalizer_new();
}

std::vector<std::string> VlcBackend::get_eq_presets() const {
    std::vector<std::string> res;
    unsigned int count = libvlc_audio_equalizer_get_preset_count();
    for (unsigned int i = 0; i < count; ++i) {
        const char* name = libvlc_audio_equalizer_get_preset_name(i);
        res.push_back(name ? name : "Preset");
    }
    return res;
}

std::vector<float> VlcBackend::get_eq_band_frequencies() const {
    std::vector<float> res;
    unsigned int count = libvlc_audio_equalizer_get_band_count();
    for (unsigned int i = 0; i < count; ++i) {
        res.push_back(libvlc_audio_equalizer_get_band_frequency(i));
    }
    return res;
}

void VlcBackend::set_eq_enabled(bool enabled) {
    eq_enabled_ = enabled;
    if (!player_) return;
    if (eq_enabled_) {
        ensure_equalizer();
        libvlc_media_player_set_equalizer(player_, equalizer_);
    } else {
        libvlc_media_player_set_equalizer(player_, nullptr);
    }
}

bool VlcBackend::is_eq_enabled() const {
    return eq_enabled_;
}

void VlcBackend::apply_eq_preset(unsigned int preset_index) {
    libvlc_equalizer_t* eq = libvlc_audio_equalizer_new_from_preset(preset_index);
    if (!eq) return;
    if (equalizer_) libvlc_audio_equalizer_release(equalizer_);
    equalizer_ = eq;
    if (eq_enabled_ && player_) {
        libvlc_media_player_set_equalizer(player_, equalizer_);
    }
}

void VlcBackend::set_eq_preamp(float db) {
    ensure_equalizer();
    if (!equalizer_) return;
    libvlc_audio_equalizer_set_preamp(equalizer_, db);
    if (eq_enabled_ && player_) libvlc_media_player_set_equalizer(player_, equalizer_);
}

float VlcBackend::get_eq_preamp() const {
    return equalizer_ ? libvlc_audio_equalizer_get_preamp(equalizer_) : 0.0f;
}

void VlcBackend::set_eq_band(unsigned int band_index, float db) {
    ensure_equalizer();
    if (!equalizer_) return;
    libvlc_audio_equalizer_set_amp_at_index(equalizer_, db, band_index);
    if (eq_enabled_ && player_) libvlc_media_player_set_equalizer(player_, equalizer_);
}

float VlcBackend::get_eq_band(unsigned int band_index) const {
    return equalizer_ ? libvlc_audio_equalizer_get_amp_at_index(equalizer_, band_index) : 0.0f;
}

bool VlcBackend::has_video_output() const {
    return player_ && libvlc_media_player_has_vout(player_) > 0;
}

bool VlcBackend::has_video_track() const {
    if (!current_media_) return false;
    libvlc_media_track_t** tracks = nullptr;
    unsigned count = libvlc_media_tracks_get(current_media_, &tracks);
    bool found = false;
    for (unsigned i = 0; i < count; ++i) {
        if (tracks[i] && tracks[i]->i_type == libvlc_track_video) {
            found = true;
            break;
        }
    }
    if (tracks) libvlc_media_tracks_release(tracks, count);
    return found;
}

bool VlcBackend::is_ended() const {
    return player_ && libvlc_media_player_get_state(player_) == libvlc_Ended;
}

int64_t VlcBackend::get_position_ms() const {
    return player_ ? static_cast<int64_t>(libvlc_media_player_get_time(player_)) : 0;
}

int64_t VlcBackend::get_duration_ms() const {
    return player_ ? static_cast<int64_t>(libvlc_media_player_get_length(player_)) : 0;
}

bool VlcBackend::is_playing() const {
    return player_ && libvlc_media_player_is_playing(player_) != 0;
}

static std::string take_meta(libvlc_media_t* m, libvlc_meta_t key) {
    char* raw = libvlc_media_get_meta(m, key);
    if (!raw) return "";
    std::string res(raw);
    libvlc_free(raw);
    return res;
}

MediaMetadata VlcBackend::get_metadata() const {
    MediaMetadata meta;
    if (!current_media_) return meta;
    meta.title = take_meta(current_media_, libvlc_meta_Title);
    meta.artist = take_meta(current_media_, libvlc_meta_Artist);
    meta.album = take_meta(current_media_, libvlc_meta_Album);
    meta.genre = take_meta(current_media_, libvlc_meta_Genre);
    meta.artwork_url = take_meta(current_media_, libvlc_meta_ArtworkURL);
    meta.duration_ms = get_duration_ms();
    return meta;
}