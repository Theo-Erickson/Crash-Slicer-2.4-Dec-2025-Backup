#include "BgPresetExport.hpp"

#include "libslic3r/Preset.hpp"
#include "libslic3r/PresetBundle.hpp"

#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>
#include <boost/nowide/fstream.hpp>
#include <nlohmann/json.hpp>

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// `type` must be "machine", "process" or "filament": the CLI's --load-settings
// loader (load_config_file) requires that header field or it rejects the file
// with CLI_CONFIG_FILE_ERROR. ConfigBase::save_to_json does NOT write it, so we
// inject it into the exported JSON afterwards.
static bool save_one(const PresetCollection& coll, const std::string& name,
                     const std::string& type, const std::string& out_path, std::string& err)
{
    const Preset* preset = coll.find_preset(name);
    if (preset == nullptr) {
        err = "preset not found: " + name;
        return false;
    }
    try {
        // The "from" header decides how the CLI derives the preset's system name for
        // its printer/process compatibility check: "system" -> the preset name (matches
        // compatible_printers), otherwise -> the (here empty) "inherits" value, which
        // makes a system preset look incompatible (CLI_PROCESS_NOT_COMPATIBLE / -17).
        // Export a system preset as "system" so the check passes.
        const std::string from = preset->is_system ? std::string("system") : std::string("User");
        // save_to_json is const on DynamicPrintConfig.
        preset->config.save_to_json(out_path, preset->name, from,
                                    std::string(SLIC3R_VERSION));
        // Inject the required "type" header that save_to_json omits.
        nlohmann::json j;
        {
            boost::nowide::ifstream in(out_path);
            in >> j;
        }
        j["type"] = type;
        {
            boost::nowide::ofstream out(out_path, std::ios::out | std::ios::trunc);
            out << j.dump(1, '\t') << std::endl;
        }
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

    if (!save_one(bundle.printers,  printer_preset_name,  "machine",  r.machine_json,  r.error)) return r;
    if (!save_one(bundle.prints,    process_preset_name,  "process",  r.process_json,  r.error)) return r;
    if (!save_one(bundle.filaments, filament_preset_name, "filament", r.filament_json, r.error)) return r;

    r.ok = true;
    return r;
}

}}} // namespace Slic3r::GUI::BackgroundSlice
