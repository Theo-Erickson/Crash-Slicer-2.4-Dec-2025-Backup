#include "BgTrayHost.hpp"
#include "BackgroundSliceRunner.hpp"

#include "slic3r/GUI/GUI_App.hpp"      // wxGetApp().app_config
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/GUI.hpp"          // desktop_open_any_folder
#include "slic3r/GUI/wxExtensions.hpp" // append_menu_item, append_submenu
#include "slic3r/Utils/Process.hpp"    // start_new_slicer
#include "libslic3r/Utils.hpp"         // Slic3r::var, data_dir
#include "libslic3r/AppConfig.hpp"
#include "libslic3r/BackgroundSlice/RecentSlices.hpp"
#include "libslic3r/BackgroundSlice/BgTrayMode.hpp"

#include <boost/filesystem.hpp>
#include <boost/log/trivial.hpp>

#include <algorithm>
#include <vector>

#include <wx/taskbar.h>
#include <wx/evtloop.h>
#include <wx/timer.h>
#include <wx/icon.h>
#include <wx/menu.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/gauge.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/utils.h>                  // wxLaunchDefaultApplication

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

namespace fs = boost::filesystem;
using Slic3r::BackgroundSlice::TrayIconMode;

namespace {

// Grace period before a non-resident tray icon retires after completion.
constexpr int kGraceMs = 12000;
// How many recent jobs are shown inline in the top-level menu before the rest spill
// into a "More recent" submenu.
constexpr std::size_t kInlineRecent = 10;

static std::string recent_json_path()
{
    return (fs::path(Slic3r::data_dir()) / "bgslice_recent.json").string();
}

static TrayIconMode read_tray_mode()
{
    int index = 2;   // Resident default
    if (GUI::wxGetApp().app_config) {
        const std::string v = GUI::wxGetApp().app_config->get("bgslice_tray_icon");
        if (!v.empty()) { try { index = std::stoi(v); } catch (...) { index = 2; } }
    }
    return Slic3r::BackgroundSlice::tray_mode_from_index(index);
}

class TrayHost;

// wxTaskBarIcon subclass: rebuilds its right-click menu on demand from host state.
class TrayIcon : public wxTaskBarIcon
{
public:
    explicit TrayIcon(TrayHost* host) : m_host(host) {}
    wxMenu* CreatePopupMenu() override;   // defined below, after TrayHost
private:
    // Append one recent job as an expandable submenu (source -> outputs -> reveal).
    void append_job(wxMenu* menu, const Slic3r::BackgroundSlice::RecentSliceEntry& e);
    TrayHost* m_host;
};

class TrayHost
{
public:
    explicit TrayHost(const SliceJob& job) : m_job(job) {}

    void run();

    // Menu / event actions.
    void open_orca()        { start_new_slicer(); }
    void reveal()           { if (!m_reveal.empty()) desktop_open_any_folder(m_reveal); }
    bool has_reveal() const { return !m_reveal.empty(); }
    void open_path(const std::string& p)   { if (!p.empty() && fs::exists(p)) wxLaunchDefaultApplication(wxString::FromUTF8(p.c_str())); }
    void reveal_path(const std::string& p) { if (!p.empty()) desktop_open_any_folder(p); }
    void request_exit();

private:
    void set_tooltip(const wxString& text);
    void build_progress_dialog();
    void on_done(const SliceResult& r);

    SliceJob     m_job;
    TrayIconMode m_mode = TrayIconMode::Resident;
    TrayIcon*    m_icon = nullptr;
    wxEventLoop  m_loop;
    wxTimer      m_grace;
    wxIcon       m_img;
    std::string  m_reveal;
    bool         m_exiting = false;

    // Progress dialog (pulsing while slicing, then a result + "Open folder").
    wxDialog*      m_dlg    = nullptr;
    wxGauge*       m_gauge  = nullptr;
    wxStaticText*  m_status = nullptr;
    wxButton*      m_open   = nullptr;
    wxTimer        m_pulse;
};

void TrayIcon::append_job(wxMenu* menu, const Slic3r::BackgroundSlice::RecentSliceEntry& e)
{
    const wxString src_name = wxString::FromUTF8(fs::path(e.source).filename().string().c_str());
    wxString label = (e.ok ? wxString("") : wxString::FromUTF8("\xE2\x9C\x97 ")) + src_name;
    if (!e.when.empty())
        label += "  (" + wxString::FromUTF8(e.when.c_str()) + (e.ok ? ")" : wxString::FromUTF8(" \xE2\x80\x94 failed)"));

    wxMenu* job = new wxMenu();
    const std::string source = e.source;
    append_menu_item(job, wxID_ANY, _L("Open source") + ": " + src_name, "",
        [this, source](wxCommandEvent&) { m_host->open_path(source); }, "", this);
    for (const std::string& out : e.outputs) {
        const wxString out_name = wxString::FromUTF8(fs::path(out).filename().string().c_str());
        const std::string outp = out;
        append_menu_item(job, wxID_ANY, _L("Open") + ": " + out_name, "",
            [this, outp](wxCommandEvent&) { m_host->open_path(outp); }, "", this);
    }
    if (!e.outputs.empty() || !e.source.empty()) {
        const std::string reveal = e.outputs.empty() ? e.source : e.outputs.front();
        append_menu_item(job, wxID_ANY, _L("Reveal output folder"), "",
            [this, reveal](wxCommandEvent&) { m_host->reveal_path(reveal); }, "", this);
    }
    append_submenu(menu, job, wxID_ANY, label, "");
}

wxMenu* TrayIcon::CreatePopupMenu()
{
    wxMenu* menu = new wxMenu();
    append_menu_item(menu, wxID_ANY, _L("Open CrashSlicer"), "",
        [this](wxCommandEvent&) { m_host->open_orca(); }, "", this);
    if (m_host->has_reveal())
        append_menu_item(menu, wxID_ANY, _L("Open output folder"), "",
            [this](wxCommandEvent&) { m_host->reveal(); }, "", this);

    // Recent slices: newest kInlineRecent inline, the rest under "More recent".
    std::vector<Slic3r::BackgroundSlice::RecentSliceEntry> entries =
        Slic3r::BackgroundSlice::load_recent(recent_json_path());
    menu->AppendSeparator();
    if (entries.empty()) {
        wxMenuItem* none = menu->Append(wxID_ANY, _L("No recent slices"));
        none->Enable(false);
    } else {
        const std::size_t inl = std::min(entries.size(), kInlineRecent);
        for (std::size_t i = 0; i < inl; ++i)
            append_job(menu, entries[i]);
        if (entries.size() > kInlineRecent) {
            wxMenu* more = new wxMenu();
            for (std::size_t i = kInlineRecent; i < entries.size(); ++i)
                append_job(more, entries[i]);
            append_submenu(menu, more, wxID_ANY, _L("Older"), "");
            
            
        }
    }

    menu->AppendSeparator();
    append_menu_item(menu, wxID_ANY, _L("Remove tray icon"), "",
        [this](wxCommandEvent&) { m_host->request_exit(); }, "", this);
    return menu;
}

void TrayHost::set_tooltip(const wxString& text)
{
    if (m_icon && m_img.IsOk())
        m_icon->SetIcon(m_img, text);
}

void TrayHost::request_exit()
{
    if (m_exiting)
        return;
    m_exiting = true;
    m_pulse.Stop();
    m_grace.Stop();
    if (m_loop.IsRunning())
        m_loop.Exit();
}

void TrayHost::build_progress_dialog()
{
    const wxString name = wxString::FromUTF8(fs::path(m_job.target_file).filename().string().c_str());

    m_dlg = new wxDialog(nullptr, wxID_ANY, _L("Slice in background"),
                         wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    if (m_img.IsOk())
        m_dlg->SetIcon(m_img);

    auto* top = new wxBoxSizer(wxVERTICAL);
    m_status = new wxStaticText(m_dlg, wxID_ANY, wxString::Format(_L("Slicing %s…"), name));
    top->Add(m_status, 0, wxALL, 12);

    m_gauge = new wxGauge(m_dlg, wxID_ANY, 100, wxDefaultPosition, wxSize(m_dlg->FromDIP(320), -1));
    top->Add(m_gauge, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

    auto* btns = new wxBoxSizer(wxHORIZONTAL);
    m_open = new wxButton(m_dlg, wxID_ANY, _L("Open output folder"));
    m_open->Enable(false);
    m_open->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { reveal(); });
    auto* close = new wxButton(m_dlg, wxID_CANCEL, _L("Close"));
    // Closing the dialog ends the session in non-resident modes; in Resident mode it
    // just hides the dialog and leaves the icon in the tray until "Remove tray icon".
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_dlg) m_dlg->Hide();
        if (m_mode != TrayIconMode::Resident) request_exit();
    });
    btns->AddStretchSpacer();
    btns->Add(m_open, 0, wxRIGHT, 8);
    btns->Add(close, 0);
    top->Add(btns, 0, wxEXPAND | wxALL, 12);

    m_dlg->SetSizerAndFit(top);
    m_dlg->CenterOnScreen();

    // Closing the window ends the session; hide rather than let the default handler
    // destroy it (run() cleanup owns destruction).
    m_dlg->Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
        if (m_dlg) m_dlg->Hide();
        if (m_mode != TrayIconMode::Resident) request_exit();
    });

    // Pulse the gauge (indeterminate — the child slice reports no incremental progress).
    m_pulse.SetOwner(m_dlg);
    m_dlg->Bind(wxEVT_TIMER, [this](wxTimerEvent&) { if (m_gauge) m_gauge->Pulse(); });
    m_pulse.Start(120);

    m_dlg->Show();
}

void TrayHost::on_done(const SliceResult& r)
{
    m_reveal = r.reveal_path;
    m_pulse.Stop();

    if (m_gauge)  m_gauge->SetValue(r.ok ? 100 : 0);
    if (m_status) m_status->SetLabel(r.ok ? _L("Slice complete.") : _L("Slice failed."));
    if (m_open)   m_open->Enable(r.ok && !m_reveal.empty());
    if (m_dlg)    m_dlg->Layout();

    set_tooltip(r.ok ? _L("CrashSlicer — slice complete") : _L("CrashSlicer — slice failed"));

#ifdef __WXMSW__
    if (m_icon) {
        m_icon->ShowBalloon(
            r.ok ? _L("Background slice complete") : _L("Background slice failed"),
            wxString::FromUTF8(r.message.c_str()),
            kGraceMs,
            r.ok ? wxICON_INFORMATION : wxICON_ERROR);
    }
#endif

    // Resident mode keeps the icon until the user removes it; other modes retire it
    // after a short grace so app-closed slices don't leave an icon forever.
    if (m_mode != TrayIconMode::Resident)
        m_grace.Start(kGraceMs, wxTIMER_ONE_SHOT);
}

void TrayHost::run()
{
    m_mode = read_tray_mode();
    m_icon = new TrayIcon(this);

    // CrashSlicer-branded tray icon (multi-size .ico -> crisp at notification-area size).
    m_img = wxIcon(wxString::FromUTF8(Slic3r::var("CrashSlicer.ico").c_str()), wxBITMAP_TYPE_ICO);
    if (m_img.IsOk())
        m_icon->SetIcon(m_img, _L("CrashSlicer — slicing in background…"));
    else
        BOOST_LOG_TRIVIAL(warning) << "[bgslice] tray icon image failed to load";

    // Double-click or toast-click opens the output folder once we have one.
    m_icon->Bind(wxEVT_TASKBAR_LEFT_DCLICK, [this](wxTaskBarIconEvent&) { reveal(); });
#ifdef __WXMSW__
    m_icon->Bind(wxEVT_TASKBAR_BALLOON_CLICK, [this](wxTaskBarIconEvent&) { reveal(); });
#endif

    // Grace timer fires on the icon.
    m_grace.SetOwner(m_icon);
    m_icon->Bind(wxEVT_TIMER, [this](wxTimerEvent&) { request_exit(); });

    build_progress_dialog();

    spawn_slice_async(m_job, [this](const SliceResult& r) { on_done(r); });

    {
        wxEventLoopActivator activate(&m_loop);
        m_loop.Run();
    }

    m_pulse.Stop();
    m_grace.Stop();
    if (m_dlg) {
        m_dlg->Destroy();
        m_dlg = nullptr;
    }
    if (m_icon) {
        m_icon->RemoveIcon();
        m_icon->Destroy();
        m_icon = nullptr;
    }
}

} // namespace

void run_tray_session(const SliceJob& job)
{
    TrayHost host(job);
    host.run();
}

}}} // namespace Slic3r::GUI::BackgroundSlice
