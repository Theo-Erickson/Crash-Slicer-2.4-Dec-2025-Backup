#pragma once

#include "BackgroundSliceRunner.hpp"                       // SliceResult
#include "libslic3r/BackgroundSlice/BgTrayMode.hpp"        // TrayIconMode

#include <string>
#include <wx/icon.h>

class wxTimer;
class wxTimerEvent;

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

class TrayAgentIcon;   // wxTaskBarIcon subclass, defined in the .cpp

// Persistent main-app notification-area presence for background slicing. Owned by
// MainFrame; lives for the app's lifetime. Windows-only in practice (the whole
// background-slice feature is Windows-first); the class compiles everywhere but only
// does anything under __WXMSW__.
class BgTrayAgent
{
public:
    BgTrayAgent();
    ~BgTrayAgent();

    // Re-read the preference and apply the current show/hide state.
    void refresh_from_config();

    // Warm-slice lifecycle hooks (called from run_warm).
    void on_slice_started(const std::string& source_name);
    void on_slice_finished(const SliceResult& r);

    // Menu actions (public so the icon's menu lambdas can reach them).
    void show_main_window();
    void slice_a_file();                    // file dialog -> run_warm
    void open_path(const std::string& p);   // open a file with its default app
    void reveal_path(const std::string& p); // select the file in Explorer
    void quit_app();                        // really exit CrashSlicer (leaves resident tray)

private:
    void apply_visibility();                // show/hide per tray_should_be_visible
    void set_tooltip(const wxString& text);
    void on_grace_timeout(wxTimerEvent&);

    Slic3r::BackgroundSlice::TrayIconMode m_mode = Slic3r::BackgroundSlice::TrayIconMode::Resident;
    bool           m_slicing = false;
    wxIcon         m_img;
    TrayAgentIcon* m_icon = nullptr;
    wxTimer*       m_grace = nullptr;       // hides the icon after a slice in OnlyWhileSlicing
    std::string    m_last_reveal;

    friend class TrayAgentIcon;
};

}}} // namespace Slic3r::GUI::BackgroundSlice
