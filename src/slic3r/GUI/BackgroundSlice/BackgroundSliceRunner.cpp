#include "BackgroundSliceRunner.hpp"

#include "BgQuickPicker.hpp"
#include "BgPresetExport.hpp"
#include "BgPresetCache.hpp"
#include "BgTrayHost.hpp"
#include "BgTrayAgent.hpp"
#include "slic3r/GUI/MainFrame.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/NotificationManager.hpp"
#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/BackgroundSlice/BgSlicePaths.hpp"
#include "libslic3r/BackgroundSlice/BgSliceArgs.hpp"
#include "libslic3r/BackgroundSlice/RecentSlices.hpp"
#include "libslic3r/Utils.hpp"       // Slic3r::data_dir

#include <vector>
#include <utility>
#include <ctime>
#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>
#include <boost/nowide/convert.hpp>
#include <boost/log/trivial.hpp>

#include <wx/utils.h>
#include <wx/process.h>
#include <wx/msgdlg.h>
#include <wx/string.h>

#ifdef _WIN32
#include <windows.h>
#endif

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

namespace fs = boost::filesystem;

static std::string current_exe_path()
{
#ifdef _WIN32
    wchar_t buf[MAX_PATH] = {};
    ::GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return boost::nowide::narrow(buf);
#else
    return std::string("orca-slicer");
#endif
}

// Build a picker model (visible preset names + selected) from a live bundle.
static PickerModel model_from_bundle(PresetBundle& bundle)
{
    PickerModel m;
    auto fill = [](const PresetCollection& coll, std::vector<std::string>& names, std::string& sel) {
        sel = coll.get_selected_preset_name();
        for (const Preset& p : coll.get_presets())
            if (p.is_visible)
                names.push_back(p.name);
    };
    fill(bundle.printers,  m.printers,  m.selected_printer);
    fill(bundle.prints,    m.processes, m.selected_process);
    fill(bundle.filaments, m.filaments, m.selected_filament);
    return m;
}

static PickerModel model_from_cache(const PresetCache& c)
{
    PickerModel m;
    for (const CachedPresetItem& it : c.printer.items)  m.printers.push_back(it.name);
    for (const CachedPresetItem& it : c.process.items)  m.processes.push_back(it.name);
    for (const CachedPresetItem& it : c.filament.items) m.filaments.push_back(it.name);
    m.selected_printer  = c.printer.selected;
    m.selected_process  = c.process.selected;
    m.selected_filament = c.filament.selected;
    return m;
}

// Rename the per-plate g-code(s) to reflect the model name and build a result to
// surface to the user. The child writes plate_1.gcode, plate_2.gcode, ...; a single
// plate becomes <model>.gcode, multiple plates become <model>_plate_N.gcode.
static SliceResult finalize_outputs(const std::string& target_file, long code)
{
    SliceResult r;
    r.code        = code;
    r.source_name = fs::path(target_file).filename().string();
    r.source      = target_file;

    if (code != 0) {
        r.ok      = false;
        r.message = "Background slice failed (exit code " + std::to_string(code) + ").";
        return r;
    }

    Slic3r::BackgroundSlice::OutputPaths paths =
        Slic3r::BackgroundSlice::resolve_output_paths(target_file);

    boost::system::error_code ec;
    const fs::path    out_dir(paths.output_dir);
    const std::string stem = fs::path(paths.gcode).stem().string();

    std::vector<std::pair<int, fs::path>> plates;
    for (int n = 1; ; ++n) {
        const fs::path p = out_dir / ("plate_" + std::to_string(n) + ".gcode");
        if (!fs::exists(p, ec))
            break;
        plates.emplace_back(n, p);
    }

    std::vector<std::string> written;
    if (plates.size() == 1) {
        fs::remove(paths.gcode, ec);
        fs::rename(plates.front().second, paths.gcode, ec);
        written.push_back(paths.gcode);
    } else {
        for (const auto& pr : plates) {
            const fs::path dest = out_dir / (stem + "_plate_" + std::to_string(pr.first) + ".gcode");
            fs::remove(dest, ec);
            fs::rename(pr.second, dest, ec);
            written.push_back(dest.string());
        }
    }

    r.ok          = true;
    r.reveal_path = written.empty() ? paths.threemf : written.front();
    r.outputs.clear();
    if (fs::exists(paths.threemf, ec))
        r.outputs.push_back(paths.threemf);
    for (const std::string& w : written)
        r.outputs.push_back(w);
    std::string files_msg = paths.threemf;
    for (const std::string& w : written)
        files_msg += "\n" + w;
    r.message = files_msg;
    return r;
}

// Human-readable local clock time, e.g. "2:14 PM". Falls back to empty on failure.
static std::string local_clock_string()
{
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32] = {};
    if (std::strftime(buf, sizeof(buf), "%I:%M %p", &tm) == 0)
        return std::string();
    // Trim a leading zero ("02:14 PM" -> "2:14 PM").
    std::string s(buf);
    if (s.size() > 1 && s[0] == '0')
        s.erase(s.begin());
    return s;
}

// Append one finished slice to the shared recent-slices store in the data dir. Called
// from every completion path (cold, warm, launch-failure) so all are recorded.
static void record_slice(const SliceResult& r)
{
    Slic3r::BackgroundSlice::RecentSliceEntry e;
    e.when      = local_clock_string();
    e.source    = r.source;
    e.outputs   = r.outputs;
    e.ok        = r.ok;
    e.exit_code = r.code;
    const std::string path =
        (fs::path(Slic3r::data_dir()) / "bgslice_recent.json").string();
    Slic3r::BackgroundSlice::append_recent(path, e, 30);   // enough for the "More recent" overflow
}

namespace {
// wxProcess whose OnTerminate finalizes the outputs, cleans up any temp presets,
// and hands the result to the caller's callback. Self-deletes when done.
class AsyncSliceProcess : public wxProcess
{
public:
    AsyncSliceProcess(SliceJob job, std::function<void(const SliceResult&)> cb)
        : wxProcess(nullptr), m_job(std::move(job)), m_cb(std::move(cb)) {}

    void OnTerminate(int /*pid*/, int status) override
    {
        BOOST_LOG_TRIVIAL(info) << "[bgslice] child exit code=" << status;
        SliceResult res = finalize_outputs(m_job.target_file, static_cast<long>(status));
        cleanup_temp();
        record_slice(res);
        if (m_cb) m_cb(res);
        delete this;
    }

    // Called when the process could not be launched at all.
    void fail(const std::string& msg)
    {
        SliceResult res;
        res.ok          = false;
        res.code        = -1;
        res.source_name = fs::path(m_job.target_file).filename().string();
        res.source      = m_job.target_file;
        res.message     = msg;
        cleanup_temp();
        record_slice(res);
        if (m_cb) m_cb(res);
        delete this;
    }

private:
    void cleanup_temp()
    {
        if (!m_job.temp_dir.empty()) {
            boost::system::error_code ec;
            fs::remove_all(m_job.temp_dir, ec);
        }
    }

    SliceJob                                 m_job;
    std::function<void(const SliceResult&)>  m_cb;
};
} // namespace

void spawn_slice_async(const SliceJob& job, std::function<void(const SliceResult&)> on_done)
{
    Slic3r::BackgroundSlice::OutputPaths paths =
        Slic3r::BackgroundSlice::resolve_output_paths(job.target_file);

    // Outputs are grouped in a per-file folder; create it and drop a copy of the
    // original source alongside the g-code and sliced 3mf the child will write.
    {
        boost::system::error_code ec;
        fs::create_directories(paths.output_dir, ec);
        fs::copy_file(job.target_file, paths.source_copy,
                      fs::copy_options::overwrite_existing, ec);
        if (ec)
            BOOST_LOG_TRIVIAL(warning) << "[bgslice] could not copy source into output folder: " << ec.message();
    }

    Slic3r::BackgroundSlice::JobArgsInput in;
    in.exe_path        = current_exe_path();
    in.source_path     = job.target_file;
    in.machine_json    = job.machine_json;
    in.process_json    = job.process_json;
    in.filament_json   = job.filament_json;
    in.output_dir      = paths.output_dir;
    in.export_3mf_name = fs::path(paths.threemf).filename().string();
    const std::vector<std::string> args = Slic3r::BackgroundSlice::build_slice_args(in);

    // Quote each argument (args[0] is the exe). A ';'-joined --load-settings value
    // is a single argument, so one pair of quotes around it is correct.
    wxString cmd;
    for (const std::string& a : args) {
        if (!cmd.empty())
            cmd += ' ';
        cmd += '"';
        cmd += wxString::FromUTF8(a.c_str());
        cmd += '"';
    }
    BOOST_LOG_TRIVIAL(info) << "[bgslice] async cmdline=" << cmd.ToUTF8();

    auto* proc = new AsyncSliceProcess(job, std::move(on_done));
    const long pid = wxExecute(cmd, wxEXEC_ASYNC | wxEXEC_HIDE_CONSOLE, proc);
    if (pid <= 0) {
        BOOST_LOG_TRIVIAL(error) << "[bgslice] wxExecute async failed for cmdline=" << cmd.ToUTF8();
        proc->fail("Failed to launch the slicer process.");
    }
}

// Show the quick-picker from a live bundle and export the picked presets to temp
// JSONs. Returns false if the user cancels or export fails (with a message shown).
static bool resolve_job_from_bundle(GUI_App* app, const std::string& target_file, SliceJob& job)
{
    if (app == nullptr || app->preset_bundle == nullptr)
        return false;
    PresetBundle& bundle = *app->preset_bundle;

    BgQuickPicker dlg(nullptr, model_from_bundle(bundle));
    if (dlg.ShowModal() != wxID_OK)
        return false;

    ExportedPresetJsons ex = export_presets_for_slice(
        bundle, dlg.printer_name(), dlg.process_name(), dlg.filament_name());
    if (!ex.ok) {
        wxMessageBox(wxString::FromUTF8(("Could not prepare presets: " + ex.error).c_str()),
                     _L("Background Slice"), wxICON_ERROR);
        return false;
    }

    job.target_file   = target_file;
    job.machine_json  = ex.machine_json;
    job.process_json  = ex.process_json;
    job.filament_json = ex.filament_json;
    job.temp_dir      = ex.temp_dir;
    return true;
}

// Show the quick-picker from the on-disk cache and resolve the picked presets to
// their cached JSON paths. Returns false if the cache is unusable or the user cancels.
static bool resolve_job_from_cache(const std::string& cache_dir, const std::string& target_file, SliceJob& job)
{
    BOOST_LOG_TRIVIAL(info) << "[bgslice] cold-cache: reading preset cache from " << cache_dir;
    PresetCache cache = read_preset_cache(cache_dir);
    if (!cache.ok) {
        wxMessageBox(_L("The background-slice preset cache is missing or invalid.\n"
                        "Open CrashSlicer once to rebuild it, then try again."),
                     _L("Background Slice"), wxICON_ERROR);
        return false;
    }
    BOOST_LOG_TRIVIAL(info) << "[bgslice] cold-cache: cache read ("
        << cache.printer.items.size() << " printers / " << cache.process.items.size()
        << " processes / " << cache.filament.items.size() << " filaments), building picker";

    BgQuickPicker dlg(nullptr, model_from_cache(cache));
    BOOST_LOG_TRIVIAL(info) << "[bgslice] cold-cache: showing picker (this line = picker on screen)";
    const int rc = dlg.ShowModal();
    BOOST_LOG_TRIVIAL(info) << "[bgslice] cold-cache: picker closed rc=" << rc
        << (rc == wxID_OK ? " (Slice)" : " (Cancel/close)");
    if (rc != wxID_OK)
        return false;

    const std::string mj = cached_json_path(cache, cache.printer,  dlg.printer_name());
    const std::string pj = cached_json_path(cache, cache.process,  dlg.process_name());
    const std::string fj = cached_json_path(cache, cache.filament, dlg.filament_name());
    if (mj.empty() || pj.empty() || fj.empty()) {
        wxMessageBox(_L("A selected preset was not found in the cache."),
                     _L("Background Slice"), wxICON_ERROR);
        return false;
    }

    job.target_file   = target_file;
    job.machine_json  = mj;
    job.process_json  = pj;
    job.filament_json = fj;
    job.temp_dir.clear();   // cached JSONs are persistent; nothing to delete
    return true;
}

void run_cold(GUI_App* app, const std::string& target_file)
{
    SliceJob job;
    if (resolve_job_from_bundle(app, target_file, job))
        run_tray_session(job);
}

void run_cold_from_cache(GUI_App* app, const std::string& target_file, const std::string& cache_dir)
{
    (void)app;
    SliceJob job;
    if (resolve_job_from_cache(cache_dir, target_file, job))
        run_tray_session(job);
}

void run_warm(GUI_App* app, const std::string& target_file)
{
    SliceJob job;
    if (!resolve_job_from_bundle(app, target_file, job))
        return;

    const std::string source_name = fs::path(target_file).filename().string();

    auto agent = [app]() -> BgTrayAgent* {
        MainFrame* mf = app ? app->mainframe : nullptr;
        return mf ? mf->bg_tray_agent() : nullptr;
    };

    if (BgTrayAgent* a = agent())
        a->on_slice_started(source_name);

    spawn_slice_async(job, [app, agent](const SliceResult& r) {
        if (BgTrayAgent* a = agent())
            a->on_slice_finished(r);

        // Keep the in-app notification too (useful when focused, and the sole
        // feedback when the tray mode is "Never").
        Plater* plater = app ? app->plater() : nullptr;
        if (plater == nullptr)
            return;
        NotificationManager* nm = plater->get_notification_manager();
        if (nm == nullptr)
            return;
        nm->push_notification(r.ok
            ? ("Background slice complete: " + r.source_name)
            : ("Background slice failed: " + r.source_name));
    });
}

}}} // namespace Slic3r::GUI::BackgroundSlice
