#pragma once
#include <string>

namespace Slic3r { namespace GUI { class GUI_App; } }

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// Bundle-based flow (fallback when no preset cache exists yet): quick-picker
// from the live PresetBundle -> export temp presets -> spawn `--slice` child ->
// rename plate g-code(s) -> notify. Never creates the main window.
void run(GUI_App* app, const std::string& target_file);

// Cache-based fast path: quick-picker and preset JSONs come from the on-disk
// background-slice cache, so no PresetBundle/plugin/network load is needed.
// `cache_dir` should contain a valid index.json (written by write_preset_cache
// on a normal launch).
void run_from_cache(GUI_App* app, const std::string& target_file, const std::string& cache_dir);

}}} // namespace Slic3r::GUI::BackgroundSlice
