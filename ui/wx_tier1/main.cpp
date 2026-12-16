#include <wx/wx.h>
#include <wx/filename.h>
#include <wx/dnd.h>
#include <wx/dcbuffer.h>
#include <wx/scrolwin.h>
#include <wx/statline.h>
#include <wx/image.h>
#include "vlc_backend.h"
#include "codec_registry.h"
#include "wrapped_db.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>

#ifdef __WXGTK__
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#endif

enum {
    ID_OPEN_DISC = 1001,
    ID_OPEN_URL,
    ID_PLAY_PAUSE,
    ID_STOP,
    ID_FULLSCREEN,
    ID_MUTE,
    ID_LOAD_SUB,
    ID_WRAPPED,
    ID_RATE_05,
    ID_RATE_10,
    ID_RATE_125,
    ID_RATE_15,
    ID_RATE_20,
    ID_TIMER,
    ID_AUDIO_TRACK_BASE = 2000,
    ID_SUB_TRACK_BASE   = 3000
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

static bool is_known_audio_ext(const wxString& ext_in) {
    std::string ext = ext_in.ToStdString();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    static const char* kAudioExts[] = {
        "mp3", "flac", "wav", "ogg", "opus", "m4a", "aac", "wma", "aiff", "aif", "ape", "mpc", "mid", "midi"
    };
    for (const char* e : kAudioExts) {
        if (ext == e) return true;
    }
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

// Panneau affichant la pochette d'album (ou un disque stylise) et les infos du morceau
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

// Fenetre Wrapped interactive avec choix de periode et frequence d'auto-affichage
class WrappedDialog : public wxDialog {
public:
    WrappedDialog(wxWindow* parent, WrappedDB& db, int default_days, bool auto_triggered)
        : wxDialog(parent, wxID_ANY,
                   wxString::FromUTF8(auto_triggered ? u8"VsLop Wrapped \u2014 Bilan de la p\u00E9riode" : "VsLop Wrapped"),
                   wxDefaultPosition, wxSize(640, 580),
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          db_(db) {
        auto* root = new wxBoxSizer(wxVERTICAL);

        // Barre de controles : periode + frequence automatique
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
        switch (idx) {
            case 0: return 7;
            case 1: return 30;
            case 2: return 365;
            default: return 0;
        }
    }

    static int days_to_freq_index(int days) {
        if (days <= 0) return 0;
        if (days <= 7) return 1;
        if (days <= 30) return 2;
        return 3;
    }

    static int freq_index_to_days(int idx) {
        switch (idx) {
            case 1: return 7;
            case 2: return 30;
            case 3: return 365;
            default: return 0;
        }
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
                            + wxString::FromUTF8(e.plays > 1 ? u8" \u00E9c.)" : u8" \u00E9c.)");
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

        // Resume global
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
        add_stat(wxString::Format("%d", r.total_plays), wxString::FromUTF8(u8"Lectures"));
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

        AddSectionTitle(sizer, "Par source (local, CD, DVD, flux)");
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
        : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(u8"VsLop \u2014 Tier 1"),
                  wxDefaultPosition, wxSize(980, 640)),
          timer_(this, ID_TIMER) {
        db_.open("vslop_wrapped.db");
        BuildMenus();
        BuildUI();
        SetDropTarget(new MediaDropTarget(this));

        Bind(wxEVT_TIMER, &VsLopFrame::OnTimer, this, ID_TIMER);
        Bind(wxEVT_MENU_OPEN, &VsLopFrame::OnMenuOpen, this);
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            timer_.Stop();
            FlushCurrentPlay();
            e.Skip();
        });

        Show();
        InitBackend();
        timer_.Start(250);
    }

    void OpenLocalPath(const wxString& path) {
        wxFileName fn(path);
        auto check = check_format_support(fn.GetExt().ToStdString(), VSLOP_TIER);
        if (!check.supported) {
            wxMessageBox(wxString::FromUTF8(check.message.c_str()), "Format incompatible", wxOK | wxICON_WARNING, this);
            return;
        }
        FlushCurrentPlay();
        ResetMediaVisuals(path, fn.GetName(), is_known_audio_ext(fn.GetExt()));
        current_uri_ = std::string(path.ToUTF8().data());
        current_source_ = "local";
        if (backend_.open_file(current_uri_)) {
            backend_.play();
            backend_.set_volume(vol_slider_->GetValue());
            SetTitle(wxString::FromUTF8(u8"VsLop \u2014 ") + fn.GetFullName());
        }
    }

private:
    void BuildMenus() {
        auto* mbar = new wxMenuBar();

        auto* m_media = new wxMenu();
        m_media->Append(wxID_OPEN, wxString::FromUTF8(u8"Ouvrir un fichier...\tCtrl+O"));
        m_media->Append(ID_OPEN_DISC, wxString::FromUTF8(u8"Ouvrir un disque (CD / DVD)...\tCtrl+D"));
        m_media->Append(ID_OPEN_URL, wxString::FromUTF8(u8"Ouvrir un flux r\u00E9seau...\tCtrl+N"));
        m_media->AppendSeparator();
        m_media->Append(wxID_EXIT, wxString::FromUTF8(u8"Quitter\tCtrl+Q"));
        mbar->Append(m_media, wxString::FromUTF8(u8"M\u00E9dia"));

        auto* m_play = new wxMenu();
        m_play->Append(ID_PLAY_PAUSE, wxString::FromUTF8(u8"Lecture / Pause\tSpace"));
        m_play->Append(ID_STOP, wxString::FromUTF8(u8"Stop\tS"));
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
        mbar->Append(m_video, wxString::FromUTF8(u8"Vid\u00E9o"));

        auto* m_wrapped = new wxMenu();
        m_wrapped->Append(ID_WRAPPED, wxString::FromUTF8(u8"Ouvrir VsLop Wrapped (et r\u00E9glages)..."));
        mbar->Append(m_wrapped, "Wrapped");

        SetMenuBar(mbar);

        Bind(wxEVT_MENU, &VsLopFrame::OnOpenFile, this, wxID_OPEN);
        Bind(wxEVT_MENU, &VsLopFrame::OnOpenDisc, this, ID_OPEN_DISC);
        Bind(wxEVT_MENU, &VsLopFrame::OnOpenUrl, this, ID_OPEN_URL);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { TogglePlayPause(); }, ID_PLAY_PAUSE);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { FlushCurrentPlay(); backend_.stop(); }, ID_STOP);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { ToggleFullscreen(); }, ID_FULLSCREEN);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { ToggleMute(); }, ID_MUTE);
        Bind(wxEVT_MENU, &VsLopFrame::OnLoadSub, this, ID_LOAD_SUB);
        Bind(wxEVT_MENU, &VsLopFrame::OnShowWrapped, this, ID_WRAPPED);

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
        auto* root = new wxBoxSizer(wxVERTICAL);

        stage_sizer_ = new wxBoxSizer(wxVERTICAL);
        video_panel_ = new wxPanel(this);
        video_panel_->SetBackgroundColour(*wxBLACK);
        video_panel_->Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { ToggleFullscreen(); });

        artwork_panel_ = new ArtworkPanel(this);
        artwork_panel_->Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { ToggleFullscreen(); });
        artwork_panel_->Hide();

        stage_sizer_->Add(video_panel_, 1, wxEXPAND);
        stage_sizer_->Add(artwork_panel_, 1, wxEXPAND);
        root->Add(stage_sizer_, 1, wxEXPAND);

        controls_panel_ = new wxPanel(this);
        auto* ctrl_root = new wxBoxSizer(wxVERTICAL);

        auto* seek_row = new wxBoxSizer(wxHORIZONTAL);
        time_label_ = new wxStaticText(controls_panel_, wxID_ANY, "00:00 / 00:00");
        seek_slider_ = new wxSlider(controls_panel_, wxID_ANY, 0, 0, 1000);
        seek_row->Add(seek_slider_, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);
        seek_row->Add(time_label_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
        ctrl_root->Add(seek_row, 0, wxEXPAND | wxTOP, 4);

        auto* btn_row = new wxBoxSizer(wxHORIZONTAL);
        auto* btn_play = new wxButton(controls_panel_, wxID_ANY, "Play / Pause");
        auto* btn_stop = new wxButton(controls_panel_, wxID_ANY, "Stop");
        auto* btn_fs   = new wxButton(controls_panel_, wxID_ANY, wxString::FromUTF8(u8"Plein \u00E9cran"));
        btn_mute_      = new wxButton(controls_panel_, wxID_ANY, "Son");
        vol_slider_    = new wxSlider(controls_panel_, wxID_ANY, 80, 0, 100, wxDefaultPosition, wxSize(120, -1));
        auto* btn_wrap = new wxButton(controls_panel_, wxID_ANY, "Wrapped");

        btn_row->Add(btn_play, 0, wxALL, 4);
        btn_row->Add(btn_stop, 0, wxALL, 4);
        btn_row->Add(btn_fs, 0, wxALL, 4);
        btn_row->AddStretchSpacer();
        btn_row->Add(btn_mute_, 0, wxALL, 4);
        btn_row->Add(vol_slider_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        btn_row->Add(btn_wrap, 0, wxALL, 4);
        ctrl_root->Add(btn_row, 0, wxEXPAND | wxBOTTOM, 4);

        controls_panel_->SetSizer(ctrl_root);
        root->Add(controls_panel_, 0, wxEXPAND);
        SetSizer(root);

        btn_play->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { TogglePlayPause(); });
        btn_stop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FlushCurrentPlay(); backend_.stop(); });
        btn_fs->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ToggleFullscreen(); });
        btn_mute_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ToggleMute(); });
        btn_wrap->Bind(wxEVT_BUTTON, &VsLopFrame::OnShowWrapped, this);

        vol_slider_->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) {
            backend_.set_volume(vol_slider_->GetValue());
        });

        seek_slider_->Bind(wxEVT_SCROLL_THUMBTRACK, [this](wxScrollEvent&) { is_seeking_ = true; });
        seek_slider_->Bind(wxEVT_SCROLL_THUMBRELEASE, [this](wxScrollEvent&) {
            int64_t dur = backend_.get_duration_ms();
            if (dur > 0) backend_.seek_ms((dur * seek_slider_->GetValue()) / 1000);
            is_seeking_ = false;
        });
        seek_slider_->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) {
            if (!is_seeking_) {
                int64_t dur = backend_.get_duration_ms();
                if (dur > 0) backend_.seek_ms((dur * seek_slider_->GetValue()) / 1000);
            }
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

    void ResetMediaVisuals(const wxString& local_path, const wxString& fallback_title, bool assume_audio) {
        current_local_path_ = local_path;
        fallback_title_ = fallback_title;
        is_audio_hint_ = assume_audio;
        tried_folder_art_ = false;
        last_artwork_url_.clear();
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
        if (backend_.is_playing()) backend_.pause();
        else backend_.play();
    }

    void ToggleMute() {
        bool next = !backend_.is_muted();
        backend_.set_mute(next);
        btn_mute_->SetLabel(next ? "Muet" : "Son");
    }

    void ToggleFullscreen() {
        bool fs = !IsFullScreen();
        ShowFullScreen(fs, wxFULLSCREEN_ALL);
        controls_panel_->Show(!fs);
        Layout();
    }

    void FlushCurrentPlay() {
        if (current_uri_.empty()) return;
        int64_t listened = backend_.get_position_ms();
        db_.log_play(current_uri_, current_source_, backend_.get_metadata(), listened, current_os_name());
        current_uri_.clear();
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

        MediaMetadata meta = backend_.get_metadata();
        wxString title = meta.title.empty() ? fallback_title_ : wxString::FromUTF8(meta.title.c_str());
        artwork_panel_->SetTrackInfo(
            title,
            wxString::FromUTF8(meta.artist.c_str()),
            wxString::FromUTF8(meta.album.c_str()));

        // Charge la pochette des que libvlc l'a extraite
        if (!meta.artwork_url.empty() && meta.artwork_url != last_artwork_url_) {
            last_artwork_url_ = meta.artwork_url;
            std::string local_art = file_uri_to_local_path(meta.artwork_url);
            if (!local_art.empty()) {
                artwork_panel_->LoadArtworkFile(wxString::FromUTF8(local_art.c_str()));
            }
        }

        int64_t elapsed = wxGetLocalTimeMillis().GetValue() - opened_at_ms_;

        // Repli : cherche cover.jpg / folder.jpg dans le dossier si aucune pochette embarquee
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
        int64_t pos = backend_.get_position_ms();
        int64_t dur = backend_.get_duration_ms();
        time_label_->SetLabel(format_ms(pos) + " / " + format_ms(dur));
        if (!is_seeking_ && dur > 0) {
            seek_slider_->SetValue(static_cast<int>((pos * 1000) / dur));
        }

        UpdateArtworkAndMode();

        // Verification periodique du Wrapped auto (3s apres ouverture, puis toutes les 60s)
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

    void OnOpenFile(wxCommandEvent&) {
        wxFileDialog dlg(this, wxString::FromUTF8(u8"Ouvrir un m\u00E9dia"), "", "",
                         wxString::FromUTF8(u8"Tous les m\u00E9dias (*.*)|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (dlg.ShowModal() == wxID_OK) OpenLocalPath(dlg.GetPath());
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

        FlushCurrentPlay();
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
        FlushCurrentPlay();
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

    wxBoxSizer* stage_sizer_ = nullptr;
    wxPanel* video_panel_ = nullptr;
    ArtworkPanel* artwork_panel_ = nullptr;
    wxPanel* controls_panel_ = nullptr;
    wxSlider* seek_slider_ = nullptr;
    wxSlider* vol_slider_ = nullptr;
    wxStaticText* time_label_ = nullptr;
    wxButton* btn_mute_ = nullptr;
    wxMenu* audio_tracks_menu_ = nullptr;
    wxMenu* sub_tracks_menu_ = nullptr;
    std::map<int, int> audio_map_;
    std::map<int, int> sub_map_;

    wxTimer timer_;
    bool is_seeking_ = false;
    bool showing_artwork_ = false;
    bool is_audio_hint_ = false;
    bool tried_folder_art_ = false;
    bool wrapped_dialog_open_ = false;
    int64_t opened_at_ms_ = 0;
    int64_t tick_count_ = 0;
    wxString current_local_path_;
    wxString fallback_title_;
    std::string last_artwork_url_;

    VlcBackend backend_;
    WrappedDB db_;
    std::string current_uri_;
    std::string current_source_ = "local";
};

bool MediaDropTarget::OnDropFiles(wxCoord, wxCoord, const wxArrayString& filenames) {
    if (!filenames.IsEmpty()) owner_->OpenLocalPath(filenames[0]);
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

wxIMPLEMENT_APP(VsLopApp);