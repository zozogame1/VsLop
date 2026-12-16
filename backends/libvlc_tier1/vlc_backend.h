#pragma once
#ifdef _MSC_VER
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#endif
#include "backend_interface.h"
#include <vlc/vlc.h>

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

    int64_t get_position_ms() const override;
    int64_t get_duration_ms() const override;
    bool is_playing() const override;
    MediaMetadata get_metadata() const override;

private:
    bool load_media(libvlc_media_t* media);
    libvlc_instance_t* vlc_ = nullptr;
    libvlc_media_player_t* player_ = nullptr;
    libvlc_media_t* current_media_ = nullptr;
};