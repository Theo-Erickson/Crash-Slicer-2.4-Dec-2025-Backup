#pragma once
#include <string>
#include <vector>

namespace Slic3r { class PresetBundle; }

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// One cached preset: its display name and the CLI-loadable JSON file that holds
// its resolved config (path is relative to the cache directory).
struct CachedPresetItem {
    std::string name;
    std::string file;
};

struct CachedCategory {
    std::string                  selected;   // name of the active preset
    std::vector<CachedPresetItem> items;     // visible presets
};

// The background-slice preset cache: enough to populate the quick-picker and
// feed the child `--slice` its --load-settings JSONs, without a PresetBundle.
struct PresetCache {
    bool           ok = false;   // true only if all three categories have items
    std::string    dir;          // cache directory (absolute)
    CachedCategory printer;
    CachedCategory process;
    CachedCategory filament;
};

// Writes the cache (index.json + one JSON per visible preset) from a loaded
// bundle so future background slices skip the full preset load. Best-effort:
// failures are logged, not thrown.
void write_preset_cache(Slic3r::PresetBundle& bundle, const std::string& cache_dir);

// Reads the cache index. Returns ok=false if it is missing or invalid.
PresetCache read_preset_cache(const std::string& cache_dir);

// Absolute path of the JSON file for `name` in a cached category, or "" if not
// found.
std::string cached_json_path(const PresetCache& cache, const CachedCategory& cat,
                             const std::string& name);

}}} // namespace Slic3r::GUI::BackgroundSlice
