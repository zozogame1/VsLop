#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#include <wx/wx.h>
#include <wx/settings.h>
#include <wx/filename.h>
#include <wx/dir.h>
#include <wx/dnd.h>
#include <wx/dcbuffer.h>
#include <wx/scrolwin.h>
#include <wx/statline.h>
#include <wx/listbox.h>
#include <wx/notebook.h>
#include <wx/image.h>
#include <wx/bmpbndl.h>
#include <wx/stdpaths.h>
#include <wx/progdlg.h>
#include "vlc_backend.h"
#include "codec_registry.h"
#include "wrapped_db.h"
#include "playlist.h"
#include "version.h"
#include "updater.h"
#include "stream_resolver.h"
#include "sqlite3.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <map>

#ifdef __WXGTK__
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#undef None
#endif

enum {
    ID_OPEN_FOLDER = 1001,
    ID_OPEN_YOUTUBE,
    ID_OPEN_DISC,
    ID_OPEN_URL,
    ID_PLAY_PAUSE,
    ID_STOP,
    ID_PREV,
    ID_NEXT,
    ID_SHUFFLE,
    ID_REPEAT,
    ID_TOGGLE_SIDEBAR,
    ID_FULLSCREEN,
    ID_MUTE,
    ID_LOAD_SUB,
    ID_WRAPPED,
    ID_SNAPSHOT,
    ID_EQUALIZER,
    ID_CHECK_UPDATES,
    ID_ABOUT,
    ID_RATE_05,
    ID_RATE_10,
    ID_RATE_125,
    ID_RATE_15,
    ID_RATE_20,
    ID_TIMER,
    ID_HUD_TIMER,
    ID_AUDIO_TRACK_BASE = 2000,
    ID_SUB_TRACK_BASE   = 3000
};

enum class MediaIcon {
    Play, Pause, Stop, Prev, Next, Fullscreen, Playlist, Shuffle, Repeat, Volume, Mute
};

static wxString GetIconsDir() {
    wxFileName exe(wxStandardPaths::Get().GetExecutablePath());
    wxFileName dir(exe.GetPath(), "");
    dir.AppendDir("assets");
    dir.AppendDir("icons");
    return dir.GetPath();
}

static const char* GetFallbackSvg(const std::string& name) {
    if (name == "play")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><polygon points='6,4 20,12 6,20' fill='#2b303a'/></svg>";
    if (name == "pause")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><rect x='5' y='4' width='5' height='16' rx='1' fill='#2b303a'/><rect x='14' y='4' width='5' height='16' rx='1' fill='#2b303a'/></svg>";
    if (name == "stop")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><rect x='5' y='5' width='14' height='14' rx='1.5' fill='#2b303a'/></svg>";
    if (name == "previous")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><rect x='4' y='5' width='3' height='14' fill='#2b303a'/><polygon points='19,5 8,12 19,19' fill='#2b303a'/></svg>";
    if (name == "next")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><polygon points='5,5 16,12 5,19' fill='#2b303a'/><rect x='17' y='5' width='3' height='14' fill='#2b303a'/></svg>";
    if (name == "fullscreen")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#2b303a' stroke-width='2.2' stroke-linecap='round'><polyline points='4,9 4,4 9,4'/><polyline points='15,4 20,4 20,9'/><polyline points='20,15 20,20 15,20'/><polyline points='9,20 4,20 4,15'/></svg>";
    if (name == "playlist")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#2b303a' stroke-width='2.2' stroke-linecap='round'><line x1='4' y1='6' x2='20' y2='6'/><line x1='4' y1='12' x2='20' y2='12'/><line x1='4' y1='18' x2='14' y2='18'/></svg>";
    if (name == "shuffle_on" || name == "shuffle_off")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#2b303a' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'><polyline points='16,3 21,3 21,8'/><line x1='4' y1='20' x2='21' y2='3'/><polyline points='21,16 21,21 16,21'/><line x1='15' y1='15' x2='21' y2='21'/><line x1='4' y1='4' x2='9' y2='9'/></svg>";
    if (name == "repeat_one")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#e67814' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'><polyline points='17,1 21,5 17,9'/><path d='M3,11V9a4,4 0 0 1 4-4h14'/><polyline points='7,23 3,19 7,15'/><path d='M21,13v2a4,4 0 0 1-4,4H3'/><text x='12' y='15' text-anchor='middle' font-size='8' font-family='sans-serif' fill='#e67814' stroke='none'>1</text></svg>";
    if (name == "repeat_all")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#1e78e1' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'><polyline points='17,1 21,5 17,9'/><path d='M3,11V9a4,4 0 0 1 4-4h14'/><polyline points='7,23 3,19 7,15'/><path d='M21,13v2a4,4 0 0 1-4,4H3'/></svg>";
    if (name == "repeat_off")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#2b303a' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'><polyline points='17,1 21,5 17,9'/><path d='M3,11V9a4,4 0 0 1 4-4h14'/><polyline points='7,23 3,19 7,15'/><path d='M21,13v2a4,4 0 0 1-4,4H3'/></svg>";
    if (name == "volume_muted")
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#c83232' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'><polygon points='3,9 7,9 12,5 12,19 7,15 3,15' fill='#2b303a' stroke='#2b303a'/><line x1='16' y1='9' x2='21' y2='15'/><line x1='21' y1='9' x2='16' y2='15'/></svg>";
    return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='#2b303a' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'><polygon points='3,9 7,9 12,5 12,19 7,15 3,15' fill='#2b303a'/><path d='M15.5,8.5a5,5 0 0 1 0,7'/><path d='M18.5,5.5a9,9 0 0 1 0,13'/></svg>";
}


static wxBitmap TintIconForTheme(const wxBitmap& bmp) {
    if (!bmp.IsOk()) return bmp;
    const wxColour bg = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
    const double bg_lum = (0.299 * bg.Red() + 0.587 * bg.Green() + 0.114 * bg.Blue()) / 255.0;
    if (bg_lum >= 0.5) return bmp;

    const wxColour fg = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT);
    wxImage img = bmp.ConvertToImage();
    unsigned char* rgb = img.GetData();
    if (!rgb) return bmp;

    const int count = img.GetWidth() * img.GetHeight();
    for (int i = 0; i < count; ++i) {
        const unsigned char r = rgb[i * 3 + 0];
        const unsigned char g = rgb[i * 3 + 1];
        const unsigned char b = rgb[i * 3 + 2];
        const int max_c = std::max(r, std::max(g, b));
        const int min_c = std::min(r, std::min(g, b));
        if ((max_c - min_c) < 20 && max_c < 140) {
            rgb[i * 3 + 0] = fg.Red();
            rgb[i * 3 + 1] = fg.Green();
            rgb[i * 3 + 2] = fg.Blue();
        }
    }
    return wxBitmap(img);
}

static wxBitmapBundle TintIconForTheme(const wxBitmapBundle& bundle) {
    if (!bundle.IsOk()) return bundle;
    wxSize sz = bundle.GetDefaultSize();
    if (sz.x <= 0 || sz.y <= 0) sz = wxSize(16, 16);
    return wxBitmapBundle::FromBitmap(TintIconForTheme(bundle.GetBitmap(sz)));
}

static wxBitmapBundle LoadMediaIcon(const std::string& name) {
    static const wxSize kIconSize(16, 16);
    wxString dir = GetIconsDir();

    wxFileName svg_fn(dir, wxString::FromUTF8((name + ".svg").c_str()));
    if (svg_fn.FileExists()) {
        wxLogNull no_log;
        wxBitmapBundle bundle = wxBitmapBundle::FromSVGFile(svg_fn.GetFullPath(), kIconSize);
        if (bundle.IsOk()) return TintIconForTheme(bundle);
    }

    wxFileName png_fn(dir, wxString::FromUTF8((name + ".png").c_str()));
    if (png_fn.FileExists()) {
        wxLogNull no_log;
        wxImage img;
        if (img.LoadFile(png_fn.GetFullPath()) && img.IsOk()) {
            if (img.GetWidth() != kIconSize.x || img.GetHeight() != kIconSize.y) {
                img.Rescale(kIconSize.x, kIconSize.y, wxIMAGE_QUALITY_HIGH);
            }
            return TintIconForTheme(wxBitmapBundle::FromBitmap(wxBitmap(img)));
        }
    }

    return TintIconForTheme(wxBitmapBundle::FromSVG(GetFallbackSvg(name), kIconSize));
}

static wxBitmapBundle MakeMediaIcon(MediaIcon type, const wxColour& fg) {
    bool active = (fg.Blue() > 150);
    bool orange = (fg.Red() > 180 && fg.Green() > 90);
    switch (type) {
        case MediaIcon::Play:       return LoadMediaIcon("play");
        case MediaIcon::Pause:      return LoadMediaIcon("pause");
        case MediaIcon::Stop:       return LoadMediaIcon("stop");
        case MediaIcon::Prev:       return LoadMediaIcon("previous");
        case MediaIcon::Next:       return LoadMediaIcon("next");
        case MediaIcon::Fullscreen: return LoadMediaIcon("fullscreen");
        case MediaIcon::Playlist:   return LoadMediaIcon("playlist");
        case MediaIcon::Shuffle:    return LoadMediaIcon(active ? "shuffle_on" : "shuffle_off");
        case MediaIcon::Repeat:     return LoadMediaIcon(orange ? "repeat_one" : (active ? "repeat_all" : "repeat_off"));
        case MediaIcon::Volume:     return LoadMediaIcon("volume_high");
        case MediaIcon::Mute:       return LoadMediaIcon("volume_muted");
    }
    return LoadMediaIcon("play");
}

class SeekBar : public wxPanel {
public:
    SeekBar(wxWindow* parent, bool live_drag, const wxSize& size = wxSize(-1, 22))
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, size, wxFULL_REPAINT_ON_RESIZE),
          live_drag_(live_drag) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetMinSize(size);
        SetCursor(wxCursor(wxCURSOR_HAND));

        Bind(wxEVT_PAINT, &SeekBar::OnPaint, this);
        Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {
            Refresh(false);
            e.Skip();
        });
        Bind(wxEVT_LEFT_DOWN, &SeekBar::OnLeftDown, this);
        Bind(wxEVT_MOTION, &SeekBar::OnMotion, this);
        Bind(wxEVT_LEFT_UP, &SeekBar::OnLeftUp, this);
        Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
            is_dragging_ = false;
            Refresh(false);
        });
    }

    void SetOnChange(std::function<void(double)> cb) { on_change_ = std::move(cb); }

    void SetInteractive(bool enabled) {
        if (interactive_ == enabled) return;
        interactive_ = enabled;
        if (!interactive_) {
            if (is_dragging_ && HasCapture()) ReleaseMouse();
            is_dragging_ = false;
            value_ = 0.0;
        }
        SetCursor(wxCursor(interactive_ ? wxCURSOR_HAND : wxCURSOR_ARROW));
        Refresh(false);
    }

    void SetValue(double ratio) {
        if (is_dragging_) return;
        ratio = std::max(0.0, std::min(1.0, ratio));
        if (std::abs(ratio - value_) > 0.0005) {
            value_ = ratio;
            Refresh(false);
        }
    }

    double GetValue() const { return value_; }
    bool IsDragging() const { return is_dragging_; }

private:
    static const int kPad = 8;

    void UpdateFromX(int x, bool notify) {
        int w = GetClientSize().x - kPad * 2;
        if (w <= 1) return;
        double r = static_cast<double>(x - kPad) / static_cast<double>(w);
        value_ = std::max(0.0, std::min(1.0, r));
        Refresh(false);
        if (notify && on_change_) on_change_(value_);
    }

    void OnLeftDown(wxMouseEvent& e) {
        if (!interactive_) return;
        is_dragging_ = true;
        if (!HasCapture()) CaptureMouse();
        UpdateFromX(e.GetX(), true);
    }

    void OnMotion(wxMouseEvent& e) {
        if (!interactive_ || !is_dragging_) return;
        UpdateFromX(e.GetX(), live_drag_);
    }

    void OnLeftUp(wxMouseEvent& e) {
        if (!interactive_ || !is_dragging_) return;
        is_dragging_ = false;
        if (HasCapture()) ReleaseMouse();
        UpdateFromX(e.GetX(), true);
    }

    void OnPaint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        wxSize sz = GetClientSize();
        dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
        dc.Clear();

        int track_x = kPad;
        int track_w = std::max(1, sz.x - kPad * 2);
        int track_h = 6;
        int track_y = (sz.y - track_h) / 2;

        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(wxColour(185, 190, 200)));
        dc.DrawRoundedRectangle(track_x, track_y, track_w, track_h, 3);

        if (!interactive_) return;

        int fill_w = static_cast<int>(track_w * value_ + 0.5);
        if (fill_w > 0) {
            dc.SetBrush(wxBrush(wxColour(30, 120, 225)));
            dc.DrawRoundedRectangle(track_x, track_y, fill_w, track_h, 3);
        }

        int r = is_dragging_ ? 7 : 6;
        int knob_x = std::max(r + 1, std::min(sz.x - r - 1, track_x + fill_w));
        int knob_y = sz.y / 2;
        dc.SetPen(wxPen(wxColour(25, 95, 185), 1));
        dc.SetBrush(wxBrush(wxColour(248, 250, 255)));
        dc.DrawCircle(knob_x, knob_y, r);
    }

    double value_ = 0.0;
    bool is_dragging_ = false;
    bool live_drag_ = false;
    bool interactive_ = true;
    std::function<void(double)> on_change_;
};

static std::string current_os_name() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

static wxString format_ms(int64_t ms) {
    if (ms < 0) ms = 0;
    int64_t total_sec = ms / 1000;
    int64_t h = total_sec / 3600;
    int64_t m = (total_sec % 3600) / 60;
    int64_t s = total_sec % 60;
    char buf[32];
    if (h > 0) std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld", (long long)h, (long long)m, (long long)s);
    else       std::snprintf(buf, sizeof(buf), "%02lld:%02lld", (long long)m, (long long)s);
    return wxString::FromUTF8(buf);
}

static wxString format_minutes(double mins) {
    int total_sec = static_cast<int>(mins * 60.0 + 0.5);
    int h = total_sec / 3600;
    int m = (total_sec % 3600) / 60;
    int s = total_sec % 60;
    char buf[48];
    if (h > 0) std::snprintf(buf, sizeof(buf), "%d h %02d min", h, m);
    else if (m > 0) std::snprintf(buf, sizeof(buf), "%d min %02d s", m, s);
    else std::snprintf(buf, sizeof(buf), "%d s", s);
    return wxString::FromUTF8(buf);
}

static std::string to_lower_ext(const wxString& ext_in) {
    std::string ext = ext_in.ToStdString();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

static bool is_known_audio_ext(const wxString& ext_in) {
    std::string ext = to_lower_ext(ext_in);
    static const char* kAudioExts[] = {
        "mp3", "flac", "wav", "ogg", "opus", "m4a", "aac", "wma", "aiff", "aif", "ape", "mpc", "mid", "midi"
    };
    for (const char* e : kAudioExts) if (ext == e) return true;
    return false;
}

static bool is_known_media_ext(const wxString& ext_in) {
    if (is_known_audio_ext(ext_in)) return true;
    std::string ext = to_lower_ext(ext_in);
    static const char* kVideoExts[] = {
        "mp4", "mkv", "avi", "webm", "mov", "wmv", "flv", "ts", "m4v", "mpg", "mpeg", "3gp", "vob"
    };
    for (const char* e : kVideoExts) if (ext == e) return true;
    return false;
}

static std::string percent_decode(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '%' && i + 2 < input.size() &&
            std::isxdigit(static_cast<unsigned char>(input[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(input[i + 2]))) {
            char hex[3] = { input[i + 1], input[i + 2], '\0' };
            out.push_back(static_cast<char>(std::strtol(hex, nullptr, 16)));
            i += 2;
        } else {
            out.push_back(input[i]);
        }
    }
    return out;
}

static std::string file_uri_to_local_path(const std::string& uri) {
    if (uri.compare(0, 7, "file://") != 0) return "";
    std::string path = percent_decode(uri.substr(7));
    if (path.compare(0, 9, "localhost") == 0) path.erase(0, 9);
#ifdef _WIN32
    if (path.size() >= 3 && path[0] == '/' &&
        std::isalpha(static_cast<unsigned char>(path[1])) && path[2] == ':') {
        path.erase(0, 1);
    }
    for (char& c : path) if (c == '/') c = '\\';
#endif
    return path;
}

static wxString find_folder_artwork(const wxString& media_path) {
    wxFileName fn(media_path);
    wxString dir = fn.GetPath();
    if (dir.IsEmpty()) return "";
    static const char* kCandidates[] = {
        "cover.jpg", "cover.jpeg", "cover.png",
        "folder.jpg", "folder.png",
        "album.jpg", "front.jpg", "front.png"
    };
    for (const char* name : kCandidates) {
        wxFileName candidate(dir, wxString::FromUTF8(name));
        if (candidate.FileExists()) return candidate.GetFullPath();
    }
    return "";
}

class ArtworkPanel : public wxPanel {
public:
    explicit ArtworkPanel(wxWindow* parent) : wxPanel(parent) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        Bind(wxEVT_PAINT, &ArtworkPanel::OnPaint, this);
        Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {
            cached_w_ = -1;
            cached_h_ = -1;
            Refresh();
            e.Skip();
        });
    }

    void Clear() {
        has_image_ = false;
        image_ = wxImage();
        cached_bmp_ = wxBitmap();
        cached_w_ = -1;
        cached_h_ = -1;
        title_.Clear();
        artist_.Clear();
        album_.Clear();
        Refresh();
    }

    bool LoadArtworkFile(const wxString& path) {
        if (path.IsEmpty() || !wxFileExists(path)) return false;
        wxImage img;
        {
            wxLogNull suppress_errors;
            if (!img.LoadFile(path) || !img.IsOk()) return false;
        }
        image_ = img;
        has_image_ = true;
        cached_w_ = -1;
        cached_h_ = -1;
        Refresh();
        return true;
    }

    void SetTrackInfo(const wxString& title, const wxString& artist, const wxString& album) {
        if (title_ == title && artist_ == artist && album_ == album) return;
        title_ = title;
        artist_ = artist;
        album_ = album;
        Refresh();
    }

    bool HasArtwork() const { return has_image_; }

private:
    void OnPaint(wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(this);
        wxSize sz = GetClientSize();
        dc.SetBackground(wxBrush(wxColour(18, 20, 26)));
        dc.Clear();

        const int text_area_h = 92;
        const int pad = 28;
        int avail_w = std::max(60, sz.x - pad * 2);
        int avail_h = std::max(60, sz.y - text_area_h - pad * 2);
        int art_bottom = pad + avail_h;

        if (has_image_ && image_.IsOk()) {
            double img_w = static_cast<double>(image_.GetWidth());
            double img_h = static_cast<double>(image_.GetHeight());
            double scale = std::min(avail_w / img_w, avail_h / img_h);
            int dst_w = std::max(1, static_cast<int>(img_w * scale));
            int dst_h = std::max(1, static_cast<int>(img_h * scale));

            if (dst_w != cached_w_ || dst_h != cached_h_ || !cached_bmp_.IsOk()) {
                wxImage scaled = image_.Scale(dst_w, dst_h, wxIMAGE_QUALITY_HIGH);
                cached_bmp_ = wxBitmap(scaled);
                cached_w_ = dst_w;
                cached_h_ = dst_h;
            }

            int x = (sz.x - dst_w) / 2;
            int y = pad + (avail_h - dst_h) / 2;
            dc.SetPen(wxPen(wxColour(55, 60, 74), 1));
            dc.SetBrush(*wxTRANSPARENT_BRUSH);
            dc.DrawRectangle(x - 1, y - 1, dst_w + 2, dst_h + 2);
            dc.DrawBitmap(cached_bmp_, x, y, true);
            art_bottom = y + dst_h;
        } else {
            int radius = std::max(36, std::min(avail_w, avail_h) / 3);
            int cx = sz.x / 2;
            int cy = pad + avail_h / 2;
            dc.SetPen(wxPen(wxColour(70, 76, 94), 3));
            dc.SetBrush(wxBrush(wxColour(30, 34, 44)));
            dc.DrawCircle(cx, cy, radius);
            dc.SetPen(wxPen(wxColour(52, 57, 72), 1));
            dc.DrawCircle(cx, cy, static_cast<int>(radius * 0.68));
            dc.SetBrush(wxBrush(wxColour(82, 130, 220)));
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.DrawCircle(cx, cy, std::max(12, radius / 4));
            dc.SetBrush(wxBrush(wxColour(18, 20, 26)));
            dc.DrawCircle(cx, cy, std::max(4, radius / 12));
            art_bottom = cy + radius;
        }

        int text_y = std::min(sz.y - text_area_h + 10, art_bottom + 18);
        wxFont title_font = GetFont();
        title_font.SetPointSize(13);
        title_font.SetWeight(wxFONTWEIGHT_BOLD);
        dc.SetFont(title_font);
        dc.SetTextForeground(wxColour(240, 242, 248));
        wxString shown_title = title_.IsEmpty() ? wxString::FromUTF8("Piste audio") : title_;
        wxSize ts = dc.GetTextExtent(shown_title);
        dc.DrawText(shown_title, std::max(12, (sz.x - ts.x) / 2), text_y);

        wxFont sub_font = GetFont();
        sub_font.SetPointSize(10);
        dc.SetFont(sub_font);
        dc.SetTextForeground(wxColour(168, 174, 190));
        wxString sub = artist_;
        if (!album_.IsEmpty()) {
            sub = sub.IsEmpty() ? album_ : (sub + wxString::FromUTF8(u8" \u2014 ") + album_);
        }
        if (!sub.IsEmpty()) {
            wxSize ss = dc.GetTextExtent(sub);
            dc.DrawText(sub, std::max(12, (sz.x - ss.x) / 2), text_y + ts.y + 6);
        }
    }

    wxImage image_;
    wxBitmap cached_bmp_;
    int cached_w_ = -1;
    int cached_h_ = -1;
    bool has_image_ = false;
    wxString title_;
    wxString artist_;
    wxString album_;
};

class WrappedDialog : public wxDialog {
public:
    WrappedDialog(wxWindow* parent, WrappedDB& db, int default_days, bool auto_triggered)
        : wxDialog(parent, wxID_ANY,
                   wxString::FromUTF8(auto_triggered ? u8"VsLop Wrapped \u2014 Bilan de la p\u00E9riode" : "VsLop Wrapped"),
                   wxDefaultPosition, wxSize(640, 580),
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          db_(db) {
        auto* root = new wxBoxSizer(wxVERTICAL);

        auto* top = new wxBoxSizer(wxHORIZONTAL);
        top->Add(new wxStaticText(this, wxID_ANY, wxString::FromUTF8(u8"P\u00E9riode :")),
                 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);

        period_choice_ = new wxChoice(this, wxID_ANY);
        period_choice_->Append("7 derniers jours");
        period_choice_->Append("30 derniers jours");
        period_choice_->Append(wxString::FromUTF8(u8"1 an (365 jours)"));
        period_choice_->Append("Tout l'historique");
        period_choice_->SetSelection(days_to_period_index(default_days));
        top->Add(period_choice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 16);

        top->Add(new wxStaticText(this, wxID_ANY, wxString::FromUTF8(u8"Affichage auto :")),
                 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);

        freq_choice_ = new wxChoice(this, wxID_ANY);
        freq_choice_->Append("Manuel uniquement");
        freq_choice_->Append("Toutes les semaines");
        freq_choice_->Append("Tous les mois");
        freq_choice_->Append("Tous les ans");
        freq_choice_->SetSelection(days_to_freq_index(db_.get_wrapped_interval_days()));
        top->Add(freq_choice_, 0, wxALIGN_CENTER_VERTICAL);

        root->Add(top, 0, wxEXPAND | wxALL, 12);
        root->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

        scroll_ = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
        scroll_->SetScrollRate(0, 12);
        root->Add(scroll_, 1, wxEXPAND | wxALL, 8);

        auto* footer = new wxBoxSizer(wxHORIZONTAL);
        footer->AddStretchSpacer();
        footer->Add(new wxButton(this, wxID_OK, "Fermer"), 0, wxALL, 8);
        root->Add(footer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

        SetSizer(root);

        period_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { RebuildReport(); });
        freq_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            db_.set_wrapped_interval_days(freq_index_to_days(freq_choice_->GetSelection()));
        });

        RebuildReport();
        CentreOnParent();
    }

private:
    static int days_to_period_index(int days) {
        if (days > 0 && days <= 7) return 0;
        if (days > 7 && days <= 30) return 1;
        if (days > 30 && days <= 365) return 2;
        return 3;
    }
    static int period_index_to_days(int idx) {
        switch (idx) { case 0: return 7; case 1: return 30; case 2: return 365; default: return 0; }
    }
    static int days_to_freq_index(int days) {
        if (days <= 0) return 0;
        if (days <= 7) return 1;
        if (days <= 30) return 2;
        return 3;
    }
    static int freq_index_to_days(int idx) {
        switch (idx) { case 1: return 7; case 2: return 30; case 3: return 365; default: return 0; }
    }

    void AddSectionTitle(wxBoxSizer* sizer, const wxString& text) {
        auto* lbl = new wxStaticText(scroll_, wxID_ANY, text);
        wxFont f = lbl->GetFont();
        f.SetPointSize(11);
        f.SetWeight(wxFONTWEIGHT_BOLD);
        lbl->SetFont(f);
        sizer->Add(lbl, 0, wxLEFT | wxRIGHT | wxTOP, 10);
        sizer->AddSpacer(4);
    }

    void AddBarList(wxBoxSizer* sizer, const std::vector<WrappedEntry>& entries, bool rank_by_plays) {
        if (entries.empty()) {
            sizer->Add(new wxStaticText(scroll_, wxID_ANY, wxString::FromUTF8(u8"Aucune donn\u00E9e sur cette p\u00E9riode.")),
                       0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
            return;
        }
        double max_val = 0.0001;
        for (const auto& e : entries) {
            double v = rank_by_plays ? static_cast<double>(e.plays) : e.minutes;
            if (v > max_val) max_val = v;
        }

        for (size_t i = 0; i < entries.size(); ++i) {
            const auto& e = entries[i];
            auto* row = new wxBoxSizer(wxHORIZONTAL);

            wxString name = wxString::Format("%d. ", static_cast<int>(i + 1)) + wxString::FromUTF8(e.primary.c_str());
            if (!e.secondary.empty()) {
                name += wxString::FromUTF8(u8" \u2014 ") + wxString::FromUTF8(e.secondary.c_str());
            }
            auto* name_lbl = new wxStaticText(scroll_, wxID_ANY, name, wxDefaultPosition, wxSize(250, -1), wxST_ELLIPSIZE_END);
            row->Add(name_lbl, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

            double val = rank_by_plays ? static_cast<double>(e.plays) : e.minutes;
            int pct = static_cast<int>((val / max_val) * 100.0 + 0.5);
            if (pct < 2 && val > 0) pct = 2;
            if (pct > 100) pct = 100;
            auto* bar = new wxGauge(scroll_, wxID_ANY, 100, wxDefaultPosition, wxSize(140, 14), wxGA_HORIZONTAL | wxGA_SMOOTH);
            bar->SetValue(pct);
            row->Add(bar, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);

            wxString metric = format_minutes(e.minutes) + wxString::FromUTF8(u8" (")
                            + wxString::Format("%d", e.plays)
                            + wxString::FromUTF8(u8" \u00E9c.)");
            auto* val_lbl = new wxStaticText(scroll_, wxID_ANY, metric, wxDefaultPosition, wxSize(120, -1));
            row->Add(val_lbl, 0, wxALIGN_CENTER_VERTICAL);

            sizer->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
        }
    }

    void RebuildReport() {
        scroll_->DestroyChildren();
        auto* sizer = new wxBoxSizer(wxVERTICAL);

        int days = period_index_to_days(period_choice_->GetSelection());
        wxString label = period_choice_->GetStringSelection();
        WrappedReport r = db_.get_wrapped_report(days, std::string(label.ToUTF8().data()));

        auto* stats_box = new wxStaticBoxSizer(wxHORIZONTAL, scroll_, wxString::FromUTF8(u8"R\u00E9sum\u00E9"));
        auto* grid = new wxGridSizer(1, 4, 8, 8);
        auto add_stat = [&](const wxString& value, const wxString& caption) {
            auto* col = new wxBoxSizer(wxVERTICAL);
            auto* v = new wxStaticText(scroll_, wxID_ANY, value);
            wxFont vf = v->GetFont();
            vf.SetPointSize(12);
            vf.SetWeight(wxFONTWEIGHT_BOLD);
            v->SetFont(vf);
            col->Add(v, 0, wxALIGN_CENTER_HORIZONTAL);
            col->Add(new wxStaticText(scroll_, wxID_ANY, caption), 0, wxALIGN_CENTER_HORIZONTAL);
            grid->Add(col, 1, wxALIGN_CENTER);
        };
        add_stat(format_minutes(r.total_minutes), wxString::FromUTF8(u8"Temps d'\u00E9coute"));
        add_stat(wxString::Format("%d", r.total_plays), "Lectures");
        add_stat(wxString::Format("%d", r.unique_tracks), "Titres uniques");
        add_stat(wxString::Format("%d", r.unique_artists), "Artistes uniques");
        stats_box->Add(grid, 1, wxEXPAND | wxALL, 8);
        sizer->Add(stats_box, 0, wxEXPAND | wxALL, 8);

        AddSectionTitle(sizer, "Top Artistes");
        AddBarList(sizer, r.top_artists, false);
        AddSectionTitle(sizer, "Top Titres");
        AddBarList(sizer, r.top_tracks, true);
        AddSectionTitle(sizer, wxString::FromUTF8(u8"Par syst\u00E8me (OS)"));
        AddBarList(sizer, r.top_platforms, false);
        AddSectionTitle(sizer, "Par source (local, youtube, cd, dvd)");
        AddBarList(sizer, r.top_sources, false);

        scroll_->SetSizer(sizer);
        scroll_->FitInside();
        scroll_->Layout();
        Layout();
    }

    WrappedDB& db_;
    wxChoice* period_choice_ = nullptr;
    wxChoice* freq_choice_ = nullptr;
    wxScrolledWindow* scroll_ = nullptr;
};

class EqualizerDialog : public wxDialog {
public:
    EqualizerDialog(wxWindow* parent, IMediaBackend& backend)
        : wxDialog(parent, wxID_ANY, wxString::FromUTF8(u8"\u00C9galiseur audio"),
                   wxDefaultPosition, wxSize(660, 320)),
          backend_(backend) {
        auto* root = new wxBoxSizer(wxVERTICAL);

        auto* top = new wxBoxSizer(wxHORIZONTAL);
        enable_cb_ = new wxCheckBox(this, wxID_ANY, wxString::FromUTF8(u8"Activer l'\u00E9galiseur"));
        enable_cb_->SetValue(backend_.is_eq_enabled());
        top->Add(enable_cb_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 16);

        top->Add(new wxStaticText(this, wxID_ANY, wxString::FromUTF8(u8"Pr\u00E9r\u00E9glage :")),
                 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        preset_choice_ = new wxChoice(this, wxID_ANY);
        for (const auto& p : backend_.get_eq_presets()) {
            preset_choice_->Append(wxString::FromUTF8(p.c_str()));
        }
        top->Add(preset_choice_, 1, wxALIGN_CENTER_VERTICAL);
        root->Add(top, 0, wxEXPAND | wxALL, 10);

        auto* bands_row = new wxBoxSizer(wxHORIZONTAL);

        auto* pre_col = new wxBoxSizer(wxVERTICAL);
        pre_col->Add(new wxStaticText(this, wxID_ANY, wxString::FromUTF8(u8"Pr\u00E9amp")), 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 4);
        preamp_slider_ = new wxSlider(this, wxID_ANY, static_cast<int>(backend_.get_eq_preamp() * 10.0f),
                                      -200, 200, wxDefaultPosition, wxSize(36, 150), wxSL_VERTICAL | wxSL_INVERSE);
        pre_col->Add(preamp_slider_, 1, wxALIGN_CENTER_HORIZONTAL);
        preamp_val_ = new wxStaticText(this, wxID_ANY, wxString::Format("%.1f", backend_.get_eq_preamp()));
        pre_col->Add(preamp_val_, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 4);
        bands_row->Add(pre_col, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
        bands_row->Add(new wxStaticLine(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLI_VERTICAL), 0, wxEXPAND | wxRIGHT, 8);

        auto freqs = backend_.get_eq_band_frequencies();
        for (unsigned int i = 0; i < freqs.size(); ++i) {
            auto* col = new wxBoxSizer(wxVERTICAL);
            wxString flbl = (freqs[i] >= 1000.0f)
                ? wxString::Format("%.0fk", freqs[i] / 1000.0f)
                : wxString::Format("%.0f", freqs[i]);
            col->Add(new wxStaticText(this, wxID_ANY, flbl), 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 4);

            float cur_db = backend_.get_eq_band(i);
            auto* sl = new wxSlider(this, wxID_ANY, static_cast<int>(cur_db * 10.0f),
                                    -200, 200, wxDefaultPosition, wxSize(32, 150), wxSL_VERTICAL | wxSL_INVERSE);
            auto* vl = new wxStaticText(this, wxID_ANY, wxString::Format("%.1f", cur_db));
            col->Add(sl, 1, wxALIGN_CENTER_HORIZONTAL);
            col->Add(vl, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 4);
            bands_row->Add(col, 1, wxEXPAND | wxLEFT | wxRIGHT, 2);

            band_sliders_.push_back(sl);
            band_labels_.push_back(vl);
            sl->Bind(wxEVT_SLIDER, [this, i, sl, vl](wxCommandEvent&) {
                float db = sl->GetValue() / 10.0f;
                backend_.set_eq_band(i, db);
                vl->SetLabel(wxString::Format("%.1f", db));
            });
        }
        root->Add(bands_row, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);

        auto* footer = new wxBoxSizer(wxHORIZONTAL);
        auto* btn_reset = new wxButton(this, wxID_ANY, wxString::FromUTF8(u8"R\u00E9initialiser"));
        footer->Add(btn_reset, 0, wxALL, 8);
        footer->AddStretchSpacer();
        footer->Add(new wxButton(this, wxID_OK, "Fermer"), 0, wxALL, 8);
        root->Add(footer, 0, wxEXPAND);

        SetSizer(root);

        enable_cb_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            backend_.set_eq_enabled(enable_cb_->GetValue());
        });
        preamp_slider_->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) {
            float db = preamp_slider_->GetValue() / 10.0f;
            backend_.set_eq_preamp(db);
            preamp_val_->SetLabel(wxString::Format("%.1f", db));
        });
        preset_choice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            int sel = preset_choice_->GetSelection();
            if (sel != wxNOT_FOUND) {
                backend_.apply_eq_preset(static_cast<unsigned int>(sel));
                SyncSlidersFromBackend();
            }
        });
        btn_reset->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            backend_.set_eq_preamp(0.0f);
            for (unsigned int i = 0; i < band_sliders_.size(); ++i) backend_.set_eq_band(i, 0.0f);
            SyncSlidersFromBackend();
        });

        CentreOnParent();
    }

private:
    void SyncSlidersFromBackend() {
        float pre = backend_.get_eq_preamp();
        preamp_slider_->SetValue(static_cast<int>(pre * 10.0f));
        preamp_val_->SetLabel(wxString::Format("%.1f", pre));
        for (unsigned int i = 0; i < band_sliders_.size(); ++i) {
            float db = backend_.get_eq_band(i);
            band_sliders_[i]->SetValue(static_cast<int>(db * 10.0f));
            band_labels_[i]->SetLabel(wxString::Format("%.1f", db));
        }
    }

    IMediaBackend& backend_;
    wxCheckBox* enable_cb_ = nullptr;
    wxChoice* preset_choice_ = nullptr;
    wxSlider* preamp_slider_ = nullptr;
    wxStaticText* preamp_val_ = nullptr;
    std::vector<wxSlider*> band_sliders_;
    std::vector<wxStaticText*> band_labels_;
};

class UpdateDialog : public wxDialog {
public:
    UpdateDialog(wxWindow* parent, const UpdateCheckResult& info)
        : wxDialog(parent, wxID_ANY, wxString::FromUTF8(u8"Mise \u00E0 jour disponible"),
                   wxDefaultPosition, wxSize(520, 400),
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          info_(info) {
        auto* root = new wxBoxSizer(wxVERTICAL);

        auto* header = new wxStaticText(
            this, wxID_ANY,
            wxString::Format(wxString::FromUTF8(u8"Une nouvelle version de VsLop est disponible : %s"),
                             info_.latest_version.c_str()));
        wxFont hf = header->GetFont();
        hf.SetPointSize(11);
        hf.SetWeight(wxFONTWEIGHT_BOLD);
        header->SetFont(hf);
        root->Add(header, 0, wxALL, 12);

        auto* sub = new wxStaticText(
            this, wxID_ANY,
            wxString::Format(wxString::FromUTF8(u8"Version actuelle : %s   \u2192   Nouvelle version : %s"),
                             info_.current_version.c_str(), info_.latest_version.c_str()));
        root->Add(sub, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);

        wxString notes_txt = info_.release_notes.empty()
            ? wxString::FromUTF8(u8"(Aucune note de version fournie sur GitHub.)")
            : wxString::FromUTF8(info_.release_notes.c_str());
        auto* notes = new wxTextCtrl(this, wxID_ANY, notes_txt, wxDefaultPosition, wxDefaultSize,
                                     wxTE_MULTILINE | wxTE_READONLY | wxTE_WORDWRAP);
        root->Add(notes, 1, wxEXPAND | wxLEFT | wxRIGHT, 12);

        if (!info_.asset_name.empty()) {
            auto* asset_lbl = new wxStaticText(
                this, wxID_ANY,
                wxString::FromUTF8(u8"Fichier d\u00E9tect\u00E9 : ") + wxString::FromUTF8(info_.asset_name.c_str()));
            root->Add(asset_lbl, 0, wxLEFT | wxRIGHT | wxTOP, 12);
        }

        auto* footer = new wxBoxSizer(wxHORIZONTAL);
        auto* btn_gh = new wxButton(this, wxID_ANY, "Voir sur GitHub");
        footer->Add(btn_gh, 0, wxALL, 8);
        footer->AddStretchSpacer();

        if (!info_.download_url.empty()) {
            auto* btn_dl = new wxButton(this, wxID_ANY, wxString::FromUTF8(u8"T\u00E9l\u00E9charger"));
            btn_dl->SetDefault();
            footer->Add(btn_dl, 0, wxALL, 8);
            btn_dl->Bind(wxEVT_BUTTON, &UpdateDialog::OnDownload, this);
        }
        footer->Add(new wxButton(this, wxID_CANCEL, "Plus tard"), 0, wxALL, 8);
        root->Add(footer, 0, wxEXPAND | wxALL, 4);

        SetSizer(root);
        btn_gh->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            wxLaunchDefaultBrowser(info_.release_url.empty() ? wxString(VSLOP_REPO_URL "/releases")
                                                             : wxString::FromUTF8(info_.release_url.c_str()));
        });
        CentreOnParent();
    }

private:
    void OnDownload(wxCommandEvent&) {
        wxString default_dir = wxStandardPaths::Get().GetUserDir(wxStandardPaths::Dir_Downloads);
        if (default_dir.IsEmpty() || !wxDirExists(default_dir)) {
            default_dir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
        }
        wxFileDialog save_dlg(this, wxString::FromUTF8(u8"Enregistrer la mise \u00E0 jour"),
                              default_dir, wxString::FromUTF8(info_.asset_name.c_str()),
                              "Tous les fichiers (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (save_dlg.ShowModal() != wxID_OK) return;

        wxString dest_wx = save_dlg.GetPath();
        std::string dest_utf8(dest_wx.ToUTF8().data());

        wxProgressDialog prog(
            wxString::FromUTF8(u8"T\u00E9l\u00E9chargement de VsLop ") + wxString::FromUTF8(info_.latest_version.c_str()),
            wxString::FromUTF8(u8"Connexion \u00E0 GitHub..."),
            100, this,
            wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_AUTO_HIDE | wxPD_ELAPSED_TIME);

        std::string err;
        int last_pct = -1;
        bool ok = download_update_file(
            info_.download_url, dest_utf8,
            [&](int64_t dl, int64_t total) -> bool {
                wxString msg;
                if (total > 0) {
                    int pct = static_cast<int>((dl * 100) / total);
                    if (pct > 99) pct = 99;
                    if (pct == last_pct) return true;
                    last_pct = pct;
                    msg = wxString::Format("%.2f Mo / %.2f Mo (%d%%)",
                                           dl / 1048576.0, total / 1048576.0, pct);
                    return prog.Update(pct, msg);
                } else {
                    msg = wxString::Format("%.2f Mo...", dl / 1048576.0);
                    return prog.Pulse(msg);
                }
            },
            err);

        if (ok) {
            prog.Update(100, wxString::FromUTF8(u8"Termin\u00E9 !"));
            int ans = wxMessageBox(
                wxString::FromUTF8(u8"T\u00E9l\u00E9chargement termin\u00E9 :\n") + dest_wx +
                wxString::FromUTF8(u8"\n\nVoulez-vous ouvrir le fichier maintenant ?"),
                wxString::FromUTF8(u8"Mise \u00E0 jour t\u00E9l\u00E9charg\u00E9e"),
                wxYES_NO | wxICON_INFORMATION, this);
            if (ans == wxYES) wxLaunchDefaultApplication(dest_wx);
            EndModal(wxID_OK);
        } else {
            wxMessageBox(wxString::FromUTF8(err.c_str()),
                         wxString::FromUTF8(u8"Erreur de t\u00E9l\u00E9chargement"),
                         wxOK | wxICON_ERROR, this);
        }
    }

    UpdateCheckResult info_;
};

static void RunUpdateCheckUI(wxWindow* parent) {
    UpdateCheckResult res;
    {
        wxBusyCursor wait;
        res = check_github_updates(VSLOP_REPO_OWNER, VSLOP_REPO_NAME, VSLOP_VERSION_STRING);
    }

    if (!res.success) {
        int ans = wxMessageBox(
            wxString::FromUTF8(u8"Impossible de v\u00E9rifier les mises \u00E0 jour :\n") +
            wxString::FromUTF8(res.error_message.c_str()) +
            wxString::FromUTF8(u8"\n\nOuvrir la page GitHub Releases dans le navigateur ?"),
            wxString::FromUTF8(u8"V\u00E9rification des mises \u00E0 jour"),
            wxYES_NO | wxICON_WARNING, parent);
        if (ans == wxYES) wxLaunchDefaultBrowser(VSLOP_REPO_URL "/releases");
        return;
    }

    if (res.no_releases_yet) {
        wxMessageBox(
            wxString::FromUTF8(u8"Aucune Release GitHub n'est encore publi\u00E9e sur ") +
            VSLOP_REPO_OWNER "/" VSLOP_REPO_NAME +
            wxString::FromUTF8(u8".\nVersion locale actuelle : ") + VSLOP_VERSION_STRING,
            wxString::FromUTF8(u8"Mises \u00E0 jour"), wxOK | wxICON_INFORMATION, parent);
        return;
    }

    if (!res.update_available) {
        wxMessageBox(
            wxString::Format(wxString::FromUTF8(u8"VsLop est d\u00E9j\u00E0 \u00E0 jour !\nVersion install\u00E9e : %s\nDerni\u00E8re Release GitHub : %s"),
                             res.current_version.c_str(), res.latest_version.c_str()),
            wxString::FromUTF8(u8"VsLop est \u00E0 jour"), wxOK | wxICON_INFORMATION, parent);
        return;
    }

    UpdateDialog dlg(parent, res);
    dlg.ShowModal();
}

class AboutDialog : public wxDialog {
public:
    AboutDialog(wxWindow* parent, const std::string& engine_version)
        : wxDialog(parent, wxID_ANY, wxString::FromUTF8(u8"\u00C0 propos de VsLop"),
                   wxDefaultPosition, wxSize(470, 350)) {
        auto* root = new wxBoxSizer(wxVERTICAL);

        auto* title = new wxStaticText(this, wxID_ANY, "VsLop");
        wxFont tf = title->GetFont();
        tf.SetPointSize(18);
        tf.SetWeight(wxFONTWEIGHT_BOLD);
        title->SetFont(tf);
        root->Add(title, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 16);

        wxString ver_line = wxString::Format("Build %s (%s)", VSLOP_VERSION_STRING, VSLOP_STAGE_NAME);
        auto* ver_lbl = new wxStaticText(this, wxID_ANY, ver_line);
        wxFont vf = ver_lbl->GetFont();
        vf.SetPointSize(11);
        vf.SetWeight(wxFONTWEIGHT_BOLD);
        ver_lbl->SetFont(vf);
        root->Add(ver_lbl, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 4);

        auto* desc = new wxStaticText(
            this, wxID_ANY,
            wxString::FromUTF8(u8"Lecteur multim\u00E9dia multi-OS & r\u00E9tro avec Wrapped local"),
            wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL);
        root->Add(desc, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxBOTTOM, 8);
        root->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 16);

        const char* arch = (sizeof(void*) == 8) ? "64-bit" : "32-bit";
        wxString details = wxString::Format(
            wxString::FromUTF8(
                u8"Version : %s  (Majeure %d \u2022 Phase %d \u2022 R\u00E9vision %d)\n"
                u8"Compatibilit\u00E9 : Tier %d (%s %s)\n"
                u8"Compil\u00E9 le : %s \u00E0 %s\n"
                u8"Moteur : %s\n"
                u8"Interface : wxWidgets %d.%d.%d\n"
                u8"Base Wrapped : SQLite %s"),
            VSLOP_VERSION_STRING, VSLOP_MAJOR, VSLOP_PHASE, VSLOP_REVISION,
            VSLOP_TIER, current_os_name().c_str(), arch,
            __DATE__, __TIME__,
            engine_version.c_str(),
            wxMAJOR_VERSION, wxMINOR_VERSION, wxRELEASE_NUMBER,
            SQLITE_VERSION);

        root->Add(new wxStaticText(this, wxID_ANY, details), 1, wxEXPAND | wxALL, 16);

        auto* footer = new wxBoxSizer(wxHORIZONTAL);
        auto* btn_gh = new wxButton(this, wxID_ANY, wxString::FromUTF8(u8"D\u00E9p\u00F4t GitHub"));
        auto* btn_upd = new wxButton(this, wxID_ANY, wxString::FromUTF8(u8"Mises \u00E0 jour..."));
        footer->Add(btn_gh, 0, wxALL, 8);
        footer->Add(btn_upd, 0, wxALL, 8);
        footer->AddStretchSpacer();
        footer->Add(new wxButton(this, wxID_OK, "Fermer"), 0, wxALL, 8);
        root->Add(footer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

        SetSizer(root);
        btn_gh->Bind(wxEVT_BUTTON, [](wxCommandEvent&) { wxLaunchDefaultBrowser(VSLOP_REPO_URL); });
        btn_upd->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { RunUpdateCheckUI(this); });
        CentreOnParent();
    }
};

class YouTubeDialog : public wxDialog {
public:
    explicit YouTubeDialog(wxWindow* parent)
        : wxDialog(parent, wxID_ANY, wxString::FromUTF8(u8"Ouvrir YouTube / Flux web (yt-dlp)"),
                   wxDefaultPosition, wxSize(500, 175)) {
        auto* root = new wxBoxSizer(wxVERTICAL);
        root->Add(new wxStaticText(this, wxID_ANY,
                  wxString::FromUTF8(u8"Collez une URL YouTube (ou tout site support\u00E9 par yt-dlp) :")),
                  0, wxLEFT | wxRIGHT | wxTOP, 12);

        url_ctrl_ = new wxTextCtrl(this, wxID_ANY, "");
        root->Add(url_ctrl_, 0, wxEXPAND | wxALL, 12);

        audio_only_cb_ = new wxCheckBox(this, wxID_ANY,
            wxString::FromUTF8(u8"Audio uniquement (mode musique + comptabilisation Wrapped)"));
        root->Add(audio_only_cb_, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);

        auto* btns = CreateButtonSizer(wxOK | wxCANCEL);
        root->Add(btns, 0, wxEXPAND | wxALL, 8);
        SetSizer(root);
        url_ctrl_->SetFocus();
        CentreOnParent();
    }

    wxString GetUrl() const { return url_ctrl_->GetValue().Trim(true).Trim(false); }
    bool IsAudioOnly() const { return audio_only_cb_->GetValue(); }

private:
    wxTextCtrl* url_ctrl_ = nullptr;
    wxCheckBox* audio_only_cb_ = nullptr;
};

class VsLopFrame;

class MediaDropTarget : public wxFileDropTarget {
public:
    explicit MediaDropTarget(VsLopFrame* owner) : owner_(owner) {}
    bool OnDropFiles(wxCoord, wxCoord, const wxArrayString& filenames) override;
private:
    VsLopFrame* owner_;
};

class VsLopFrame : public wxFrame {
public:
    VsLopFrame()
        : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(u8"VsLop " VSLOP_VERSION_STRING u8" \u2014 Tier 1"),
                  wxDefaultPosition, wxSize(1060, 660)),
          timer_(this, ID_TIMER),
          hud_timer_(this, ID_HUD_TIMER) {
        db_.open("vslop_wrapped.db");
        BuildMenus();
        BuildUI();
        SetDropTarget(new MediaDropTarget(this));

        Bind(wxEVT_TIMER, &VsLopFrame::OnTimer, this, ID_TIMER);
        Bind(wxEVT_TIMER, &VsLopFrame::OnHudTimer, this, ID_HUD_TIMER);
        Bind(wxEVT_CHAR_HOOK, &VsLopFrame::OnCharHook, this);
        Bind(wxEVT_MENU_OPEN, &VsLopFrame::OnMenuOpen, this);
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            timer_.Stop();
            hud_timer_.Stop();
            if (fs_hud_frame_) fs_hud_frame_->Hide();
            FlushCurrentPlay(false);
            e.Skip();
        });

        ReloadLibrary();
        Show();
        InitBackend();
        timer_.Start(250);
    }

    void OpenDroppedPaths(const wxArrayString& paths) {
        if (paths.IsEmpty()) return;
        if (paths.GetCount() == 1 && wxDirExists(paths[0])) {
            OpenFolder(paths[0]);
            return;
        }
        playlist_.clear();
        for (size_t i = 0; i < paths.GetCount(); ++i) {
            if (wxDirExists(paths[i])) {
                AddFolderToPlaylist(paths[i]);
            } else {
                wxFileName fn(paths[i]);
                playlist_.add_item(std::string(paths[i].ToUTF8().data()),
                                   std::string(fn.GetFullName().ToUTF8().data()));
            }
        }
        RefreshPlaylistUI();
        if (playlist_.size() > 1) ShowSidebar(true, 0);
        if (playlist_.select(0)) PlayCurrentPlaylistItem();
    }

    void OpenFolder(const wxString& dir_path) {
        playlist_.clear();
        AddFolderToPlaylist(dir_path);
        RefreshPlaylistUI();
        if (playlist_.empty()) {
            wxMessageBox(wxString::FromUTF8(u8"Aucun fichier multim\u00E9dia trouv\u00E9 dans ce dossier."),
                         "Dossier vide", wxOK | wxICON_INFORMATION, this);
            return;
        }
        ShowSidebar(true, 0);
        if (playlist_.select(0)) PlayCurrentPlaylistItem();
    }

private:
    void AddFolderToPlaylist(const wxString& dir_path) {
        wxArrayString files;
        wxDir::GetAllFiles(dir_path, &files);
        files.Sort();
        for (size_t i = 0; i < files.GetCount(); ++i) {
            wxFileName fn(files[i]);
            if (is_known_media_ext(fn.GetExt())) {
                playlist_.add_item(std::string(files[i].ToUTF8().data()),
                                   std::string(fn.GetFullName().ToUTF8().data()));
            }
        }
    }

    void ReloadLibrary() {
        library_items_.clear();
        auto folders = db_.get_library_folders();
        for (const auto& folder : folders) {
            wxString wx_dir = wxString::FromUTF8(folder.c_str());
            if (!wxDirExists(wx_dir)) continue;
            wxArrayString files;
            wxDir::GetAllFiles(wx_dir, &files);
            files.Sort();
            for (size_t i = 0; i < files.GetCount(); ++i) {
                wxFileName fn(files[i]);
                if (is_known_media_ext(fn.GetExt())) {
                    library_items_.push_back({
                        std::string(files[i].ToUTF8().data()),
                        std::string(fn.GetFullName().ToUTF8().data())
                    });
                }
            }
        }
        FilterLibraryList();
    }

    void FilterLibraryList() {
        if (!library_box_) return;
        wxString q = library_search_ ? library_search_->GetValue().Lower() : wxString("");
        library_box_->Clear();
        library_filtered_.clear();

        for (const auto& item : library_items_) {
            wxString name = wxString::FromUTF8(item.display_name.c_str());
            if (q.IsEmpty() || name.Lower().Find(q) != wxNOT_FOUND) {
                library_filtered_.push_back(item);
                library_box_->Append(name);
            }
        }
        if (library_count_lbl_) {
            library_count_lbl_->SetLabel(wxString::Format(
                wxString::FromUTF8(u8"Biblioth\u00E8que (%zu / %zu)"),
                library_filtered_.size(), library_items_.size()));
        }
    }

    wxButton* MakeIconButton(wxWindow* parent, MediaIcon icon, const wxString& tooltip, const wxColour& fg = wxColour(38, 42, 50)) {
        auto* btn = new wxButton(parent, wxID_ANY, "", wxDefaultPosition, wxSize(36, 28), wxBU_EXACTFIT);
        btn->SetBitmap(MakeMediaIcon(icon, fg));
        btn->SetToolTip(tooltip);
        return btn;
    }

    void BuildMenus() {
        auto* mbar = new wxMenuBar();

        auto* m_media = new wxMenu();
        m_media->Append(wxID_OPEN, wxString::FromUTF8(u8"Ouvrir un ou plusieurs fichiers...\tCtrl+O"));
        m_media->Append(ID_OPEN_FOLDER, wxString::FromUTF8(u8"Ouvrir un dossier...\tCtrl+Shift+O"));
        m_media->Append(ID_OPEN_YOUTUBE, wxString::FromUTF8(u8"Ouvrir YouTube / Web (yt-dlp)...\tCtrl+Y"));
        m_media->Append(ID_OPEN_DISC, wxString::FromUTF8(u8"Ouvrir un disque (CD / DVD)...\tCtrl+D"));
        m_media->Append(ID_OPEN_URL, wxString::FromUTF8(u8"Ouvrir un flux r\u00E9seau direct...\tCtrl+N"));
        m_media->AppendSeparator();
        m_media->Append(wxID_EXIT, wxString::FromUTF8(u8"Quitter\tCtrl+Q"));
        mbar->Append(m_media, wxString::FromUTF8(u8"M\u00E9dia"));

        auto* m_play = new wxMenu();
        m_play->Append(ID_PLAY_PAUSE, wxString::FromUTF8(u8"Lecture / Pause\tSpace"));
        m_play->Append(ID_STOP, wxString::FromUTF8(u8"Stop\tS"));
        m_play->Append(ID_PREV, wxString::FromUTF8(u8"Piste pr\u00E9c\u00E9dente\tP"));
        m_play->Append(ID_NEXT, wxString::FromUTF8(u8"Piste suivante\tN"));
        m_play->AppendSeparator();
        m_play->Append(ID_SHUFFLE, wxString::FromUTF8(u8"Lecture al\u00E9atoire\tR"));
        m_play->Append(ID_REPEAT, wxString::FromUTF8(u8"Changer le mode boucle\tL"));
        m_play->Append(ID_TOGGLE_SIDEBAR, wxString::FromUTF8(u8"Afficher / masquer Playlist & Biblioth\u00E8que\tCtrl+L"));
        auto* m_rate = new wxMenu();
        m_rate->Append(ID_RATE_05, "0.5x");
        m_rate->Append(ID_RATE_10, "1.0x (Normal)");
        m_rate->Append(ID_RATE_125, "1.25x");
        m_rate->Append(ID_RATE_15, "1.5x");
        m_rate->Append(ID_RATE_20, "2.0x");
        m_play->AppendSubMenu(m_rate, "Vitesse");
        mbar->Append(m_play, "Lecture");

        auto* m_audio = new wxMenu();
        audio_tracks_menu_ = new wxMenu();
        m_audio->AppendSubMenu(audio_tracks_menu_, "Piste audio");
        m_audio->Append(ID_MUTE, "Muet\tM");
        mbar->Append(m_audio, "Audio");

        auto* m_sub = new wxMenu();
        sub_tracks_menu_ = new wxMenu();
        m_sub->AppendSubMenu(sub_tracks_menu_, "Piste de sous-titres");
        m_sub->Append(ID_LOAD_SUB, wxString::FromUTF8(u8"Ajouter un fichier de sous-titres..."));
        mbar->Append(m_sub, "Sous-titres");

        auto* m_video = new wxMenu();
        m_video->Append(ID_FULLSCREEN, wxString::FromUTF8(u8"Plein \u00E9cran\tF11"));
        m_video->Append(ID_SNAPSHOT, wxString::FromUTF8(u8"Prendre une capture d'\u00E9cran\tShift+S"));
        mbar->Append(m_video, wxString::FromUTF8(u8"Vid\u00E9o"));

        auto* m_wrapped = new wxMenu();
        m_wrapped->Append(ID_WRAPPED, wxString::FromUTF8(u8"Ouvrir VsLop Wrapped (et r\u00E9glages)..."));
        mbar->Append(m_wrapped, "Wrapped");

        auto* m_tools = new wxMenu();
        m_tools->Append(ID_EQUALIZER, wxString::FromUTF8(u8"\u00C9galiseur audio...\tCtrl+E"));
        mbar->Append(m_tools, "Outils");

        auto* m_help = new wxMenu();
        m_help->Append(ID_CHECK_UPDATES, wxString::FromUTF8(u8"V\u00E9rifier les mises \u00E0 jour..."));
        m_help->AppendSeparator();
        m_help->Append(ID_ABOUT, wxString::FromUTF8(u8"\u00C0 propos de VsLop..."));
        mbar->Append(m_help, "Aide");

        SetMenuBar(mbar);

        Bind(wxEVT_MENU, &VsLopFrame::OnOpenFile, this, wxID_OPEN);
        Bind(wxEVT_MENU, &VsLopFrame::OnOpenFolder, this, ID_OPEN_FOLDER);
        Bind(wxEVT_MENU, &VsLopFrame::OnOpenYouTube, this, ID_OPEN_YOUTUBE);
        Bind(wxEVT_MENU, &VsLopFrame::OnOpenDisc, this, ID_OPEN_DISC);
        Bind(wxEVT_MENU, &VsLopFrame::OnOpenUrl, this, ID_OPEN_URL);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { TogglePlayPause(); }, ID_PLAY_PAUSE);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { StopPlayback(); }, ID_STOP);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { PlayPrevious(); }, ID_PREV);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { PlayNext(false); }, ID_NEXT);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { ToggleShuffle(); }, ID_SHUFFLE);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { CycleRepeat(); }, ID_REPEAT);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { ShowSidebar(!sidebar_panel_->IsShown(), -1); }, ID_TOGGLE_SIDEBAR);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { ToggleFullscreen(); }, ID_FULLSCREEN);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { ToggleMute(); }, ID_MUTE);
        Bind(wxEVT_MENU, &VsLopFrame::OnLoadSub, this, ID_LOAD_SUB);
        Bind(wxEVT_MENU, &VsLopFrame::OnShowWrapped, this, ID_WRAPPED);
        Bind(wxEVT_MENU, &VsLopFrame::OnSnapshot, this, ID_SNAPSHOT);
        Bind(wxEVT_MENU, &VsLopFrame::OnShowEqualizer, this, ID_EQUALIZER);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { RunUpdateCheckUI(this); }, ID_CHECK_UPDATES);
        Bind(wxEVT_MENU, &VsLopFrame::OnShowAbout, this, ID_ABOUT);

        Bind(wxEVT_MENU, [this](wxCommandEvent&) { backend_.set_rate(0.5f); }, ID_RATE_05);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { backend_.set_rate(1.0f); }, ID_RATE_10);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { backend_.set_rate(1.25f); }, ID_RATE_125);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { backend_.set_rate(1.5f); }, ID_RATE_15);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { backend_.set_rate(2.0f); }, ID_RATE_20);

        Bind(wxEVT_MENU, [this](wxCommandEvent& e) {
            auto it = audio_map_.find(e.GetId());
            if (it != audio_map_.end()) backend_.set_audio_track(it->second);
        }, ID_AUDIO_TRACK_BASE, ID_AUDIO_TRACK_BASE + 99);

        Bind(wxEVT_MENU, [this](wxCommandEvent& e) {
            auto it = sub_map_.find(e.GetId());
            if (it != sub_map_.end()) backend_.set_subtitle_track(it->second);
        }, ID_SUB_TRACK_BASE, ID_SUB_TRACK_BASE + 99);
    }

    void BuildUI() {
        root_sizer_ = new wxBoxSizer(wxVERTICAL);
        auto* root = root_sizer_;

        auto* center_row = new wxBoxSizer(wxHORIZONTAL);

        stage_sizer_ = new wxBoxSizer(wxVERTICAL);
        video_panel_ = new wxPanel(this);
        video_panel_->SetBackgroundColour(*wxBLACK);
        video_panel_->SetMinSize(wxSize(0, 0));
        video_panel_->Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { ToggleFullscreen(); });

        artwork_panel_ = new ArtworkPanel(this);
        artwork_panel_->SetMinSize(wxSize(0, 0));
        artwork_panel_->Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { ToggleFullscreen(); });
        artwork_panel_->Hide();

        stage_sizer_->Add(video_panel_, 1, wxEXPAND);
        stage_sizer_->Add(artwork_panel_, 1, wxEXPAND);
        center_row->Add(stage_sizer_, 1, wxEXPAND);

        // Panneau lateral a onglets : Playlist + Bibliotheque persistante
        sidebar_panel_ = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(300, -1));
        sidebar_panel_->SetMinSize(wxSize(260, 0));
        auto* sb_sizer = new wxBoxSizer(wxVERTICAL);

        sidebar_tabs_ = new wxNotebook(sidebar_panel_, wxID_ANY);

        // Onglet 1 : Playlist
        auto* pl_page = new wxPanel(sidebar_tabs_);
        auto* pl_sizer = new wxBoxSizer(wxVERTICAL);
        auto* pl_head = new wxBoxSizer(wxHORIZONTAL);
        playlist_title_ = new wxStaticText(pl_page, wxID_ANY, "Playlist (0)");
        wxFont pf = playlist_title_->GetFont();
        pf.SetWeight(wxFONTWEIGHT_BOLD);
        playlist_title_->SetFont(pf);
        auto* btn_pl_folder = new wxButton(pl_page, wxID_ANY, "+ Dossier", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
        pl_head->Add(playlist_title_, 1, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        pl_head->Add(btn_pl_folder, 0, wxALL, 4);
        pl_sizer->Add(pl_head, 0, wxEXPAND);

        playlist_box_ = new wxListBox(pl_page, wxID_ANY);
        pl_sizer->Add(playlist_box_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
        pl_page->SetSizer(pl_sizer);

        // Onglet 2 : Bibliotheque locale persistante
        auto* lib_page = new wxPanel(sidebar_tabs_);
        auto* lib_sizer = new wxBoxSizer(wxVERTICAL);
        auto* lib_head = new wxBoxSizer(wxHORIZONTAL);
        library_count_lbl_ = new wxStaticText(lib_page, wxID_ANY, wxString::FromUTF8(u8"Biblioth\u00E8que (0)"));
        library_count_lbl_->SetFont(pf);
        auto* btn_lib_add = new wxButton(lib_page, wxID_ANY, "+ Dossier", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
        auto* btn_lib_rem = new wxButton(lib_page, wxID_ANY, "G\u00E9rer", wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
        btn_lib_rem->SetLabel(wxString::FromUTF8(u8"G\u00E9rer"));
        lib_head->Add(library_count_lbl_, 1, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        lib_head->Add(btn_lib_add, 0, wxALL, 3);
        lib_head->Add(btn_lib_rem, 0, wxALL, 3);
        lib_sizer->Add(lib_head, 0, wxEXPAND);

        library_search_ = new wxTextCtrl(lib_page, wxID_ANY, "");
        library_search_->SetHint("Rechercher un titre ou fichier...");
        lib_sizer->Add(library_search_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);

        library_box_ = new wxListBox(lib_page, wxID_ANY);
        lib_sizer->Add(library_box_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
        lib_page->SetSizer(lib_sizer);

        sidebar_tabs_->AddPage(pl_page, "Playlist");
        sidebar_tabs_->AddPage(lib_page, wxString::FromUTF8(u8"Biblioth\u00E8que"));
        sb_sizer->Add(sidebar_tabs_, 1, wxEXPAND);
        sidebar_panel_->SetSizer(sb_sizer);
        sidebar_panel_->Hide();
        center_row->Add(sidebar_panel_, 0, wxEXPAND);

        btn_pl_folder->Bind(wxEVT_BUTTON, &VsLopFrame::OnOpenFolder, this);
        playlist_box_->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent&) {
            int sel = playlist_box_->GetSelection();
            if (sel != wxNOT_FOUND && playlist_.select(static_cast<size_t>(sel))) {
                PlayCurrentPlaylistItem();
            }
        });

        btn_lib_add->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            wxDirDialog dlg(this, wxString::FromUTF8(u8"Ajouter un dossier \u00E0 la biblioth\u00E8que"),
                            "", wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
            if (dlg.ShowModal() == wxID_OK) {
                db_.add_library_folder(std::string(dlg.GetPath().ToUTF8().data()));
                ReloadLibrary();
            }
        });
        btn_lib_rem->Bind(wxEVT_BUTTON, &VsLopFrame::OnManageLibraryFolders, this);
        library_search_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { FilterLibraryList(); });
        library_box_->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent&) {
            int sel = library_box_->GetSelection();
            if (sel == wxNOT_FOUND || static_cast<size_t>(sel) >= library_filtered_.size()) return;
            playlist_.clear();
            for (const auto& it : library_filtered_) playlist_.add_item(it.path, it.display_name);
            RefreshPlaylistUI();
            if (playlist_.select(static_cast<size_t>(sel))) PlayCurrentPlaylistItem();
        });

        root->Add(center_row, 1, wxEXPAND);

        // Barre de controles en bas
        controls_panel_ = new wxPanel(this);
        auto* ctrl_root = new wxBoxSizer(wxVERTICAL);

        auto* seek_row = new wxBoxSizer(wxHORIZONTAL);
        pos_label_ = new wxStaticText(controls_panel_, wxID_ANY, "00:00");
        seek_bar_  = new SeekBar(controls_panel_, false, wxSize(-1, 22));
        seek_bar_->SetInteractive(false);
        dur_label_ = new wxStaticText(controls_panel_, wxID_ANY, "00:00");
        seek_row->Add(pos_label_, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 10);
        seek_row->Add(seek_bar_, 1, wxEXPAND | wxLEFT | wxRIGHT, 6);
        seek_row->Add(dur_label_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
        ctrl_root->Add(seek_row, 0, wxEXPAND | wxTOP, 4);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        btn_play_     = MakeIconButton(controls_panel_, MediaIcon::Play, "Lecture / Pause (Espace)");
        auto* btn_prv = MakeIconButton(controls_panel_, MediaIcon::Prev, wxString::FromUTF8(u8"Piste pr\u00E9c\u00E9dente (P)"));
        auto* btn_stp = MakeIconButton(controls_panel_, MediaIcon::Stop, "Stop (S)");
        auto* btn_nxt = MakeIconButton(controls_panel_, MediaIcon::Next, "Piste suivante (N)");
        auto* btn_fs  = MakeIconButton(controls_panel_, MediaIcon::Fullscreen, wxString::FromUTF8(u8"Plein \u00E9cran (F11)"));
        btn_playlist_ = MakeIconButton(controls_panel_, MediaIcon::Playlist, wxString::FromUTF8(u8"Playlist & Biblioth\u00E8que (Ctrl+L)"));
        btn_shuffle_  = MakeIconButton(controls_panel_, MediaIcon::Shuffle, wxString::FromUTF8(u8"Al\u00E9atoire : D\u00E9sactiv\u00E9 (R)"));
        btn_repeat_   = MakeIconButton(controls_panel_, MediaIcon::Repeat, wxString::FromUTF8(u8"Boucle : D\u00E9sactiv\u00E9e (L)"));

        btn_mute_     = MakeIconButton(controls_panel_, MediaIcon::Volume, "Muet (M)");
        vol_bar_      = new SeekBar(controls_panel_, true, wxSize(110, 22));
        vol_bar_->SetValue(0.8);
        vol_label_    = new wxStaticText(controls_panel_, wxID_ANY, "80%", wxDefaultPosition, wxSize(34, -1));
        auto* btn_wrp = new wxButton(controls_panel_, wxID_ANY, "Wrapped");

        btn_row->Add(btn_play_, 0, wxALL, 3);
        btn_row->AddSpacer(4);
        btn_row->Add(btn_prv, 0, wxALL, 3);
        btn_row->Add(btn_stp, 0, wxALL, 3);
        btn_row->Add(btn_nxt, 0, wxALL, 3);
        btn_row->AddSpacer(8);
        btn_row->Add(btn_fs, 0, wxALL, 3);
        btn_row->Add(btn_playlist_, 0, wxALL, 3);
        btn_row->Add(btn_shuffle_, 0, wxALL, 3);
        btn_row->Add(btn_repeat_, 0, wxALL, 3);

        btn_row->AddStretchSpacer();
        btn_row->Add(btn_mute_, 0, wxALL, 3);
        btn_row->Add(vol_bar_, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 2);
        btn_row->Add(vol_label_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        btn_row->Add(btn_wrp, 0, wxALL, 3);

        ctrl_root->Add(btn_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
        controls_panel_->SetSizer(ctrl_root);
        root->Add(controls_panel_, 0, wxEXPAND);
        SetSizer(root);
        Layout();
        wxSize ctrl_min = controls_panel_->GetBestSize();
        SetMinClientSize(wxSize(ctrl_min.x, ctrl_min.y));

        btn_play_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { TogglePlayPause(); });
        btn_prv->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { PlayPrevious(); });
        btn_stp->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { StopPlayback(); });
        btn_nxt->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { PlayNext(false); });
        btn_fs->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ToggleFullscreen(); });
        btn_playlist_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ShowSidebar(!sidebar_panel_->IsShown(), -1); });
        btn_shuffle_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ToggleShuffle(); });
        btn_repeat_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { CycleRepeat(); });
        btn_mute_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ToggleMute(); });
        btn_wrp->Bind(wxEVT_BUTTON, &VsLopFrame::OnShowWrapped, this);

        seek_bar_->SetOnChange([this](double ratio) {
            int64_t dur = backend_.get_duration_ms();
            if (dur > 0) {
                int64_t target = static_cast<int64_t>(dur * ratio);
                backend_.seek_ms(target);
                pos_label_->SetLabel(format_ms(target));
            }
        });

        vol_bar_->SetOnChange([this](double ratio) {
            int pct = static_cast<int>(ratio * 100.0 + 0.5);
            backend_.set_volume(pct);
            vol_label_->SetLabel(wxString::Format("%d%%", pct));
        });
    }

    void InitBackend() {
        void* handle = nullptr;
#ifdef __WXGTK__
        GtkWidget* widget = video_panel_->GetHandle();
        gtk_widget_realize(widget);
        GdkWindow* gdk_win = gtk_widget_get_window(widget);
        if (GDK_IS_X11_WINDOW(gdk_win)) {
            handle = reinterpret_cast<void*>(static_cast<uintptr_t>(GDK_WINDOW_XID(gdk_win)));
        }
#else
        handle = video_panel_->GetHandle();
#endif
        backend_.init(handle);
        backend_.set_volume(80);
    }

    void ShowSidebar(bool show, int tab_index) {
        sidebar_panel_->Show(show);
        if (show && tab_index >= 0 && sidebar_tabs_) {
            sidebar_tabs_->SetSelection(static_cast<size_t>(tab_index));
        }
        btn_playlist_->SetBitmap(MakeMediaIcon(MediaIcon::Playlist,
            show ? wxColour(30, 120, 225) : wxColour(38, 42, 50)));
        Layout();
    }

    void RefreshPlaylistUI() {
        playlist_box_->Clear();
        for (const auto& item : playlist_.items()) {
            playlist_box_->Append(wxString::FromUTF8(item.display_name.c_str()));
        }
        playlist_title_->SetLabel(wxString::Format("Playlist (%zu)", playlist_.size()));
        if (playlist_.current_index() >= 0 &&
            static_cast<unsigned int>(playlist_.current_index()) < playlist_box_->GetCount()) {
            playlist_box_->SetSelection(playlist_.current_index());
        }
    }

    void PlayCurrentPlaylistItem() {
        const PlaylistItem* item = playlist_.current_item();
        if (!item) return;

        wxString wx_path = wxString::FromUTF8(item->path.c_str());
        wxFileName fn(wx_path);
        auto check = check_format_support(fn.GetExt().ToStdString(), VSLOP_TIER);
        if (!check.supported) {
            wxMessageBox(wxString::FromUTF8(check.message.c_str()), "Format incompatible", wxOK | wxICON_WARNING, this);
            return;
        }

        FlushCurrentPlay(false);
        has_override_meta_ = false;
        ResetMediaVisuals(wx_path, fn.GetName(), is_known_audio_ext(fn.GetExt()));
        current_uri_ = item->path;
        current_source_ = "local";

        if (playlist_.current_index() >= 0 &&
            static_cast<unsigned int>(playlist_.current_index()) < playlist_box_->GetCount()) {
            playlist_box_->SetSelection(playlist_.current_index());
        }

        if (backend_.open_file(current_uri_)) {
            backend_.play();
            int pct = static_cast<int>(vol_bar_->GetValue() * 100.0 + 0.5);
            backend_.set_volume(pct);
            SetTitle(wxString::FromUTF8(u8"VsLop \u2014 ") + fn.GetFullName());
        }
    }

    void PlayNext(bool auto_advance) {
        if (playlist_.next(auto_advance)) PlayCurrentPlaylistItem();
    }

    void PlayPrevious() {
        if (backend_.get_position_ms() > 3000) {
            backend_.seek_ms(0);
            return;
        }
        if (playlist_.previous()) PlayCurrentPlaylistItem();
    }

    void ToggleShuffle() {
        bool next = !playlist_.is_shuffle();
        playlist_.set_shuffle(next);
        btn_shuffle_->SetBitmap(MakeMediaIcon(MediaIcon::Shuffle,
            next ? wxColour(30, 120, 225) : wxColour(38, 42, 50)));
        btn_shuffle_->SetToolTip(wxString::FromUTF8(next
            ? u8"Al\u00E9atoire : Activ\u00E9 (R)"
            : u8"Al\u00E9atoire : D\u00E9sactiv\u00E9 (R)"));
    }

    void CycleRepeat() {
        RepeatMode m = playlist_.cycle_repeat();
        if (m == RepeatMode::None) {
            btn_repeat_->SetBitmap(MakeMediaIcon(MediaIcon::Repeat, wxColour(38, 42, 50)));
            btn_repeat_->SetToolTip(wxString::FromUTF8(u8"Boucle : D\u00E9sactiv\u00E9e (L)"));
        } else if (m == RepeatMode::All) {
            btn_repeat_->SetBitmap(MakeMediaIcon(MediaIcon::Repeat, wxColour(30, 120, 225)));
            btn_repeat_->SetToolTip("Boucle : Toute la playlist (L)");
        } else {
            btn_repeat_->SetBitmap(MakeMediaIcon(MediaIcon::Repeat, wxColour(230, 120, 20)));
            btn_repeat_->SetToolTip("Boucle : Piste actuelle (L)");
        }
    }

    void ResetMediaVisuals(const wxString& local_path, const wxString& fallback_title, bool assume_audio) {
        current_local_path_ = local_path;
        fallback_title_ = fallback_title;
        is_audio_hint_ = assume_audio;
        tried_folder_art_ = false;
        last_artwork_url_.clear();
        last_known_pos_ms_ = 0;
        opened_at_ms_ = wxGetLocalTimeMillis().GetValue();

        artwork_panel_->Clear();
        artwork_panel_->SetTrackInfo(fallback_title, "", "");
        ShowArtworkMode(assume_audio);
    }

    void ShowArtworkMode(bool show_art) {
        if (showing_artwork_ == show_art) return;
        showing_artwork_ = show_art;
        artwork_panel_->Show(show_art);
        video_panel_->Show(!show_art);
        Layout();
    }

    void TogglePlayPause() {
        if (current_uri_.empty() && !playlist_.empty()) {
            if (playlist_.current_index() < 0) playlist_.select(0);
            PlayCurrentPlaylistItem();
            return;
        }
        if (backend_.is_playing()) backend_.pause();
        else backend_.play();
    }

    void StopPlayback() {
        FlushCurrentPlay(false);
        backend_.stop();
        has_override_meta_ = false;
        seek_bar_->SetInteractive(false);
        seek_bar_->SetValue(0.0);
        pos_label_->SetLabel("00:00");
        dur_label_->SetLabel("00:00");
    }

    void ToggleMute() {
        bool next = !backend_.is_muted();
        backend_.set_mute(next);
        btn_mute_->SetBitmap(MakeMediaIcon(next ? MediaIcon::Mute : MediaIcon::Volume, wxColour(38, 42, 50)));
    }

    void SetFullscreenCursorHidden(bool hidden) {
        if (fs_cursor_hidden_ == hidden) return;
        fs_cursor_hidden_ = hidden;
        const wxCursor cur = hidden ? wxCursor(wxCURSOR_BLANK) : wxNullCursor;
        SetCursor(cur);
        if (video_panel_) video_panel_->SetCursor(cur);
        if (artwork_panel_) artwork_panel_->SetCursor(cur);
    }

    void WakeFullscreenHud() {
        last_activity_ms_ = wxGetLocalTimeMillis().GetValue();
        SetFullscreenCursorHidden(false);
        if (!IsFullScreen() || !fs_hud_frame_) return;

        wxRect r = GetScreenRect();
        int h = controls_panel_->GetBestSize().y;
        fs_hud_frame_->SetSize(r.x, r.y + r.height - h, r.width, h);

        if (hud_alpha_ != 255 || !fs_hud_frame_->IsShown()) {
            hud_alpha_ = 255;
            fs_hud_frame_->SetTransparent(255);
            if (!fs_hud_frame_->IsShown()) fs_hud_frame_->Show(true);
            fs_hud_frame_->Raise();
        }
    }

    void OnCharHook(wxKeyEvent& e) {
        if (IsFullScreen()) {
            WakeFullscreenHud();
            if (e.GetKeyCode() == WXK_ESCAPE) {
                ToggleFullscreen();
                return;
            }
        }
        if (e.GetKeyCode() == WXK_SPACE && !wxDynamicCast(wxWindow::FindFocus(), wxTextCtrl)) {
            TogglePlayPause();
            return;
        }
        e.Skip();
    }

    void OnHudTimer(wxTimerEvent&) {
        if (!IsFullScreen() || !fs_hud_frame_) return;

        wxPoint cur = wxGetMousePosition();
        if (cur != last_mouse_pos_) {
            last_mouse_pos_ = cur;
            WakeFullscreenHud();
            return;
        }

        bool over_hud = fs_hud_frame_->IsShown() && fs_hud_frame_->GetScreenRect().Contains(cur);
        if (over_hud || seek_bar_->IsDragging() || vol_bar_->IsDragging()) {
            last_activity_ms_ = wxGetLocalTimeMillis().GetValue();
            if (hud_alpha_ < 255) WakeFullscreenHud();
            return;
        }

        int64_t idle_ms = wxGetLocalTimeMillis().GetValue() - last_activity_ms_;
        if (idle_ms >= 1000 && hud_alpha_ > 0) {
            hud_alpha_ = std::max(0, hud_alpha_ - 28);
            fs_hud_frame_->SetTransparent(static_cast<wxByte>(hud_alpha_));
            if (hud_alpha_ == 0) {
                fs_hud_frame_->Hide();
                SetFullscreenCursorHidden(true);
            }
        }
    }

    void ToggleFullscreen() {
        bool entering = !IsFullScreen();
        if (entering) {
            sidebar_was_shown_ = sidebar_panel_->IsShown();
            sidebar_panel_->Hide();
            ShowFullScreen(true, wxFULLSCREEN_ALL);

            if (!fs_hud_frame_) {
                fs_hud_frame_ = new wxFrame(
                    this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                    wxFRAME_NO_TASKBAR | wxFRAME_FLOAT_ON_PARENT | wxBORDER_NONE);
                fs_hud_frame_->SetSizer(new wxBoxSizer(wxVERTICAL));
                fs_hud_frame_->Bind(wxEVT_CHAR_HOOK, &VsLopFrame::OnCharHook, this);
            }

            root_sizer_->Detach(controls_panel_);
            controls_panel_->Reparent(fs_hud_frame_);
            fs_hud_frame_->GetSizer()->Add(controls_panel_, 1, wxEXPAND);
            controls_panel_->Show(true);
            fs_hud_frame_->Layout();

            last_mouse_pos_ = wxGetMousePosition();
            hud_alpha_ = 0;
            WakeFullscreenHud();
            hud_timer_.Start(30);
        } else {
            hud_timer_.Stop();
            SetFullscreenCursorHidden(false);
            if (fs_hud_frame_) {
                fs_hud_frame_->Hide();
                fs_hud_frame_->GetSizer()->Detach(controls_panel_);
                controls_panel_->Reparent(this);
                root_sizer_->Add(controls_panel_, 0, wxEXPAND);
                controls_panel_->Show(true);
            }
            ShowFullScreen(false, wxFULLSCREEN_ALL);
            if (sidebar_was_shown_) sidebar_panel_->Show();
        }
        Layout();
    }

    MediaMetadata ActiveMetadata() const {
        MediaMetadata meta = backend_.get_metadata();
        if (has_override_meta_) {
            if (!override_meta_.title.empty()) meta.title = override_meta_.title;
            if (!override_meta_.artist.empty()) meta.artist = override_meta_.artist;
            if (meta.duration_ms <= 0 && override_meta_.duration_ms > 0) meta.duration_ms = override_meta_.duration_ms;
        }
        return meta;
    }

    void FlushCurrentPlay(bool reached_end) {
        if (current_uri_.empty()) return;
        int64_t pos = backend_.get_position_ms();
        int64_t dur = backend_.get_duration_ms();
        int64_t listened = reached_end ? std::max(last_known_pos_ms_, dur) : std::max(pos, last_known_pos_ms_);
        db_.log_play(current_uri_, current_source_, ActiveMetadata(), listened, current_os_name());
        current_uri_.clear();
        last_known_pos_ms_ = 0;
    }

    void ShowWrappedDialog(bool auto_triggered) {
        int interval = db_.get_wrapped_interval_days();
        int default_days = (interval > 0) ? interval : 30;
        WrappedDialog dlg(this, db_, default_days, auto_triggered);
        dlg.ShowModal();
        if (auto_triggered) {
            db_.set_last_wrapped_shown_at(static_cast<int64_t>(std::time(nullptr)));
        }
    }

    void UpdateArtworkAndMode() {
        if (current_uri_.empty()) return;

        MediaMetadata meta = ActiveMetadata();
        wxString title = meta.title.empty() ? fallback_title_ : wxString::FromUTF8(meta.title.c_str());
        artwork_panel_->SetTrackInfo(
            title,
            wxString::FromUTF8(meta.artist.c_str()),
            wxString::FromUTF8(meta.album.c_str()));

        if (!meta.artwork_url.empty() && meta.artwork_url != last_artwork_url_) {
            last_artwork_url_ = meta.artwork_url;
            std::string local_art = file_uri_to_local_path(meta.artwork_url);
            if (!local_art.empty()) {
                artwork_panel_->LoadArtworkFile(wxString::FromUTF8(local_art.c_str()));
            }
        }

        int64_t elapsed = wxGetLocalTimeMillis().GetValue() - opened_at_ms_;
        if (!artwork_panel_->HasArtwork() && !tried_folder_art_ && elapsed >= 450 && !current_local_path_.IsEmpty()) {
            tried_folder_art_ = true;
            wxString folder_art = find_folder_artwork(current_local_path_);
            if (!folder_art.IsEmpty()) artwork_panel_->LoadArtworkFile(folder_art);
        }

        if (backend_.has_video_output()) {
            ShowArtworkMode(false);
        } else if (artwork_panel_->HasArtwork() || is_audio_hint_ ||
                   (elapsed >= 700 && !backend_.has_video_track())) {
            ShowArtworkMode(true);
        }
    }

    void OnTimer(wxTimerEvent&) {
        bool playing = backend_.is_playing();
        if (playing != last_playing_state_) {
            last_playing_state_ = playing;
            btn_play_->SetBitmap(MakeMediaIcon(playing ? MediaIcon::Pause : MediaIcon::Play, wxColour(38, 42, 50)));
        }

        int64_t pos = backend_.get_position_ms();
        int64_t dur = backend_.get_duration_ms();
        if (pos > 0) last_known_pos_ms_ = pos;

        bool has_active_media = !current_uri_.empty() && dur > 0;
        seek_bar_->SetInteractive(has_active_media);

        if (!seek_bar_->IsDragging()) {
            if (has_active_media) {
                pos_label_->SetLabel(format_ms(pos));
                dur_label_->SetLabel(format_ms(dur));
                seek_bar_->SetValue(static_cast<double>(pos) / static_cast<double>(dur));
            } else {
                pos_label_->SetLabel("00:00");
                dur_label_->SetLabel("00:00");
                seek_bar_->SetValue(0.0);
            }
        }

        UpdateArtworkAndMode();

        if (!current_uri_.empty() && backend_.is_ended()) {
            FlushCurrentPlay(true);
            PlayNext(true);
        }

        ++tick_count_;
        if (!wrapped_dialog_open_ && (tick_count_ == 12 || (tick_count_ > 12 && tick_count_ % 240 == 0))) {
            int64_t now = static_cast<int64_t>(std::time(nullptr));
            if (db_.should_auto_show_wrapped(now)) {
                wrapped_dialog_open_ = true;
                ShowWrappedDialog(true);
                wrapped_dialog_open_ = false;
            }
        }
    }

    void OnMenuOpen(wxMenuEvent&) {
        while (audio_tracks_menu_->GetMenuItemCount() > 0)
            audio_tracks_menu_->Destroy(audio_tracks_menu_->FindItemByPosition(0));
        audio_map_.clear();

        auto atracks = backend_.get_audio_tracks();
        int idx = 0;
        for (const auto& t : atracks) {
            if (idx >= 100) break;
            int mid = ID_AUDIO_TRACK_BASE + idx++;
            audio_map_[mid] = t.id;
            audio_tracks_menu_->Append(mid, wxString::FromUTF8(t.name.c_str()));
        }
        if (atracks.empty()) audio_tracks_menu_->Append(wxID_NONE, "(Aucune piste)")->Enable(false);

        while (sub_tracks_menu_->GetMenuItemCount() > 0)
            sub_tracks_menu_->Destroy(sub_tracks_menu_->FindItemByPosition(0));
        sub_map_.clear();

        auto stracks = backend_.get_subtitle_tracks();
        idx = 0;
        for (const auto& t : stracks) {
            if (idx >= 100) break;
            int mid = ID_SUB_TRACK_BASE + idx++;
            sub_map_[mid] = t.id;
            sub_tracks_menu_->Append(mid, wxString::FromUTF8(t.name.c_str()));
        }
        if (stracks.empty()) sub_tracks_menu_->Append(wxID_NONE, "(Aucun sous-titre)")->Enable(false);
    }

    void OnManageLibraryFolders(wxCommandEvent&) {
        auto folders = db_.get_library_folders();
        if (folders.empty()) {
            wxMessageBox(wxString::FromUTF8(u8"Aucun dossier dans la biblioth\u00E8que. Clique sur '+ Dossier' pour en ajouter un."),
                         wxString::FromUTF8(u8"Biblioth\u00E8que"), wxOK | wxICON_INFORMATION, this);
            return;
        }
        wxArrayString choices;
        for (const auto& f : folders) choices.Add(wxString::FromUTF8(f.c_str()));
        wxSingleChoiceDialog dlg(this, wxString::FromUTF8(u8"S\u00E9lectionne un dossier \u00E0 retirer de la biblioth\u00E8que :"),
                                 wxString::FromUTF8(u8"G\u00E9rer la biblioth\u00E8que"), choices);
        if (dlg.ShowModal() == wxID_OK) {
            db_.remove_library_folder(folders[static_cast<size_t>(dlg.GetSelection())]);
            ReloadLibrary();
        }
    }

    void OnOpenFile(wxCommandEvent&) {
        wxFileDialog dlg(this, wxString::FromUTF8(u8"Ouvrir un ou plusieurs m\u00E9dias"), "", "",
                         wxString::FromUTF8(u8"Tous les m\u00E9dias (*.*)|*.*"),
                         wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
        if (dlg.ShowModal() == wxID_OK) {
            wxArrayString paths;
            dlg.GetPaths(paths);
            OpenDroppedPaths(paths);
        }
    }

    void OnOpenFolder(wxCommandEvent&) {
        wxDirDialog dlg(this, wxString::FromUTF8(u8"Choisir un dossier de musique ou de vid\u00E9os"),
                        "", wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
        if (dlg.ShowModal() == wxID_OK) OpenFolder(dlg.GetPath());
    }

    bool TryInstallYtDlp() {
#ifdef _WIN32
        int ans = wxMessageBox(
            wxString::FromUTF8(u8"yt-dlp.exe est requis pour lire les liens YouTube.\n\nVoulez-vous le t\u00E9l\u00E9charger automatiquement depuis GitHub \u00E0 c\u00F4t\u00E9 de VsLop.exe ?"),
            "Installer yt-dlp", wxYES_NO | wxICON_QUESTION, this);
        if (ans != wxYES) return false;

        wxFileName exe(wxStandardPaths::Get().GetExecutablePath());
        wxFileName dest(exe.GetPath(), "yt-dlp.exe");
        std::string dest_utf8(dest.GetFullPath().ToUTF8().data());

        wxProgressDialog prog("Installation de yt-dlp",
                              wxString::FromUTF8(u8"T\u00E9l\u00E9chargement de yt-dlp.exe depuis GitHub..."),
                              100, this, wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_AUTO_HIDE);
        std::string err;
        int last_pct = -1;
        bool ok = download_update_file(
            "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe",
            dest_utf8,
            [&](int64_t dl, int64_t total) -> bool {
                if (total > 0) {
                    int pct = static_cast<int>((dl * 100) / total);
                    if (pct > 99) pct = 99;
                    if (pct == last_pct) return true;
                    last_pct = pct;
                    return prog.Update(pct, wxString::Format("%.1f Mo / %.1f Mo", dl / 1048576.0, total / 1048576.0));
                }
                return prog.Pulse(wxString::Format("%.1f Mo...", dl / 1048576.0));
            },
            err);
        if (!ok) {
            wxMessageBox(wxString::FromUTF8(err.c_str()), "Erreur yt-dlp", wxOK | wxICON_ERROR, this);
            return false;
        }
        prog.Update(100);
        return true;
#else
        wxMessageBox(wxString::FromUTF8(u8"yt-dlp est introuvable. Installez-le (ex: pip install yt-dlp ou gestionnaire de paquets)."),
                     "yt-dlp requis", wxOK | wxICON_WARNING, this);
        return false;
#endif
    }

    void OnOpenYouTube(wxCommandEvent&) {
        if (find_ytdlp_executable().empty()) {
            if (!TryInstallYtDlp()) return;
        }

        YouTubeDialog dlg(this);
        if (dlg.ShowModal() != wxID_OK) return;
        wxString url = dlg.GetUrl();
        if (url.IsEmpty()) return;

        bool audio_only = dlg.IsAudioOnly();
        ResolvedStream res;
        {
            wxBusyCursor wait;
            res = resolve_stream_with_ytdlp(std::string(url.ToUTF8().data()), audio_only);
        }

        if (!res.success) {
            wxMessageBox(wxString::FromUTF8(u8"Impossible d'ouvrir ce lien :\n") +
                         wxString::FromUTF8(res.error_message.c_str()),
                         "Erreur YouTube / yt-dlp", wxOK | wxICON_ERROR, this);
            return;
        }

        FlushCurrentPlay(false);
        override_meta_ = MediaMetadata{};
        override_meta_.title = res.title;
        override_meta_.artist = res.artist;
        override_meta_.duration_ms = res.duration_ms;
        has_override_meta_ = true;

        ResetMediaVisuals("", wxString::FromUTF8(res.title.c_str()), audio_only);
        current_uri_ = res.canonical_url;
        current_source_ = res.source_type;

        if (backend_.open_disc(res.stream_url)) {
            backend_.play();
            int pct = static_cast<int>(vol_bar_->GetValue() * 100.0 + 0.5);
            backend_.set_volume(pct);
            SetTitle(wxString::FromUTF8(u8"VsLop \u2014 ") + wxString::FromUTF8(res.title.c_str()));
        }
    }

    void OnOpenDisc(wxCommandEvent&) {
        wxArrayString choices;
        choices.Add("DVD");
        choices.Add("CD Audio");
        wxSingleChoiceDialog type_dlg(this, "Quel type de disque lire ?", "Ouvrir un disque", choices);
        if (type_dlg.ShowModal() != wxID_OK) return;

        wxString drive = wxGetTextFromUser("Lettre du lecteur (ex: E: sur Windows ou /dev/sr0 sur Linux) :",
                                           "Lecteur optique", "E:", this);
        if (drive.IsEmpty()) return;

        bool is_dvd = (type_dlg.GetSelection() == 0);
        std::string d = std::string(drive.ToUTF8().data());
        std::string uri = (is_dvd ? "dvd:///" : "cdda:///") + d;
        if (!uri.empty() && uri.back() != '/') uri += '/';

        FlushCurrentPlay(false);
        has_override_meta_ = false;
        ResetMediaVisuals("", is_dvd ? "DVD" : "CD Audio", !is_dvd);
        current_uri_ = uri;
        current_source_ = is_dvd ? "dvd" : "cd";
        if (backend_.open_disc(uri)) {
            backend_.play();
            SetTitle(wxString::FromUTF8(u8"VsLop \u2014 ") + (is_dvd ? "DVD" : "CD Audio"));
        }
    }

    void OnOpenUrl(wxCommandEvent&) {
        wxString url = wxGetTextFromUser(wxString::FromUTF8(u8"Entrez l'URL du flux r\u00E9seau (http, rtsp, m3u8...) :"),
                                         wxString::FromUTF8(u8"Ouvrir un flux r\u00E9seau"), "", this);
        if (url.IsEmpty()) return;
        FlushCurrentPlay(false);
        has_override_meta_ = false;
        ResetMediaVisuals("", wxString::FromUTF8(u8"Flux r\u00E9seau"), false);
        current_uri_ = std::string(url.ToUTF8().data());
        current_source_ = "stream";
        if (backend_.open_disc(current_uri_)) {
            backend_.play();
            SetTitle(wxString::FromUTF8(u8"VsLop \u2014 Flux r\u00E9seau"));
        }
    }

    void OnLoadSub(wxCommandEvent&) {
        wxFileDialog dlg(this, "Charger des sous-titres", "", "",
                         "Sous-titres (*.srt;*.ass;*.ssa;*.vtt)|*.srt;*.ass;*.ssa;*.vtt|Tous (*.*)|*.*",
                         wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (dlg.ShowModal() == wxID_OK) {
            backend_.add_subtitle_file(std::string(dlg.GetPath().ToUTF8().data()));
        }
    }

    void OnShowWrapped(wxCommandEvent&) {
        if (wrapped_dialog_open_) return;
        wrapped_dialog_open_ = true;
        ShowWrappedDialog(false);
        wrapped_dialog_open_ = false;
    }

    void OnSnapshot(wxCommandEvent&) {
        if (!backend_.has_video_output()) {
            wxMessageBox(wxString::FromUTF8(u8"Aucune vid\u00E9o en cours de lecture."),
                         "Capture", wxOK | wxICON_INFORMATION, this);
            return;
        }
        wxString dir = wxStandardPaths::Get().GetUserDir(wxStandardPaths::Dir_Pictures);
        if (dir.IsEmpty() || !wxDirExists(dir)) {
            dir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
        }
        std::time_t now = std::time(nullptr);
        char ts[32];
        std::strftime(ts, sizeof(ts), "%Y%m%d_%H%M%S", std::localtime(&now));
        wxFileName out_fn(dir, wxString::Format("VsLop_%s.png", ts));
        if (backend_.take_snapshot(std::string(out_fn.GetFullPath().ToUTF8().data()))) {
            wxMessageBox(wxString::FromUTF8(u8"Capture enregistr\u00E9e :\n") + out_fn.GetFullPath(),
                         "Capture", wxOK | wxICON_INFORMATION, this);
        } else {
            wxMessageBox(wxString::FromUTF8(u8"Impossible d'enregistrer la capture."),
                         "Capture", wxOK | wxICON_ERROR, this);
        }
    }

    void OnShowEqualizer(wxCommandEvent&) {
        EqualizerDialog dlg(this, backend_);
        dlg.ShowModal();
    }

    void OnShowAbout(wxCommandEvent&) {
        AboutDialog dlg(this, backend_.get_engine_version());
        dlg.ShowModal();
    }

    wxBoxSizer* root_sizer_ = nullptr;
    wxBoxSizer* stage_sizer_ = nullptr;
    wxFrame* fs_hud_frame_ = nullptr;
    bool fs_cursor_hidden_ = false;
    wxPanel* video_panel_ = nullptr;
    ArtworkPanel* artwork_panel_ = nullptr;
    wxPanel* sidebar_panel_ = nullptr;
    wxNotebook* sidebar_tabs_ = nullptr;
    wxStaticText* playlist_title_ = nullptr;
    wxListBox* playlist_box_ = nullptr;
    wxStaticText* library_count_lbl_ = nullptr;
    wxTextCtrl* library_search_ = nullptr;
    wxListBox* library_box_ = nullptr;
    wxPanel* controls_panel_ = nullptr;

    SeekBar* seek_bar_ = nullptr;
    SeekBar* vol_bar_ = nullptr;
    wxStaticText* pos_label_ = nullptr;
    wxStaticText* dur_label_ = nullptr;
    wxStaticText* vol_label_ = nullptr;

    wxButton* btn_play_ = nullptr;
    wxButton* btn_playlist_ = nullptr;
    wxButton* btn_shuffle_ = nullptr;
    wxButton* btn_repeat_ = nullptr;
    wxButton* btn_mute_ = nullptr;

    wxMenu* audio_tracks_menu_ = nullptr;
    wxMenu* sub_tracks_menu_ = nullptr;
    std::map<int, int> audio_map_;
    std::map<int, int> sub_map_;

    wxTimer timer_;
    wxTimer hud_timer_;
    wxPoint last_mouse_pos_;
    int64_t last_activity_ms_ = 0;
    int hud_alpha_ = 255;
    bool showing_artwork_ = false;
    bool is_audio_hint_ = false;
    bool tried_folder_art_ = false;
    bool wrapped_dialog_open_ = false;
    bool sidebar_was_shown_ = false;
    bool last_playing_state_ = false;
    bool has_override_meta_ = false;
    MediaMetadata override_meta_;
    int64_t opened_at_ms_ = 0;
    int64_t last_known_pos_ms_ = 0;
    int64_t tick_count_ = 0;
    wxString current_local_path_;
    wxString fallback_title_;
    std::string last_artwork_url_;

    std::vector<PlaylistItem> library_items_;
    std::vector<PlaylistItem> library_filtered_;
    Playlist playlist_;
    VlcBackend backend_;
    WrappedDB db_;
    std::string current_uri_;
    std::string current_source_ = "local";
};

bool MediaDropTarget::OnDropFiles(wxCoord, wxCoord, const wxArrayString& filenames) {
    owner_->OpenDroppedPaths(filenames);
    return true;
}

class VsLopApp : public wxApp {
public:
    bool OnInit() override {
        wxInitAllImageHandlers();
        new VsLopFrame();
        return true;
    }
};

#ifdef __WXGTK__
wxIMPLEMENT_APP_NO_MAIN(VsLopApp);

int main(int argc, char** argv) {
    setenv("GDK_BACKEND", "x11", 0);
    return wxEntry(argc, argv);
}
#else
wxIMPLEMENT_APP(VsLopApp);
#endif