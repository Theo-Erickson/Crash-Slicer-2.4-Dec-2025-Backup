# Background Slice via Shell Context Menu — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a Windows Explorer right-click action on `.stl`/`.3mf` files that slices them in the background (quick preset picker → detached headless slice → tray icon progress → toast + `.gcode`/`.3mf` output), without opening the full OrcaSlicer window.

**Architecture:** A **tray-host** GUI process owns a job queue, a quick-picker dialog, and a `wxTaskBarIcon`. Each job exports the picked presets to temp JSON, then spawns a **detached `orca-slicer.exe --slice` child process** (full isolation from any open session) via `wxProcess`. Completion/failure is read from the child's **exit code** (`cli_errors`); stats come from a `result.json` that we widen to be cross-platform. The right-click verb launches `orca-slicer.exe --background-slice "<path>"`, which routes through the existing single-instance IPC (`InstanceCheck`) to a running host, or cold-starts one minimized to tray.

**Tech Stack:** C++17, wxWidgets (`wxProcess`, `wxTaskBarIcon`, `wxDialog`), libslic3r (`DynamicPrintConfig`, `PresetBundle`), nlohmann `json`, Windows registry (HKCU), NSIS installer. Tests via Catch2 in `tests/libslic3r`.

**Spec:** `docs/superpowers/specs/2026-08-07-background-slice-context-menu-design.md`

---

## Decomposition & File Structure

Pure, wx-free logic lives in **libslic3r** so it is unit-testable via the existing `tests/libslic3r` target. All wx/OS glue lives under **`src/slic3r/GUI/BackgroundSlice/`**.

| File | Responsibility | Testable |
|------|----------------|----------|
| `src/libslic3r/BackgroundSlice/BgSlicePaths.{hpp,cpp}` | Resolve source path → output `.3mf`/`.gcode` paths (collision guard) | Unit |
| `src/libslic3r/BackgroundSlice/BgSliceArgs.{hpp,cpp}` | Build the child CLI argument vector from a job spec | Unit |
| `src/libslic3r/BackgroundSlice/BgGcodeStats.{hpp,cpp}` | Parse weight/time from g-code comments (replaces `result.json`) | Unit |
| `src/slic3r/GUI/BackgroundSlice/BgPresetExport.{hpp,cpp}` | Export picked presets to temp JSON files | Manual |
| `src/slic3r/GUI/BackgroundSlice/BgSliceQueue.{hpp,cpp}` | Job state machine + concurrency cap (uses an injected runner) | Unit (fake runner) |
| `src/slic3r/GUI/BackgroundSlice/BgChildRunner.{hpp,cpp}` | Spawn/monitor child via `wxProcess`; emit exit code | Manual |
| `src/slic3r/GUI/BackgroundSlice/BgQuickPicker.{hpp,cpp}` | Printer/process/filament picker dialog | Manual |
| `src/slic3r/GUI/BackgroundSlice/BgTrayIcon.{hpp,cpp}` | `wxTaskBarIcon` subclass: state, menu, toasts | Manual |
| `src/slic3r/GUI/BackgroundSlice/BackgroundSliceManager.{hpp,cpp}` | Ties queue + runner + tray + picker together; the host brain | Manual |
| `src/slic3r/GUI/BackgroundSlice/BgShellIntegration.{hpp,cpp}` | Register/unregister HKCU context-menu verb | Manual (registry read-back) |
| `src/slic3r/GUI/GUI_Init.cpp`, `src/OrcaSlicer.cpp` | Parse `--background-slice`; route via IPC; cold-start to tray | Manual |
| `src/slic3r/GUI/Preferences.cpp` | Toggles: enable integration, remember presets, concurrency, keep-resident | Manual |
| `tests/libslic3r/test_background_slice.cpp` | Unit tests for the three pure modules + queue | — |
| NSIS script under `scripts/` / installer config | Register verb at install; unregister at uninstall | Manual |

---

## Phase A — Verify the CLI, then build the pure helpers

### Task 1: Spike — determine the CLI output surface  ✅ DONE (2026-08-11)

**Goal:** Find out whether `--slice` writes a standalone `.gcode` to `--outputdir`, or only a sliced `.3mf` with the g-code embedded. This decides whether Task 6 (g-code extraction) is needed.

**FINDINGS (verified against `O:/build/src/Release/orca-slicer.exe` slicing `resources/calib/pressure_advance/pa_pattern.3mf`):**

1. **A standalone per-plate g-code IS written to `--outputdir`**, named `plate_1.gcode` (and `plate_N.gcode` for further plates). → **Task 6 (extract g-code from the 3mf) is DROPPED.** The runner just renames/moves `plate_1.gcode` → the desired `foo.gcode`.
2. **`--export-3mf <name>` is resolved RELATIVE to `--outputdir`.** Passing an absolute path double-prepends the outputdir (`C:/spk/C:/spk/out.3mf failed`). → the arg builder must pass a **relative filename** for `--export-3mf`, with `--outputdir` = the source folder.
3. **The sliced `.3mf` embeds `Metadata/plate_1.gcode` + `Metadata/project_settings.config`** (full settings) — a complete reopenable project. Confirms presets are baked in.
4. **Stats are in the g-code comments** — `; filament used [g] = 1.74`, `; total estimated time: 11m 15s`, `; model printing time: 2m 3s`. → parse these for the toast. **This replaces `result.json` entirely: return code comes from the process exit code, stats from the g-code. Tasks 4 (result.json parser) and 5 (widen result.json) are DROPPED** in favor of a g-code-comment stats parser (new Task 4 below).
5. Successful slice exits **0**; the failed `--export-3mf` case exited nonzero — exit code is a reliable success signal.

**Files:** none (investigation; findings recorded above).

- [ ] **Step 1: Build the CLI** (Release/RelWithDebInfo) per `CLAUDE.md`.

- [ ] **Step 2: Run a headless slice against a known STL**, using an existing pair of machine/process/filament JSONs from the user data dir (`%APPDATA%/OrcaSlicer/system/...` or a user preset). Example:

```bash
orca-slicer.exe --slice 0 \
  --load-settings "machine.json;process.json" \
  --load-filaments "filament.json" \
  --export-3mf "C:/tmp/out/benchy.3mf" \
  --outputdir "C:/tmp/out" \
  "C:/tmp/benchy.stl"
```

- [ ] **Step 3: List `C:/tmp/out`.** Record which files exist: is there a `*.gcode`? Only `benchy.3mf`? Any `plate_1.gcode`?

- [ ] **Step 4: Inspect the sliced `.3mf`** (it is a zip). Check for `Metadata/plate_1.gcode` inside.

- [ ] **Step 5: Record the decision** in this task:
  - **If a standalone `.gcode` is produced** → Task 6 is skipped; `BgSlicePaths` just points `--outputdir` at the source folder and reports the produced `.gcode`.
  - **If g-code is only embedded in the `.3mf`** → Task 6 (extract `Metadata/plate_1.gcode` from the sliced `.3mf` to `foo.gcode`) is required.

**SPIKE RESULT (verified 2026-08-18, Release `orca-slicer.exe`):** slicing a bundled project 3mf with
`--slice 0 --outputdir DIR --export-3mf sliced.3mf INPUT.3mf` returns **exit 0** and writes BOTH
`DIR/plate_1.gcode` (standalone g-code, per plate) AND `DIR/sliced.3mf`. **Decision: Task 6 (extract
g-code from the 3mf) is NOT needed.** New requirement: the child writes `plate_N.gcode`, so `BgChildRunner`
must **rename `plate_1.gcode` → `<model>.gcode`** (and handle multiple plates as `plate_N` → suffixed names)
after a successful slice. `--export-3mf` takes a basename resolved under `--outputdir` (confirms BgSliceArgs).

- [ ] **Step 6: Commit** the updated plan with the decision recorded.

```bash
git add docs/superpowers/plans/2026-08-07-background-slice-context-menu.md
git commit -m "docs: record CLI output-surface findings for background slice"
```

---

### Task 2: `BgSlicePaths` — output path resolver (pure)

**Files:**
- Create: `src/libslic3r/BackgroundSlice/BgSlicePaths.hpp`, `.cpp`
- Test: `tests/libslic3r/test_background_slice.cpp`
- Modify: `tests/libslic3r/CMakeLists.txt` (add the new test file); `src/libslic3r/CMakeLists.txt` (add the new sources)

- [ ] **Step 1: Write the failing test.** Append to `tests/libslic3r/test_background_slice.cpp`:

```cpp
#include <catch2/catch.hpp>
#include "libslic3r/BackgroundSlice/BgSlicePaths.hpp"

using namespace Slic3r::BackgroundSlice;

TEST_CASE("BgSlicePaths: STL source yields sibling .3mf and .gcode", "[bgslice]") {
    OutputPaths p = resolve_output_paths("C:/models/benchy.stl");
    CHECK(p.threemf == "C:/models/benchy.3mf");
    CHECK(p.gcode   == "C:/models/benchy.gcode");
    CHECK(p.output_dir == "C:/models");
}

TEST_CASE("BgSlicePaths: 3MF source uses (sliced) suffix to avoid clobbering", "[bgslice]") {
    OutputPaths p = resolve_output_paths("C:/models/part.3mf");
    CHECK(p.threemf == "C:/models/part (sliced).3mf");
    CHECK(p.gcode   == "C:/models/part.gcode");
}
```

- [ ] **Step 2: Run it, verify it fails to compile** (header missing).

Run: `ctest --test-dir build/tests/libslic3r -R bgslice -V` (or run the test binary directly).
Expected: build error, `BgSlicePaths.hpp` not found.

- [ ] **Step 3: Write the header** `src/libslic3r/BackgroundSlice/BgSlicePaths.hpp`:

```cpp
#pragma once
#include <string>

namespace Slic3r { namespace BackgroundSlice {

struct OutputPaths {
    std::string output_dir; // directory the child should write into
    std::string threemf;    // absolute path to the sliced project 3mf
    std::string gcode;      // absolute path to the g-code file
};

// Resolves sibling output paths next to `source_path`.
// If the source is itself a .3mf, the sliced project uses a " (sliced)" suffix
// so the original file is never overwritten.
OutputPaths resolve_output_paths(const std::string& source_path);

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 4: Write the implementation** `src/libslic3r/BackgroundSlice/BgSlicePaths.cpp`:

```cpp
#include "BgSlicePaths.hpp"
#include <boost/filesystem.hpp>
#include <boost/algorithm/string/case_conv.hpp>

namespace Slic3r { namespace BackgroundSlice {

OutputPaths resolve_output_paths(const std::string& source_path)
{
    namespace fs = boost::filesystem;
    fs::path src(source_path);
    fs::path dir  = src.parent_path();
    std::string stem = src.stem().string();
    std::string ext  = boost::algorithm::to_lower_copy(src.extension().string());

    OutputPaths p;
    p.output_dir = dir.string();
    p.gcode      = (dir / (stem + ".gcode")).string();
    if (ext == ".3mf")
        p.threemf = (dir / (stem + " (sliced).3mf")).string();
    else
        p.threemf = (dir / (stem + ".3mf")).string();
    return p;
}

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 5: Wire CMake.** Add both sources to `src/libslic3r/CMakeLists.txt` (the `libslic3r` source list) and add `test_background_slice.cpp` to the `tests/libslic3r/CMakeLists.txt` test sources list. Match the existing list formatting.

- [ ] **Step 6: Run the tests, verify they pass.**

Run: `ctest --test-dir build/tests/libslic3r -R bgslice -V`
Expected: 2 assertions pass.

- [ ] **Step 7: Commit.**

```bash
git add src/libslic3r/BackgroundSlice/BgSlicePaths.* tests/libslic3r/test_background_slice.cpp src/libslic3r/CMakeLists.txt tests/libslic3r/CMakeLists.txt
git commit -m "feat(bgslice): output path resolver with 3mf collision guard"
```

---

### Task 3: `BgSliceArgs` — child CLI argument builder (pure)

**Files:**
- Create: `src/libslic3r/BackgroundSlice/BgSliceArgs.hpp`, `.cpp`
- Test: `tests/libslic3r/test_background_slice.cpp`

- [ ] **Step 1: Write the failing test.**

```cpp
#include "libslic3r/BackgroundSlice/BgSliceArgs.hpp"

TEST_CASE("BgSliceArgs: builds a well-formed slice argv", "[bgslice]") {
    JobArgsInput in;
    in.exe_path        = "C:/app/orca-slicer.exe";
    in.source_path     = "C:/models/benchy.stl";
    in.machine_json    = "C:/tmp/m.json";
    in.process_json    = "C:/tmp/p.json";
    in.filament_json   = "C:/tmp/f.json";
    in.output_dir       = "C:/models";
    in.export_3mf_name  = "benchy.3mf";   // RELATIVE to output_dir — the CLI resolves it there (Task 1 finding #2)

    std::vector<std::string> a = build_slice_args(in);

    // exe is argv[0]
    CHECK(a.front() == "C:/app/orca-slicer.exe");
    // slices all plates
    CHECK(contains_pair(a, "--slice", "0"));
    // settings joined with ';'
    CHECK(contains_pair(a, "--load-settings", "C:/tmp/m.json;C:/tmp/p.json"));
    CHECK(contains_pair(a, "--load-filaments", "C:/tmp/f.json"));
    // export-3mf is a RELATIVE filename, NOT an absolute path (absolute double-prepends outputdir)
    CHECK(contains_pair(a, "--export-3mf", "benchy.3mf"));
    CHECK(contains_pair(a, "--outputdir", "C:/models"));
    // input model is the final positional arg
    CHECK(a.back() == "C:/models/benchy.stl");
}
```

> **Task 1 finding:** the child writes the g-code as `<output_dir>/plate_1.gcode` (per-plate), and `--export-3mf` is relative to `--output_dir`. The runner (Task 9) renames `plate_1.gcode` → the desired `foo.gcode` and passes the sliced-3mf basename (e.g. `foo.3mf` or `foo (sliced).3mf`) as `export_3mf_name`.

Where `contains_pair(a, flag, value)` is a small test helper (define it at the top of the test file) that returns true if `flag` appears immediately followed by `value`.

- [ ] **Step 2: Run it, verify it fails** (header missing).

- [ ] **Step 3: Write the header** `BgSliceArgs.hpp`:

```cpp
#pragma once
#include <string>
#include <vector>

namespace Slic3r { namespace BackgroundSlice {

struct JobArgsInput {
    std::string exe_path;
    std::string source_path;
    std::string machine_json;
    std::string process_json;
    std::string filament_json;
    std::string output_dir;
    std::string export_3mf_name;  // RELATIVE basename, resolved by the CLI under output_dir
};

// Builds the argv for a headless background slice of all plates.
std::vector<std::string> build_slice_args(const JobArgsInput& in);

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 4: Write the implementation** `BgSliceArgs.cpp`:

```cpp
#include "BgSliceArgs.hpp"

namespace Slic3r { namespace BackgroundSlice {

std::vector<std::string> build_slice_args(const JobArgsInput& in)
{
    std::vector<std::string> a;
    a.push_back(in.exe_path);
    a.push_back("--slice");          a.push_back("0");
    a.push_back("--load-settings");  a.push_back(in.machine_json + ";" + in.process_json);
    a.push_back("--load-filaments"); a.push_back(in.filament_json);
    a.push_back("--export-3mf");     a.push_back(in.export_3mf_name);  // relative basename
    a.push_back("--outputdir");      a.push_back(in.output_dir);
    a.push_back(in.source_path);     // positional model input, last
    return a;
}

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 5: Run the tests, verify they pass.**

- [ ] **Step 6: Commit.**

```bash
git add src/libslic3r/BackgroundSlice/BgSliceArgs.* tests/libslic3r/test_background_slice.cpp
git commit -m "feat(bgslice): child CLI argument builder"
```

---

### Task 4: `BgGcodeStats` — parse weight/time from g-code comments (pure)

> **Supersedes the original Tasks 4–6.** Task 1 proved the child writes a standalone `plate_1.gcode`
> (so no 3mf extraction is needed) and that stats live in the g-code comments (so `result.json` is not
> needed — the process **exit code** is the success signal, and this parser supplies the toast stats).
> **Original Task 5 (widen `result.json`) and Task 6 (extract g-code from 3mf) are DROPPED.**

**Files:**
- Create: `src/libslic3r/BackgroundSlice/BgGcodeStats.hpp`, `.cpp`
- Test: `tests/libslic3r/test_background_slice.cpp`

- [ ] **Step 1: Write the failing test** using the exact comment shapes observed in Task 1:

```cpp
#include "libslic3r/BackgroundSlice/BgGcodeStats.hpp"

TEST_CASE("BgGcodeStats: parses filament grams and print time from g-code comments", "[bgslice]") {
    const std::string gcode =
        "; generated by OrcaSlicer\n"
        "; model printing time: 2m 3s; total estimated time: 11m 15s\n"
        "; filament used [mm] = 573.46\n"
        "; filament used [cm3] = 1.38\n"
        "; filament used [g] = 1.74\n"
        "G1 X0 Y0\n";
    BgGcodeStats s = parse_gcode_stats(gcode);
    CHECK(s.has_weight);
    CHECK(s.weight_g == Approx(1.74));
    CHECK(s.has_time);
    CHECK(s.total_estimated_time == "11m 15s");
}

TEST_CASE("BgGcodeStats: absent fields leave has_* false", "[bgslice]") {
    BgGcodeStats s = parse_gcode_stats("G1 X0 Y0\nG1 X1 Y1\n");
    CHECK_FALSE(s.has_weight);
    CHECK_FALSE(s.has_time);
}
```

- [ ] **Step 2: Run it, verify it fails** (header missing).

- [ ] **Step 3: Write the header** `BgGcodeStats.hpp`:

```cpp
#pragma once
#include <string>

namespace Slic3r { namespace BackgroundSlice {

struct BgGcodeStats {
    bool   has_weight = false;
    double weight_g = 0.0;
    bool   has_time = false;
    std::string total_estimated_time;   // e.g. "11m 15s" (verbatim from the comment)
};

// Scans the first ~200 lines of g-code for OrcaSlicer's summary comments:
//   "; filament used [g] = <num>"
//   "; ... total estimated time: <str>"
// Only the header region is read; unmatched fields leave their has_* flag false.
BgGcodeStats parse_gcode_stats(const std::string& gcode_text);

// Convenience: read just the head of a g-code file (bounded) and parse it.
BgGcodeStats parse_gcode_stats_file(const std::string& gcode_path);

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 4: Implement** `BgGcodeStats.cpp`:
  - `parse_gcode_stats`: iterate lines; match `filament used [g] =` (take the trailing number → `weight_g`, set `has_weight`); match `total estimated time:` (take the remainder of that segment, trimmed → `total_estimated_time`, set `has_time`). Stop after the first 200 lines or the first non-comment G/M command block, whichever comes first (the summary block is at the top).
  - `parse_gcode_stats_file`: open with `boost::nowide::ifstream`, read up to ~64 KB, delegate to `parse_gcode_stats`. Return an all-false struct if the file can't be opened.

- [ ] **Step 5: Run the tests, verify they pass.**

Run: `ctest --test-dir O:/build/tests/libslic3r -R bgslice -V`
Expected: assertions pass.

- [ ] **Step 6: Commit.**

```bash
git add src/libslic3r/BackgroundSlice/BgGcodeStats.* tests/libslic3r/test_background_slice.cpp
git commit -m "feat(bgslice): parse weight/time stats from g-code comments"
```

> **Exit-code messages:** completion success/failure is the child's **process exit code** (0 = success;
> the `cli_errors` map in `src/OrcaSlicer.cpp` documents the nonzero meanings). The runner (Task 9) maps a
> nonzero exit to a short reason. If a shared lookup is wanted, expose `cli_errors` via a small accessor in
> a libslic3r header rather than duplicating the strings — but a minimal built-in map in the runner is fine
> for v1 since only a handful of codes are user-actionable.

---

## Phase B — Preset export & the job queue

### Task 7: `BgPresetExport` — write picked presets to temp JSON

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgPresetExport.hpp`, `.cpp`
- Modify: `src/slic3r/GUI/CMakeLists.txt` (add sources)

- [ ] **Step 1: Define the interface** `BgPresetExport.hpp`:

```cpp
#pragma once
#include <string>
namespace Slic3r { class PresetBundle; }
namespace Slic3r { namespace GUI {

struct ExportedPresetJsons {
    std::string machine_json;
    std::string process_json;
    std::string filament_json;
    std::string temp_dir;     // caller deletes this when the job finishes
    bool ok = false;
    std::string error;
};

// Writes the three named presets to temp JSON files the CLI can --load.
// Uses Preset::config.save_to_json(...). Returns paths + a temp dir to clean up.
ExportedPresetJsons export_presets_for_slice(
    PresetBundle& bundle,
    const std::string& printer_preset_name,
    const std::string& process_preset_name,
    const std::string& filament_preset_name);

}} // namespace Slic3r::GUI
```

- [ ] **Step 2: Implement.** For each name, look the preset up in the matching `PresetCollection` on the `PresetBundle` (`bundle.printers`, `bundle.prints`, `bundle.filaments`), then call `preset.config.save_to_json(path, preset.name, "User", SLIC3R_VERSION)` (`DynamicPrintConfig::save_to_json` — `Config.hpp:2744`). Create the temp dir under the OS temp path (`boost::filesystem::temp_directory_path()` + a unique subfolder). Populate `error`/`ok` on any missing preset or write failure.

- [ ] **Step 3: Manual verification.** Add a temporary debug menu item (or a unit-style smoke test in a scratch `main`) that calls `export_presets_for_slice` with the currently-selected presets and logs the three paths; open each JSON and confirm it is a valid preset file that the CLI accepts (`orca-slicer.exe --slice 0 --load-settings ...`). Remove the debug hook before committing.

- [ ] **Step 4: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgPresetExport.* src/slic3r/GUI/CMakeLists.txt
git commit -m "feat(bgslice): export selected presets to temp JSON for the CLI"
```

---

### Task 8: `BgSliceQueue` — job state machine + concurrency cap

The queue is UI-free and takes an injected "runner" callback, so it is unit-testable with a fake runner.

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgSliceQueue.hpp`, `.cpp`
- Test: `tests/libslic3r/test_background_slice.cpp` *(the queue header must not include wx; keep it pure so it links in the libslic3r test target — if it must live in the GUI lib, add a `tests/slic3rutils` case instead and note that in the task)*

- [ ] **Step 1: Write the failing test** for the state machine with a fake synchronous runner:

```cpp
#include "slic3r/GUI/BackgroundSlice/BgSliceQueue.hpp"
using namespace Slic3r::GUI;

TEST_CASE("BgSliceQueue: respects the concurrency cap", "[bgslice]") {
    BgSliceQueue q(/*max_concurrency=*/2);
    int running_peak = 0, running_now = 0;
    // Runner just records concurrency and does NOT auto-complete.
    q.set_runner([&](const BgJob&){ running_now++; running_peak = std::max(running_peak, running_now); });

    for (int i = 0; i < 5; ++i) q.enqueue(make_test_job(i));
    q.pump();  // start as many as the cap allows

    CHECK(running_now == 2);
    CHECK(running_peak == 2);
    CHECK(q.queued_count() == 3);
}

TEST_CASE("BgSliceQueue: completing a job starts the next", "[bgslice]") {
    BgSliceQueue q(1);
    std::vector<int> started;
    q.set_runner([&](const BgJob& j){ started.push_back(j.id); });
    q.enqueue(make_test_job(1));
    q.enqueue(make_test_job(2));
    q.pump();
    CHECK(started == std::vector<int>{1});
    q.on_job_finished(1, BgJobOutcome::Success);
    CHECK(started == std::vector<int>{1, 2});
}
```

- [ ] **Step 2: Run it, verify it fails.**

- [ ] **Step 3: Implement the header** with `BgJob` (id, source path, resolved output paths, exported preset json paths, temp dir), `BgJobOutcome { Success, Failed, Canceled }`, and `BgSliceQueue` with: `enqueue`, `pump`, `on_job_finished`, `cancel`, `set_runner`, `queued_count`, `active_count`, and a status-change observer callback for the tray/manager. No wx includes.

- [ ] **Step 4: Implement `.cpp`.** `pump()` starts jobs while `active_count() < max_concurrency` and the queue is non-empty. `on_job_finished` moves the job to done, fires the observer, then calls `pump()`.

- [ ] **Step 5: Run the tests, verify they pass.**

- [ ] **Step 6: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgSliceQueue.* tests/libslic3r/test_background_slice.cpp
git commit -m "feat(bgslice): job queue with concurrency cap"
```

---

## Phase C — The child process runner

### Task 9: `BgChildRunner` — spawn & monitor via `wxProcess`

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgChildRunner.hpp`, `.cpp`

- [ ] **Step 1: Define the interface.** A `BgChildRunner` that, given a `BgJob` and the resolved argv (from `build_slice_args`), spawns the child **asynchronously** and reports completion:

```cpp
// Owns an async wxProcess per running job. On child exit, uses the process exit code
// (0 = success; see cli_errors) as the outcome and, on success, parses the produced
// g-code's comments for stats, then invokes on_finished(job_id, outcome, BgGcodeStats).
class BgChildRunner {
public:
    using FinishedFn = std::function<void(int job_id, BgJobOutcome, BgGcodeStats)>;
    void set_finished_handler(FinishedFn fn);
    void start(const BgJob& job, const std::vector<std::string>& argv);
};
```

- [ ] **Step 2: Implement start().** Convert `argv` to `wxExecute`'s form. Use `long wxExecute(const wxString& command, int flags = wxEXEC_ASYNC, wxProcess* callback)` **or** the array form `wxExecute(char**, ...)` to avoid quoting bugs — prefer the array form. Create a `wxProcess` subclass whose `OnTerminate(int pid, int status)` looks up the job by pid, maps `status` (0 = success, else a `cli_errors` reason) to `BgJobOutcome`, and calls the handler on the main thread. Detach the process (`process->Detach()` semantics via async) so it survives independently.

- [ ] **Step 3: Handle the g-code output + stats.** The child writes `<output_dir>/plate_1.gcode` (Task 1 finding #1). On success, **rename `plate_1.gcode` → `job.output_paths.gcode`** (the desired sibling name), then call `parse_gcode_stats_file(job.output_paths.gcode)` (Task 4) and pass the resulting `BgGcodeStats` to the finished handler. (Multi-plate `plate_N.gcode` beyond the first is out of scope for v1's single-plate STL/3mf sources.)

- [ ] **Step 4: Clean up** the job's temp preset dir (from Task 7) after terminate.

- [ ] **Step 5: Manual verification.** Wire a temporary test button that constructs a `BgJob` for a known STL + current presets and runs it through `BgChildRunner`; confirm the child slices, and both `foo.3mf` and `foo.gcode` appear next to the STL with correct stats parsed. Remove the test button before commit.

- [ ] **Step 6: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgChildRunner.* src/slic3r/GUI/CMakeLists.txt
git commit -m "feat(bgslice): async child slice runner via wxProcess"
```

---

## Phase D — Tray icon & quick picker

### Task 10: `BgQuickPicker` — printer/process/filament dialog

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgQuickPicker.hpp`, `.cpp`

- [ ] **Step 1: Build a small `wxDialog`** with three `wxComboBox`/`ComboBox` controls (Printer, Process, Filament) and Slice/Cancel buttons. Populate each from the `PresetBundle` collections (visible presets only), pre-selecting the currently-active preset in each collection (or the last-used names read from `AppConfig`, per the "remember presets" preference from Task 16). Follow an existing simple dialog (e.g. a small dialog under `src/slic3r/GUI/`) for construction, DPI scaling (`wxGetApp().em_unit()`), and dark-mode (`wxGetApp().UpdateDlgDarkUI(this)`) patterns.

- [ ] **Step 2: Expose the result.** On Slice, store selected preset names + `ShowModal()` returns `wxID_OK`. Provide getters `printer_name()`, `process_name()`, `filament_name()`.

- [ ] **Step 3: Persist last-used** selected names to `AppConfig` on accept (keys under a `background_slice` section), gated by the "remember presets" preference.

- [ ] **Step 4: Manual verification.** Temporarily invoke the dialog from a debug menu; confirm the combos list real presets, defaults are sensible, dark mode looks right, and selections round-trip. Remove the debug hook.

- [ ] **Step 5: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgQuickPicker.* src/slic3r/GUI/CMakeLists.txt
git commit -m "feat(bgslice): quick preset picker dialog"
```

---

### Task 11: `BgTrayIcon` — notification-area icon

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgTrayIcon.hpp`, `.cpp`

- [ ] **Step 1: Subclass `wxTaskBarIcon`.** Implement `CreatePopupMenu()` returning a menu: *Open OrcaSlicer · Show last output · Clear completed · Quit*. Set the Orca icon via `SetIcon(icon, tooltip)`. **Mirror the existing in-repo pattern** `OrcaSlicerTaskBarIcon` in `src/slic3r/GUI/MainFrame.cpp` (~line 217) — but note that one is `#ifdef __APPLE__` (a macOS dock icon); ours is the Windows notification-area icon (`wxTBI_DEFAULT_TYPE`, guarded for `__WXMSW__`).

- [ ] **Step 2: State API.** `set_state(int active, int queued, int done, int failed)` updates the tooltip text (e.g. `OrcaSlicer — slicing 2, 3 queued`). (Windows tray shows no native progress bar; tooltip text is the progress surface for v1. Live per-file percent is a non-goal for v1 — see spec.)

- [ ] **Step 3: Toasts.** `notify_done(name, weight_g, minutes, output_path)` and `notify_failed(name, reason)` via `wxTaskBarIcon::ShowBalloon` on Windows (guard with `#ifdef __WXMSW__`; on other platforms fall back to `wxNotificationMessage`). Store the last output path so the menu's "Show last output" and a balloon click can reveal it in Explorer (`wxLaunchDefaultApplication` on the folder, or `explorer /select,`).

- [ ] **Step 4: Menu events** route to the `BackgroundSliceManager` (Task 13) via callbacks passed into the constructor (open-main-window, reveal-last-output, clear-completed, quit-host).

- [ ] **Step 5: Manual verification.** Temporarily instantiate the tray icon at app start; confirm the icon appears in the notification area, the menu works, and a test balloon shows and its click reveals a folder. Remove the temporary hook.

- [ ] **Step 6: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgTrayIcon.* src/slic3r/GUI/CMakeLists.txt
git commit -m "feat(bgslice): notification-area tray icon with menu and toasts"
```

---

## Phase E — Wiring: manager, launch flag, IPC, cold start

### Task 12: `BackgroundSliceManager` — the host brain

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BackgroundSliceManager.hpp`, `.cpp`

- [ ] **Step 1: Compose the pieces.** The manager owns a `BgSliceQueue`, a `BgChildRunner`, and a `BgTrayIcon`, and holds a pointer to `GUI_App`/`PresetBundle`. Public entry point:

```cpp
// Called for each incoming file path (from CLI parse or IPC). Shows the quick
// picker, exports presets, resolves paths, enqueues a job, and pumps the queue.
void request_background_slice(const wxString& file_path);
```

- [ ] **Step 2: Implement `request_background_slice`.**
  1. `BgQuickPicker` modal (or reuse last presets without prompting if the "always ask" preference is off).
  2. `export_presets_for_slice(...)` → temp JSONs.
  3. `resolve_output_paths(path)` → output paths.
  4. Build `BgJob`; set the queue's runner to a lambda that calls `build_slice_args(...)` then `BgChildRunner::start(...)`.
  5. `queue.enqueue(job); queue.pump();` update tray state.

- [ ] **Step 3: Wire completion.** `BgChildRunner`'s finished handler → `queue.on_job_finished(...)`, update tray, `notify_done/notify_failed` with stats from `BgGcodeStats` (weight from `; filament used [g]`, time from `total estimated time`). If a stat's `has_*` flag is false, omit it from the toast rather than showing a wrong value. On "open result", restore the main window and load the sliced `.3mf` into the **Preview** tab (see Step 4).

- [ ] **Step 4: "Open result in Orca" → Preview tab.** Implement by loading the sliced `.3mf` through the existing project-open path (`Plater::load_project` / the same handler used by `EVT_LOAD_MODEL_OTHER_INSTANCE`) and then switching to the preview view (the same call the "Preview" tab button makes in `MainFrame`/`Plater`). Confirm the exact call while implementing by following how the Preview tab button switches views.

- [ ] **Step 5: Manual verification** deferred to the end-to-end matrix (Task 18).

- [ ] **Step 6: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BackgroundSliceManager.* src/slic3r/GUI/CMakeLists.txt
git commit -m "feat(bgslice): background slice manager tying queue, runner, tray, picker"
```

---

### Task 13: Parse `--background-slice` and route via IPC

**Files:**
- Modify: `src/OrcaSlicer.cpp` (arg parsing / GUI launch path), `src/slic3r/GUI/GUI_Init.cpp`, `src/slic3r/GUI/GUI_App.{hpp,cpp}`, `src/slic3r/GUI/InstanceCheck.{hpp,cpp}`

- [ ] **Step 1: Recognize the flag.** In the GUI launch argument handling (where OrcaSlicer decides GUI vs CLI and forwards file args), detect `--background-slice <path>`. It must **not** trigger headless CLI mode (that path calls `CLI::run`); instead it starts/*targets* the GUI host. Capture the path into `GUI_InitParams` (add a `std::vector<std::string> background_slice_files;` field alongside the existing `input_files`).

- [ ] **Step 2: Route to an existing instance.** The single-instance handoff currently sends argv and the receiver loads models via `EVT_LOAD_MODEL_OTHER_INSTANCE` (`InstanceCheck.hpp:47`). Add a sibling event `EVT_BACKGROUND_SLICE_OTHER_INSTANCE` (a `LoadFromOtherInstanceEvent`-shaped event carrying paths). In `OtherInstanceMessageHandler::handle_message`, detect the `--background-slice` token in the incoming message and post the new event instead of the load event.

- [ ] **Step 3: Bind the event.** In `GUI_App`, bind `EVT_BACKGROUND_SLICE_OTHER_INSTANCE` to a handler that calls `BackgroundSliceManager::request_background_slice` for each path. Instantiate the manager lazily (first background-slice request) so normal launches pay nothing.

- [ ] **Step 4: Cold start minimized to tray.** When this process is the first instance *and* was launched with `--background-slice`, initialize the app so the **main frame is not shown** (skip `Show()` / show minimized-to-tray), create the `BackgroundSliceManager` + tray, and dispatch the path(s). Follow the existing early-startup flow in `GUI_App::OnInit`; add a `m_start_minimized_to_tray` flag set from `GUI_InitParams`. Presets load via the normal `GUI_App` init.

- [ ] **Step 5: Manual verification** (both paths): (a) with Orca already open, run `orca-slicer.exe --background-slice foo.stl` from a shell and confirm the picker appears in the running instance; (b) with Orca closed, run the same and confirm it starts hidden with only the tray icon, shows the picker, and slices. Full matrix in Task 18.

- [ ] **Step 6: Commit.**

```bash
git add src/OrcaSlicer.cpp src/slic3r/GUI/GUI_Init.cpp src/slic3r/GUI/GUI_App.* src/slic3r/GUI/InstanceCheck.*
git commit -m "feat(bgslice): --background-slice flag, IPC routing, cold-start to tray"
```

---

### Task 14: Host lifecycle

**Files:** Modify `src/slic3r/GUI/BackgroundSlice/BackgroundSliceManager.cpp`, `src/slic3r/GUI/GUI_App.cpp`

- [ ] **Step 1: Cold-launched host quits when idle.** If the host started minimized-to-tray (no visible main window) and the queue drains to zero active + zero queued, and the last toast has been dismissed/timed out, exit the app. Track "was cold launched" on the manager. If the user chose "Open OrcaSlicer" (main window now visible), **do not** auto-quit — transition to a normal running app.

- [ ] **Step 2: Warm host persists.** If Orca was already open, the tray + manager live for the life of the app and never auto-quit.

- [ ] **Step 3: Manual verification** in Task 18 (cold vs warm).

- [ ] **Step 4: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BackgroundSliceManager.cpp src/slic3r/GUI/GUI_App.cpp
git commit -m "feat(bgslice): host lifecycle - quit cold host when idle, persist warm host"
```

---

## Phase F — Shell integration & preferences

### Task 15: `BgShellIntegration` — HKCU context-menu verb

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgShellIntegration.hpp`, `.cpp`

- [ ] **Step 1: Implement register/unregister** (guard the whole file with `#ifdef __WXMSW__`). Write, under `HKCU\Software\Classes\SystemFileAssociations\.stl\shell\OrcaBackgroundSlice`:
  - default value = menu label `Slice in background with OrcaSlicer`
  - `Icon` value = the running exe path
  - subkey `command` default = `"<exe path>" --background-slice "%1"`
  Repeat for `.3mf`. Use the Win32 registry API (`RegCreateKeyExW`/`RegSetValueExW`/`RegDeleteTreeW`) with wide strings. `is_registered()` reads the `command` back and compares the exe path (so an upgraded/moved exe re-registers).

- [ ] **Step 2: Manual verification.** Call `register_context_menu()`, then in Explorer right-click a `.stl` and a `.3mf` and confirm the entry appears with the icon and launches the app with the file path. Call `unregister_context_menu()` and confirm the entries disappear. (Verify with `reg query "HKCU\Software\Classes\SystemFileAssociations\.stl\shell\OrcaBackgroundSlice" /s`.)

- [ ] **Step 3: Commit.**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgShellIntegration.* src/slic3r/GUI/CMakeLists.txt
git commit -m "feat(bgslice): Windows HKCU context-menu registration"
```

---

### Task 16: Preferences toggles

**Files:** Modify `src/slic3r/GUI/Preferences.cpp` (and `.hpp`); `src/libslic3r/AppConfig.cpp` if defaults need seeding.

- [ ] **Step 1: Add settings** (AppConfig keys under a `background_slice` section):
  - `enable_shell_integration` (bool) — on toggle-on call `register_context_menu()`, on toggle-off call `unregister_context_menu()`.
  - `always_ask_presets` (bool, default true) — when false, skip the picker and reuse last-used presets.
  - `max_concurrency` (int, default 2, min 1).
  - `keep_resident` (bool, default false) — if true, a cold-launched host stays in the tray after the queue drains instead of quitting.
- [ ] **Step 2: Add the controls** to an appropriate Preferences page, following the existing control/layout patterns in `Preferences.cpp` (checkboxes + a spin control for concurrency). Wire load/save through `AppConfig`.
- [ ] **Step 3: Have the manager/queue read these** (`max_concurrency` into `BgSliceQueue`, `always_ask_presets` in `request_background_slice`, `keep_resident` in lifecycle).
- [ ] **Step 4: Manual verification.** Toggle each and confirm behavior: integration checkbox adds/removes the registry entry; concurrency changes the number of simultaneous slices; always-ask off skips the picker; keep-resident keeps the tray alive.
- [ ] **Step 5: Commit.**

```bash
git add src/slic3r/GUI/Preferences.* src/libslic3r/AppConfig.cpp
git commit -m "feat(bgslice): preferences for shell integration, concurrency, picker, residency"
```

---

### Task 17: Installer registration (NSIS)

**Files:** Modify the Windows NSIS installer script (locate under `scripts/` or the packaging config used by the build).

- [ ] **Step 1: Register on install.** Add the same HKCU keys as Task 15 to the installer so the context menu works before the app is first launched. (HKCU per-user matches the app's per-user install; if the installer runs per-machine, write under HKLM `SystemFileAssociations` equivalently and note elevation.)
- [ ] **Step 2: Unregister on uninstall.** Delete the `OrcaBackgroundSlice` verb keys for `.stl` and `.3mf`.
- [ ] **Step 3: Manual verification.** Build the installer, install on a clean VM/user, confirm the context menu exists pre-launch, and that uninstall removes it.
- [ ] **Step 4: Commit.**

```bash
git add scripts/  # (the actual installer script path)
git commit -m "feat(bgslice): register/unregister context menu in Windows installer"
```

---

## Phase G — End-to-end QA & docs

### Task 18: End-to-end manual test matrix

**Files:** none (verification); fix regressions in the owning task's files as found.

- [ ] **Run the full matrix and record results:**
  - Instance **already running** vs **cold start** (hidden + tray only).
  - **Single** job vs **multiple** queued (confirm concurrency cap = preference; peak simultaneous slices matches).
  - Source **`.stl`** (→ `foo.3mf` + `foo.gcode`) vs source **`.3mf`** (→ `foo (sliced).3mf` + `foo.gcode`, original untouched).
  - **Success** → toast with weight + time; click reveals folder; tray "open result" loads the sliced `.3mf` into the **Preview** tab.
  - **Slice failure** (feed an un-sliceable / incompatible preset) → red state + failure toast with the `cli_errors` reason; queue continues.
  - **Picker cancel** → that job dropped, others proceed.
  - **Background slice while a project is open** in a warm instance → the open project is **not** disturbed (isolation check).
  - Preferences: toggle shell integration on/off (registry appears/disappears), change concurrency, turn off "always ask", turn on "keep resident".
- [ ] **Commit** any fixes made during the matrix with descriptive messages.

---

### Task 19: Update the CrashSlicer feature docs *(optional)*

- [ ] Use the `orcaslicer-wp-feature` skill (available in this environment) to add a "Background Slice from Explorer" feature card to the WordPress documentation block, once the feature is working.

---

## Notes on Scope & Risk

- **Live per-file percent is a v1 non-goal.** The progress pipe (`--pipe`) is POSIX-FIFO code and not wired for Windows; the tray shows aggregate counts + an animated/working state, and authoritative completion comes from the child **exit code**. A future enhancement can add live percent via a Windows named-pipe writer or child-stdout parsing.
- **Weight/time stats** come from the produced g-code's summary comments (Task 4). If a value is unavailable, the toast omits it rather than showing a wrong number. (`result.json` is not used — Task 1 showed it's Linux-only and unnecessary given the g-code carries the stats.)
- **macOS/Linux, `.obj`/`.step`, auto-send-to-printer** remain out of scope per the spec.
