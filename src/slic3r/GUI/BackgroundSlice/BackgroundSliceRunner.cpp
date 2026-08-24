#include "BackgroundSliceRunner.hpp"

#include "BgQuickPicker.hpp"
#include "BgPresetExport.hpp"
#include "BgPresetCache.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/BackgroundSlice/BgSlicePaths.hpp"
#include "libslic3r/BackgroundSlice/BgSliceArgs.hpp"

#include <vector>
#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>
#include <boost/nowide/convert.hpp>
#include <boost/log/trivial.hpp>

#include <wx/utils.h>
#include <wx/msgdlg.h>
#include <wx/busyinfo.h>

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

// Spawn the headless `--slice` child for the given preset JSONs, blocking until
// it exits, then rename the plate g-code(s) and report. Common backend for both
// the bundle and cache flows.
static void execute_slice(const std::string& target_file,
                          const std::string& machine_json,
                          const std::string& process_json,
                          const std::string& filament_json)
{
    Slic3r::BackgroundSlice::OutputPaths paths =
        Slic3r::BackgroundSlice::resolve_output_paths(target_file);

    Slic3r::BackgroundSlice::JobArgsInput in;
    in.exe_path        = current_exe_path();
    in.source_path     = target_file;
    in.machine_json    = machine_json;
    in.process_json    = process_json;
    in.filament_json   = filament_json;
    in.output_dir      = paths.output_dir;
    in.export_3mf_name = fs::path(paths.threemf).filename().string();
    const std::vector<std::string> args = Slic3r::BackgroundSlice::build_slice_args(in);

    // Run the child and BLOCK until it exits. wxExecute(wxEXEC_SYNC) does not
    // reliably block here (this runs during GUI_App::on_init_inner, before the
    // main event loop), so use CreateProcess + a message-pumping wait.
    long code = -1;
    {
        wxBusyInfo   busy(_L("Slicing in background…"));
        wxBusyCursor cursor;
#ifdef _WIN32
        std::wstring cmdline;
        for (const std::string& a : args) {
            if (!cmdline.empty())
                cmdline += L' ';
            cmdline += L'"';
            cmdline += boost::nowide::widen(a);
            cmdline += L'"';
        }
        const std::wstring exe_w = boost::nowide::widen(in.exe_path);
        std::vector<wchar_t> cmd_buf(cmdline.begin(), cmdline.end());
        cmd_buf.push_back(L'\0');

        BOOST_LOG_TRIVIAL(info) << "[bgslice] cmdline=" << boost::nowide::narrow(cmdline);

        STARTUPINFOW si;         ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
        PROCESS_INFORMATION pi;  ZeroMemory(&pi, sizeof(pi));
        if (::CreateProcessW(exe_w.c_str(), cmd_buf.data(), nullptr, nullptr, FALSE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            for (;;) {
                const DWORD wait_res = ::MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT);
                if (wait_res == WAIT_OBJECT_0)
                    break; // child process exited
                MSG msg;
                while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    ::TranslateMessage(&msg);
                    ::DispatchMessageW(&msg);
                }
            }
            DWORD exit_code = 0;
            ::GetExitCodeProcess(pi.hProcess, &exit_code);
            code = static_cast<long>(static_cast<int>(exit_code));
            ::CloseHandle(pi.hProcess);
            ::CloseHandle(pi.hThread);
        } else {
            BOOST_LOG_TRIVIAL(error) << "[bgslice] CreateProcess failed, GetLastError=" << ::GetLastError();
        }
        BOOST_LOG_TRIVIAL(info) << "[bgslice] child exit code=" << code;
#else
        std::vector<std::wstring> wide_args;
        for (const std::string& a : args)
            wide_args.push_back(boost::nowide::widen(a));
        std::vector<const wchar_t*> argv;
        for (const std::wstring& w : wide_args)
            argv.push_back(w.c_str());
        argv.push_back(nullptr);
        code = wxExecute(argv.data(), wxEXEC_SYNC);
#endif
    }

    // Rename the per-plate g-code(s) to reflect the model name, then report.
    // The child writes plate_1.gcode, plate_2.gcode, ... A single plate becomes
    // <model>.gcode; multiple plates become <model>_plate_N.gcode.
    boost::system::error_code ec;
    if (code == 0) {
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

        std::string files_msg = paths.threemf;
        for (const std::string& w : written)
            files_msg += "\n" + w;
        wxMessageBox(wxString::Format(_L("Sliced %s\n\nWrote:\n%s"),
                                      wxString::FromUTF8(fs::path(target_file).filename().string().c_str()),
                                      wxString::FromUTF8(files_msg.c_str())),
                     _L("Background Slice"), wxICON_INFORMATION);
    } else {
        wxMessageBox(wxString::Format(_L("Background slice failed (exit code %ld)."), code),
                     _L("Background Slice"), wxICON_ERROR);
    }
}

void run(GUI_App* app, const std::string& target_file)
{
    if (app == nullptr || app->preset_bundle == nullptr)
        return;
    PresetBundle& bundle = *app->preset_bundle;

    BgQuickPicker dlg(nullptr, model_from_bundle(bundle));
    if (dlg.ShowModal() != wxID_OK)
        return;

    ExportedPresetJsons ex = export_presets_for_slice(
        bundle, dlg.printer_name(), dlg.process_name(), dlg.filament_name());
    if (!ex.ok) {
        wxMessageBox(wxString::FromUTF8(("Could not prepare presets: " + ex.error).c_str()),
                     _L("Background Slice"), wxICON_ERROR);
        return;
    }

    execute_slice(target_file, ex.machine_json, ex.process_json, ex.filament_json);

    boost::system::error_code ec;
    fs::remove_all(ex.temp_dir, ec);
}

void run_from_cache(GUI_App* app, const std::string& target_file, const std::string& cache_dir)
{
    (void)app;
    PresetCache cache = read_preset_cache(cache_dir);
    if (!cache.ok) {
        wxMessageBox(_L("The background-slice preset cache is missing or invalid.\n"
                        "Open OrcaSlicer once to rebuild it, then try again."),
                     _L("Background Slice"), wxICON_ERROR);
        return;
    }

    BgQuickPicker dlg(nullptr, model_from_cache(cache));
    if (dlg.ShowModal() != wxID_OK)
        return;

    const std::string mj = cached_json_path(cache, cache.printer,  dlg.printer_name());
    const std::string pj = cached_json_path(cache, cache.process,  dlg.process_name());
    const std::string fj = cached_json_path(cache, cache.filament, dlg.filament_name());
    if (mj.empty() || pj.empty() || fj.empty()) {
        wxMessageBox(_L("A selected preset was not found in the cache."),
                     _L("Background Slice"), wxICON_ERROR);
        return;
    }

    execute_slice(target_file, mj, pj, fj);
}

}}} // namespace Slic3r::GUI::BackgroundSlice
