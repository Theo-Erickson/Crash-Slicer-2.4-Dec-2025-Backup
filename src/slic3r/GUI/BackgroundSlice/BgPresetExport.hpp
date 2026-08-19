#pragma once
#include <string>

namespace Slic3r { class PresetBundle; }

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// Result of exporting the three picked presets to temporary JSON files the
// headless `--slice` CLI can load. The caller deletes `temp_dir` when done.
struct ExportedPresetJsons {
    std::string machine_json;
    std::string process_json;
    std::string filament_json;
    std::string temp_dir;
    bool        ok = false;
    std::string error;
};

// Writes the named printer/process/filament presets to temp JSON files via
// Preset::config.save_to_json(). Returns ok=false with `error` set on any
// missing preset or write failure.
ExportedPresetJsons export_presets_for_slice(Slic3r::PresetBundle& bundle,
                                             const std::string& printer_preset_name,
                                             const std::string& process_preset_name,
                                             const std::string& filament_preset_name);

}}} // namespace Slic3r::GUI::BackgroundSlice
