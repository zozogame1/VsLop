#include "vlc_backend.h"
#include <cstdint>

VlcBackend::~VlcBackend() {
    if (player_) {
        libvlc_media_player_stop(player_);
        libvlc_media_player_release(player_);
    }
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
    libvlc_media_parse_with_options(current_media_, libvlc_media_parse_local, 1000);
    libvlc_media_player_set_media(player_, current_media_);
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
    meta.duration_ms = get_duration_ms();
    return meta;
}