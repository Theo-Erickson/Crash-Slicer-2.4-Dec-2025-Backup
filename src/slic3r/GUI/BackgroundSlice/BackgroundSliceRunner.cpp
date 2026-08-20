#include "BackgroundSliceRunner.hpp"

#include "BgQuickPicker.hpp"
#include "BgPresetExport.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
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
#include <wx/arrstr.h>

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

void run(GUI_App* app, const std::string& target_file)
{
    if (app == nullptr || app->preset_bundle == nullptr)
        return;
    PresetBundle& bundle = *app->preset_bundle;

    // 1. Pick printer / process / filament.
    BgQuickPicker dlg(nullptr, bundle);
    if (dlg.ShowModal() != wxID_OK)
        return;

    // 2. Export the picked presets to temp JSON for the CLI.
    ExportedPresetJsons ex = export_presets_for_slice(
        bundle, dlg.printer_name(), dlg.process_name(), dlg.filament_name());
    if (!ex.ok) {
        wxMessageBox(wxString::FromUTF8(("Could not prepare presets: " + ex.error).c_str()),
                     _L("Background Slice"), wxICON_ERROR);
        return;
    }

    // 3. Resolve sibling output paths and build the child command line.
    Slic3r::BackgroundSlice::OutputPaths paths =
        Slic3r::BackgroundSlice::resolve_output_paths(target_file);

    Slic3r::BackgroundSlice::JobArgsInput in;
    in.exe_path        = current_exe_path();
    in.source_path     = target_file;
    in.machine_json    = ex.machine_json;
    in.process_json    = ex.process_json;
    in.filament_json   = ex.filament_json;
    in.output_dir      = paths.output_dir;
    in.export_3mf_name = fs::path(paths.threemf).filename().string();
    const std::vector<std::string> args = Slic3r::BackgroundSlice::build_slice_args(in);

    // 4. Run the headless slice child and BLOCK until it exits.
    // wxExecute(wxEXEC_SYNC) does not reliably block here: this runs inside
    // GUI_App::on_init_inner, before the main event loop starts, and returns
    // immediately — so the temp presets were being deleted before the child
    // could read them. Use CreateProcess + a message-pumping wait, which truly
    // waits for the child while keeping the busy indicator responsive.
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

        BOOST_LOG_TRIVIAL(info) << "[bgslice] exe=" << in.exe_path
                                << " temp=" << ex.temp_dir
                                << " cmdline=" << boost::nowide::narrow(cmdline);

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

    // 5. Clean up temp presets.
    boost::system::error_code ec;
    fs::remove_all(ex.temp_dir, ec);

    // 6. Rename the per-plate g-code(s) to reflect the model name, then report.
    //    The child writes plate_1.gcode, plate_2.gcode, ... A single plate becomes
    //    <model>.gcode; multiple plates become <model>_plate_N.gcode.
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

}}} // namespace Slic3r::GUI::BackgroundSlice
