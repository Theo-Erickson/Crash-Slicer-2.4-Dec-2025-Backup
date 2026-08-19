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

    // wx here has no wxExecute(wxArrayString) overload, so build a null-terminated
    // wide argv (const wchar_t* const*) — this also handles Unicode paths cleanly.
    std::vector<std::wstring> wide_args;
    wide_args.reserve(args.size());
    for (const std::string& a : args)
        wide_args.push_back(boost::nowide::widen(a));
    std::vector<const wchar_t*> argv;
    argv.reserve(wide_args.size() + 1);
    for (const std::wstring& w : wide_args)
        argv.push_back(w.c_str());
    argv.push_back(nullptr);

    // 4. Run the headless slice child, blocking (wxExecute pumps events on MSW).
    long code = -1;
    {
        wxBusyInfo   busy(_L("Slicing in background…"));
        wxBusyCursor cursor;
        code = wxExecute(argv.data(), wxEXEC_SYNC);
    }

    // 5. Clean up temp presets.
    boost::system::error_code ec;
    fs::remove_all(ex.temp_dir, ec);

    // 6. Rename the per-plate g-code to <model>.gcode and report.
    if (code == 0) {
        const fs::path plate1 = fs::path(paths.output_dir) / "plate_1.gcode";
        if (fs::exists(plate1, ec)) {
            fs::remove(paths.gcode, ec);
            fs::rename(plate1, paths.gcode, ec);
        }
        wxMessageBox(wxString::Format(_L("Sliced %s\n\nWrote:\n%s\n%s"),
                                      wxString::FromUTF8(fs::path(target_file).filename().string().c_str()),
                                      wxString::FromUTF8(paths.gcode.c_str()),
                                      wxString::FromUTF8(paths.threemf.c_str())),
                     _L("Background Slice"), wxICON_INFORMATION);
    } else {
        wxMessageBox(wxString::Format(_L("Background slice failed (exit code %ld)."), code),
                     _L("Background Slice"), wxICON_ERROR);
    }
}

}}} // namespace Slic3r::GUI::BackgroundSlice
