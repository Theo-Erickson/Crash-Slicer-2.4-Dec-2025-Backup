#pragma once
#include <string>
#include <vector>
#include <functional>

namespace Slic3r { namespace GUI { class GUI_App; } }

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

// A resolved, ready-to-run background slice: CLI-ready preset JSON paths, the
// source model, and an optional temp dir to delete once the child exits.
struct SliceJob {
    std::string target_file;
    std::string machine_json;
    std::string process_json;
    std::string filament_json;
    std::string temp_dir;   // empty for the cache path (nothing to clean up)
};

// Outcome of one slice, ready to surface to the user.
struct SliceResult {
    bool        ok = false;
    long        code = -1;
    std::string source_name;   // e.g. "cube.3mf"
    std::string message;       // multi-line summary of outputs, or the error text
    std::string reveal_path;   // a file to select in Explorer (empty on failure)
    std::string source;        // full path to the source model
    std::vector<std::string> outputs;   // full paths of produced files (g-code(s) + sliced 3mf)
};

// Cold-start entries (no main loop / no MainFrame yet). Each shows the quick-picker,
// then hands the job to a notification-area (tray) host that slices asynchronously
// and pumps its own event loop until the session ends. Returns after the session.
void run_cold(GUI_App* app, const std::string& target_file);
void run_cold_from_cache(GUI_App* app, const std::string& target_file, const std::string& cache_dir);

// Warm entry (main loop running, invoked from the already-open instance). Shows the
// picker, slices asynchronously without blocking the UI, and reports via an in-app
// notification. Non-blocking.
void run_warm(GUI_App* app, const std::string& target_file);

// Spawn the headless `--slice` child for `job` asynchronously. When it exits,
// finalize the outputs (rename plate g-code(s), delete temp presets) and invoke
// `on_done` on the UI thread with the result. Requires a running event loop.
void spawn_slice_async(const SliceJob& job, std::function<void(const SliceResult&)> on_done);

}}} // namespace Slic3r::GUI::BackgroundSlice
