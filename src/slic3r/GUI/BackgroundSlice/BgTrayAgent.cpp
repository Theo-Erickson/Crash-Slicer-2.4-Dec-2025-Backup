#include "BgTrayAgent.hpp"
#include "BackgroundSliceRunner.hpp"

#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/MainFrame.hpp"      // quit_from_tray
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/GUI.hpp"            // desktop_open_any_folder
#include "slic3r/GUI/wxExtensions.hpp"  // append_menu_item, append_submenu
#include "libslic3r/BackgroundSlice/RecentSlices.hpp"
#include "libslic3r/AppConfig.hpp"
#include "libslic3r/Utils.hpp"          // Slic3r::var, data_dir

#include <boost/filesystem.hpp>
#include <boost/log/trivial.hpp>

#include <string>
#include <algorithm>
#include <vector>

#include <wx/taskbar.h>
#include <wx/timer.h>
#include <wx/menu.h>
#include <wx/bitmap.h>
#include <wx/filedlg.h>
#include <wx/toplevel.h>
#include <wx/utils.h>                   // wxLaunchDefaultApplication

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// Bring the libslic3r-side helpers (TrayIconMode, tray_should_be_visible,
// tray_mode_from_index, RecentSliceEntry, load_recent) into scope.
using namespace Slic3r::BackgroundSlice;

namespace fs = boost::filesystem;

// Hide the icon this long after a slice completes in OnlyWhileSlicing mode.
static constexpr int kGraceMs = 12000;

static std::string recent_json_path()
{
    return (fs::path(Slic3r::data_dir()) / "bgslice_recent.json").string();
}

// wxTaskBarIcon subclass that rebuilds its menu on demand from the agent's state.
class TrayAgentIcon : public wxTaskBarIcon
{
public:
    explicit TrayAgentIcon(BgTrayAgent* a) : m_agent(a) {}
    wxMenu* CreatePopupMenu() override;
private:
    // Append one recent job as an expandable submenu (source -> outputs -> reveal).
    void append_job(wxMenu* menu, const RecentSliceEntry& e);
    BgTrayAgent* m_agent;
};

// Newest this many recent jobs are shown inline; the rest spill into "More recent".
static constexpr std::size_t kInlineRecent = 10;

void TrayAgentIcon::append_job(wxMenu* menu, const RecentSliceEntry& e)
{
    const wxString src_name = wxString::FromUTF8(fs::path(e.source).filename().string().c_str());
    wxString label = (e.ok ? wxString("") : wxString::FromUTF8("\xE2\x9C\x97 "))   // U+2717 ballot X
                   + src_name;
    if (!e.when.empty())
        label += "  (" + wxString::FromUTF8(e.when.c_str()) + (e.ok ? ")" : wxString::FromUTF8(" \xE2\x80\x94 failed)"));

    wxMenu* job = new wxMenu();
    const std::string source = e.source;
    append_menu_item(job, wxID_ANY, _L("Open source") + ": " + src_name, "",
        [this, source](wxCommandEvent&) { m_agent->open_path(source); }, "", this);
    for (const std::string& out : e.outputs) {
        const wxString out_name = wxString::FromUTF8(fs::path(out).filename().string().c_str());
        const std::string outp = out;
        append_menu_item(job, wxID_ANY, _L("Open") + ": " + out_name, "",
            [this, outp](wxCommandEvent&) { m_agent->open_path(outp); }, "", this);
    }
    if (!e.outputs.empty() || !e.source.empty()) {
        const std::string reveal = e.outputs.empty() ? e.source : e.outputs.front();
        append_menu_item(job, wxID_ANY, _L("Reveal output folder"), "",
            [this, reveal](wxCommandEvent&) { m_agent->reveal_path(reveal); }, "", this);
    }
    append_submenu(menu, job, wxID_ANY, label, "");
}

wxMenu* TrayAgentIcon::CreatePopupMenu()
{
    wxMenu* menu = new wxMenu();
    append_menu_item(menu, wxID_ANY, _L("Show CrashSlicer"), "",
        [this](wxCommandEvent&) { m_agent->show_main_window(); }, "", this);
    append_menu_item(menu, wxID_ANY, _L("Slice a file in background…"), "",
        [this](wxCommandEvent&) { m_agent->slice_a_file(); }, "", this);

    // Recent slices: newest kInlineRecent inline, the rest under "More recent".
    std::vector<RecentSliceEntry> entries = load_recent(recent_json_path());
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
            append_submenu(menu, more, wxID_ANY, _L("More recent"), "");
        }
    }

    menu->AppendSeparator();
    append_menu_item(menu, wxID_ANY, _L("Preferences…"), "",
        [](wxCommandEvent&) { GUI::wxGetApp().open_preferences(); }, "", this);
    append_menu_item(menu, wxID_ANY, _L("Quit CrashSlicer"), "",
        [this](wxCommandEvent&) { m_agent->quit_app(); }, "", this);
    return menu;
}

BgTrayAgent::BgTrayAgent()
{
    // CrashSlicer-branded tray icon. The .ico carries multiple sizes (incl. 16/24px),
    // so Windows renders the notification-area icon crisply without scaling a PNG.
    m_img = wxIcon(wxString::FromUTF8(Slic3r::var("CrashSlicer.ico").c_str()), wxBITMAP_TYPE_ICO);

    m_icon  = new TrayAgentIcon(this);
    m_grace = new wxTimer();
    m_grace->SetOwner(m_icon);
    m_icon->Bind(wxEVT_TIMER, &BgTrayAgent::on_grace_timeout, this);
    m_icon->Bind(wxEVT_TASKBAR_LEFT_DCLICK, [this](wxTaskBarIconEvent&) { show_main_window(); });
#ifdef __WXMSW__
    m_icon->Bind(wxEVT_TASKBAR_BALLOON_CLICK, [this](wxTaskBarIconEvent&) {
        if (!m_last_reveal.empty()) reveal_path(m_last_reveal);
    });
#endif

    refresh_from_config();
}

BgTrayAgent::~BgTrayAgent()
{
    if (m_grace) { m_grace->Stop(); delete m_grace; m_grace = nullptr; }
    if (m_icon)  { m_icon->RemoveIcon(); m_icon->Destroy(); m_icon = nullptr; }
}

void BgTrayAgent::refresh_from_config()
{
    // AppConfig::get(key) returns a string (there is no int overload); parse it.
    int index = 0;
    if (GUI::wxGetApp().app_config) {
        const std::string v = GUI::wxGetApp().app_config->get("bgslice_tray_icon");
        if (!v.empty()) {
            try { index = std::stoi(v); } catch (...) { index = 0; }
        }
    }
    m_mode = tray_mode_from_index(index);
    apply_visibility();
}

void BgTrayAgent::apply_visibility()
{
    if (m_icon == nullptr)
        return;
    const bool want = tray_should_be_visible(m_mode, m_slicing);
    if (want) {
        if (m_img.IsOk())
            m_icon->SetIcon(m_img, m_slicing ? _L("CrashSlicer — slicing in background…")
                                             : _L("CrashSlicer — background slicing available"));
    } else if (m_icon->IsIconInstalled()) {
        m_icon->RemoveIcon();
    }
}

void BgTrayAgent::set_tooltip(const wxString& text)
{
    if (m_icon && m_icon->IsIconInstalled() && m_img.IsOk())
        m_icon->SetIcon(m_img, text);
}

void BgTrayAgent::on_slice_started(const std::string& source_name)
{
    m_slicing = true;
    if (m_grace) m_grace->Stop();
    apply_visibility();   // reveals the icon in OnlyWhileSlicing; stays hidden in Never
    set_tooltip(wxString::Format(_L("Slicing %s…"), wxString::FromUTF8(source_name.c_str())));
}

void BgTrayAgent::on_slice_finished(const SliceResult& r)
{
    m_slicing = false;
    m_last_reveal = r.reveal_path;

    apply_visibility();   // reverts tooltip (Always) or keeps icon up briefly (OnlyWhileSlicing)
    set_tooltip(r.ok ? _L("CrashSlicer — slice complete") : _L("CrashSlicer — slice failed"));

#ifdef __WXMSW__
    if (m_icon && m_icon->IsIconInstalled())
        m_icon->ShowBalloon(
            r.ok ? _L("Background slice complete") : _L("Background slice failed"),
            wxString::FromUTF8(r.source_name.c_str()),
            kGraceMs,
            r.ok ? wxICON_INFORMATION : wxICON_ERROR);
#endif

    // In OnlyWhileSlicing mode, retire the icon after a grace period.
    if (m_mode == TrayIconMode::OnlyWhileSlicing && m_grace)
        m_grace->Start(kGraceMs, wxTIMER_ONE_SHOT);
}

void BgTrayAgent::on_grace_timeout(wxTimerEvent&)
{
    apply_visibility();
}

void BgTrayAgent::show_main_window()
{
    wxWindow* top = GUI::wxGetApp().GetTopWindow();
    if (top == nullptr)
        return;
    top->Show();
    if (wxTopLevelWindow* tlw = dynamic_cast<wxTopLevelWindow*>(top))
        tlw->Iconize(false);
    top->Raise();
    top->SetFocus();
}

void BgTrayAgent::quit_app()
{
    if (MainFrame* mf = GUI::wxGetApp().mainframe)
        mf->quit_from_tray();
}

void BgTrayAgent::slice_a_file()
{
    wxFileDialog dlg(nullptr, _L("Choose a model to slice in the background"), "", "",
                     "Models (*.stl;*.3mf)|*.stl;*.3mf|All files|*.*",
                     wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dlg.ShowModal() != wxID_OK)
        return;
    run_warm(&GUI::wxGetApp(), dlg.GetPath().ToUTF8().data());
}

void BgTrayAgent::open_path(const std::string& p)
{
    if (!p.empty() && fs::exists(p))
        wxLaunchDefaultApplication(wxString::FromUTF8(p.c_str()));
}

void BgTrayAgent::reveal_path(const std::string& p)
{
    if (!p.empty())
        desktop_open_any_folder(p);
}

}}} // namespace Slic3r::GUI::BackgroundSlice
