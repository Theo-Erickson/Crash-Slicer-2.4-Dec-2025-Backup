#include "BgPresetExport.hpp"

#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"

#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

static bool save_one(const PresetCollection& coll, const std::string& name,
                     const std::string& out_path, std::string& err)
{
    const Preset* preset = coll.find_preset(name);
    if (preset == nullptr) {
        err = "preset not found: " + name;
        return false;
    }
    try {
        // save_to_json is const on DynamicPrintConfig.
        preset->config.save_to_json(out_path, preset->name, std::string("User"),
                                    std::string(SLIC3R_VERSION));
    } catch (const std::exception& e) {
        err = e.what();
        return false;
    }
    return true;
}

ExportedPresetJsons export_presets_for_slice(PresetBundle& bundle,
                                             const std::string& printer_preset_name,
                                             const std::string& process_preset_name,
                                             const std::string& filament_preset_name)
{
    namespace fs = boost::filesystem;
    ExportedPresetJsons r;

    boost::system::error_code ec;
    fs::path dir = fs::temp_directory_path(ec) / fs::unique_path("orca-bgslice-%%%%%%%%");
    fs::create_directories(dir, ec);
    if (ec) {
        r.error = "cannot create temp directory";
        return r;
    }
    r.temp_dir      = dir.string();
    r.machine_json  = (dir / "machine.json").string();
    r.process_json  = (dir / "process.json").string();
    r.filament_json = (dir / "filament.json").string();

    if (!save_one(bundle.printers,  printer_preset_name,  r.machine_json,  r.error)) return r;
    if (!save_one(bundle.prints,    process_preset_name,  r.process_json,  r.error)) return r;
    if (!save_one(bundle.filaments, filament_preset_name, r.filament_json, r.error)) return r;

    r.ok = true;
    return r;
}

}}} // namespace Slic3r::GUI::BackgroundSlice
