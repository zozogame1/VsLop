#include <wx/wx.h>
#include <wx/filename.h>
#include "vlc_backend.h"
#include "codec_registry.h"
#include "wrapped_db.h"
#include <ctime>

#ifdef __WXGTK__
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#endif

static std::string current_os_name() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

class VsLopFrame : public wxFrame {
public:
    VsLopFrame() : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8("VsLop â€” Tier 1"), wxDefaultPosition, wxSize(900, 600)) {
        db_.open("vslop_wrapped.db");

        auto* root = new wxBoxSizer(wxVERTICAL);
        video_panel_ = new wxPanel(this);
        video_panel_->SetBackgroundColour(*wxBLACK);
        root->Add(video_panel_, 1, wxEXPAND);

        auto* controls = new wxBoxSizer(wxHORIZONTAL);
        auto* btn_open    = new wxButton(this, wxID_OPEN, "Ouvrir fichier");
        auto* btn_play    = new wxButton(this, wxID_ANY, "Play / Pause");
        auto* btn_stop    = new wxButton(this, wxID_STOP, "Stop");
        auto* btn_wrapped = new wxButton(this, wxID_ANY, "Mon Wrapped");

        controls->Add(btn_open, 0, wxALL, 5);
        controls->Add(btn_play, 0, wxALL, 5);
        controls->Add(btn_stop, 0, wxALL, 5);
        controls->AddStretchSpacer();
        controls->Add(btn_wrapped, 0, wxALL, 5);
        root->Add(controls, 0, wxEXPAND);

        SetSizer(root);

        btn_open->Bind(wxEVT_BUTTON, &VsLopFrame::OnOpen, this);
        btn_play->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (backend_.is_playing()) backend_.pause();
            else backend_.play();
        });
        btn_stop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FlushCurrentPlay(); backend_.stop(); });
        btn_wrapped->Bind(wxEVT_BUTTON, &VsLopFrame::OnShowWrapped, this);
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) { FlushCurrentPlay(); e.Skip(); });

        Show();
        InitBackend();
    }

private:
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
    }

    void FlushCurrentPlay() {
        if (current_uri_.empty()) return;
        int64_t listened = backend_.get_position_ms();
        db_.log_play(current_uri_, "local", backend_.get_metadata(), listened, current_os_name());
        current_uri_.clear();
    }

    void OnOpen(wxCommandEvent&) {
        wxFileDialog dlg(this, wxString::FromUTF8("Ouvrir un mÃ©dia"), "", "",
                         wxString::FromUTF8("Tous les mÃ©dias (*.*)|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (dlg.ShowModal() != wxID_OK) return;

        wxFileName fn(dlg.GetPath());
        auto check = check_format_support(fn.GetExt().ToStdString(), VSLOP_TIER);
        if (!check.supported) {
            wxMessageBox(wxString::FromUTF8(check.message), "Format incompatible", wxOK | wxICON_WARNING, this);
            return;
        }

        FlushCurrentPlay();
        current_uri_ = std::string(dlg.GetPath().ToUTF8().data());
        if (backend_.open_file(current_uri_)) {
            backend_.play();
            SetTitle(wxString::FromUTF8("VsLop â€” ") + fn.GetFullName());
        }
    }

    void OnShowWrapped(wxCommandEvent&) {
        std::time_t t = std::time(nullptr);
        int year = std::localtime(&t)->tm_year + 1900;
        wxMessageBox(wxString::FromUTF8(db_.generate_wrapped_summary(year)), "VsLop Wrapped", wxOK | wxICON_INFORMATION, this);
    }

    wxPanel* video_panel_ = nullptr;
    VlcBackend backend_;
    WrappedDB db_;
    std::string current_uri_;
};

class VsLopApp : public wxApp {
public:
    bool OnInit() override {
        new VsLopFrame();
        return true;
    }
};

wxIMPLEMENT_APP(VsLopApp);