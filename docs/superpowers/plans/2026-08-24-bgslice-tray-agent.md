# Background-slice Tray Agent Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give the running OrcaSlicer main app a persistent Windows notification-area (tray) icon for background slicing, with a 3-way visibility preference and a recent-slices submenu that links each source model to the g-code/3MF it produced.

**Architecture:** Two pure, unit-tested helpers in `libslic3r/BackgroundSlice/` (a visibility rule and a JSON-backed recent-slices store) consumed by a Windows-only `BgTrayAgent` GUI class owned by `MainFrame`. Every slice funnels through `spawn_slice_async`, which records its result to the shared store so app-closed cold-start slices also appear in the list. A Preferences dropdown drives the mode live.

**Tech Stack:** C++17, wxWidgets (`wxTaskBarIcon`), nlohmann/json, boost::nowide::fstream, Catch2, CMake (VS multi-config).

---

## Spec

`docs/superpowers/specs/2026-08-24-bgslice-tray-agent-design.md`.

**Refinement vs spec:** the spec tentatively placed `TrayIconMode` / `tray_should_be_visible`
and `RecentSlices` in the GUI folder. This plan puts them in `src/libslic3r/BackgroundSlice/`
instead, so they are covered by the existing `tests/libslic3r/test_background_slice.cpp`
suite — matching the established `BgSlicePaths` / `BgSliceArgs` / `BgGcodeStats` pattern.
The GUI `BgTrayAgent` includes them.

## File Structure

**Create (libslic3r, pure/testable):**
- `src/libslic3r/BackgroundSlice/BgTrayMode.hpp` — `TrayIconMode` enum + `tray_should_be_visible`.
- `src/libslic3r/BackgroundSlice/BgTrayMode.cpp` — the one-line rule.
- `src/libslic3r/BackgroundSlice/RecentSlices.hpp` — `RecentSliceEntry`, `load_recent`, `append_recent`.
- `src/libslic3r/BackgroundSlice/RecentSlices.cpp` — JSON load + atomic append.

**Create (GUI, Windows-only):**
- `src/slic3r/GUI/BackgroundSlice/BgTrayAgent.hpp`
- `src/slic3r/GUI/BackgroundSlice/BgTrayAgent.cpp`

**Modify:**
- `src/libslic3r/CMakeLists.txt` — register the two new libslic3r sources.
- `src/slic3r/CMakeLists.txt` — register `BgTrayAgent.cpp/.hpp`.
- `tests/libslic3r/test_background_slice.cpp` — add TEST_CASEs.
- `src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.hpp` — `SliceResult` gains `source`, `outputs`.
- `src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.cpp` — fill them; record to store; warm path reports to agent.
- `src/slic3r/GUI/MainFrame.hpp` / `.cpp` — own the agent + accessor.
- `src/slic3r/GUI/Preferences.cpp` — the dropdown + live refresh.
- `src/libslic3r/AppConfig.cpp` — default for `bgslice_tray_icon`.

---

## Task 1: Visibility rule (`tray_should_be_visible`)

**Files:**
- Create: `src/libslic3r/BackgroundSlice/BgTrayMode.hpp`, `src/libslic3r/BackgroundSlice/BgTrayMode.cpp`
- Modify: `src/libslic3r/CMakeLists.txt:36-41` (add the two files to the bgslice block)
- Test: `tests/libslic3r/test_background_slice.cpp`

- [ ] **Step 1: Write the failing test**

Append to `tests/libslic3r/test_background_slice.cpp`:

```cpp
#include "libslic3r/BackgroundSlice/BgTrayMode.hpp"

TEST_CASE("tray_should_be_visible follows the mode", "[BackgroundSlice]") {
    CHECK(tray_should_be_visible(TrayIconMode::Always, false) == true);
    CHECK(tray_should_be_visible(TrayIconMode::Always, true)  == true);
    CHECK(tray_should_be_visible(TrayIconMode::Never,  false) == false);
    CHECK(tray_should_be_visible(TrayIconMode::Never,  true)  == false);
    CHECK(tray_should_be_visible(TrayIconMode::OnlyWhileSlicing, false) == false);
    CHECK(tray_should_be_visible(TrayIconMode::OnlyWhileSlicing, true)  == true);
}

TEST_CASE("tray_mode_from_index maps config indices, clamping unknowns to Always", "[BackgroundSlice]") {
    CHECK(tray_mode_from_index(0) == TrayIconMode::Always);
    CHECK(tray_mode_from_index(1) == TrayIconMode::OnlyWhileSlicing);
    CHECK(tray_mode_from_index(2) == TrayIconMode::Never);
    CHECK(tray_mode_from_index(99) == TrayIconMode::Always);
    CHECK(tray_mode_from_index(-1) == TrayIconMode::Always);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build --config Release --target libslic3r_tests -- -m -p:CL_MPCount=3`
Expected: FAIL — `BgTrayMode.hpp` not found / undefined `tray_should_be_visible`.

- [ ] **Step 3: Write the header**

Create `src/libslic3r/BackgroundSlice/BgTrayMode.hpp`:

```cpp
#pragma once

namespace Slic3r { namespace BackgroundSlice {

// How the main-app background-slice tray icon behaves. Persisted in AppConfig as an
// integer index (0/1/2) under key "bgslice_tray_icon".
enum class TrayIconMode { Always = 0, OnlyWhileSlicing = 1, Never = 2 };

// Map a stored config index to a mode; anything out of range falls back to Always
// (the default), so a corrupt/newer config never hides the icon unexpectedly.
TrayIconMode tray_mode_from_index(int index);

// The entire show/hide rule: Always -> shown; Never -> hidden; OnlyWhileSlicing ->
// shown only while a background slice is in flight.
bool tray_should_be_visible(TrayIconMode mode, bool slicing_active);

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 4: Write the implementation**

Create `src/libslic3r/BackgroundSlice/BgTrayMode.cpp`:

```cpp
#include "BgTrayMode.hpp"

namespace Slic3r { namespace BackgroundSlice {

TrayIconMode tray_mode_from_index(int index)
{
    switch (index) {
    case 1:  return TrayIconMode::OnlyWhileSlicing;
    case 2:  return TrayIconMode::Never;
    default: return TrayIconMode::Always;
    }
}

bool tray_should_be_visible(TrayIconMode mode, bool slicing_active)
{
    switch (mode) {
    case TrayIconMode::Always:           return true;
    case TrayIconMode::Never:            return false;
    case TrayIconMode::OnlyWhileSlicing: return slicing_active;
    }
    return true;
}

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 5: Register in CMake**

In `src/libslic3r/CMakeLists.txt`, in the `BackgroundSlice/` block (currently lines 36-41), add after the `BgGcodeStats.hpp` line:

```cmake
    BackgroundSlice/BgTrayMode.cpp
    BackgroundSlice/BgTrayMode.hpp
```

- [ ] **Step 6: Run test to verify it passes**

Run: `cmake --build build --config Release --target libslic3r_tests -- -m -p:CL_MPCount=3`
then: `ctest --test-dir build/tests/libslic3r -C Release -R BackgroundSlice --output-on-failure`
Expected: PASS (both new TEST_CASEs green).

- [ ] **Step 7: Commit**

```bash
git add src/libslic3r/BackgroundSlice/BgTrayMode.hpp src/libslic3r/BackgroundSlice/BgTrayMode.cpp src/libslic3r/CMakeLists.txt tests/libslic3r/test_background_slice.cpp
git commit -m "feat(bgslice): tray-icon visibility rule + mode mapping (tested)"
```

---

## Task 2: Recent-slices store (`RecentSlices`)

**Files:**
- Create: `src/libslic3r/BackgroundSlice/RecentSlices.hpp`, `src/libslic3r/BackgroundSlice/RecentSlices.cpp`
- Modify: `src/libslic3r/CMakeLists.txt` (bgslice block)
- Test: `tests/libslic3r/test_background_slice.cpp`

- [ ] **Step 1: Write the failing test**

Append to `tests/libslic3r/test_background_slice.cpp`:

```cpp
#include "libslic3r/BackgroundSlice/RecentSlices.hpp"
#include <boost/filesystem.hpp>

static std::string temp_recent_path() {
    boost::filesystem::path p =
        boost::filesystem::temp_directory_path() /
        boost::filesystem::unique_path("bgslice_recent_%%%%%%.json");
    return p.string();
}

TEST_CASE("load_recent returns empty for a missing file", "[BackgroundSlice]") {
    CHECK(load_recent("C:/definitely/not/here/nope.json").empty());
}

TEST_CASE("append_recent prepends newest and round-trips", "[BackgroundSlice]") {
    const std::string path = temp_recent_path();

    RecentSliceEntry a; a.when = "1:00 PM"; a.source = "C:/m/a.stl";
    a.outputs = {"C:/m/a.gcode"}; a.ok = true; a.exit_code = 0;
    RecentSliceEntry b; b.when = "1:05 PM"; b.source = "C:/m/b.3mf";
    b.outputs = {"C:/m/b.gcode", "C:/m/b (sliced).3mf"}; b.ok = true; b.exit_code = 0;

    append_recent(path, a, 15);
    append_recent(path, b, 15);

    std::vector<RecentSliceEntry> got = load_recent(path);
    REQUIRE(got.size() == 2);
    CHECK(got[0].source == "C:/m/b.3mf");        // newest first
    CHECK(got[0].outputs.size() == 2);
    CHECK(got[1].source == "C:/m/a.stl");
    CHECK(got[1].ok == true);

    boost::filesystem::remove(path);
}

TEST_CASE("append_recent truncates to the cap", "[BackgroundSlice]") {
    const std::string path = temp_recent_path();
    for (int i = 0; i < 5; ++i) {
        RecentSliceEntry e; e.when = std::to_string(i);
        e.source = "C:/m/" + std::to_string(i) + ".stl";
        e.ok = true;
        append_recent(path, e, 3);
    }
    std::vector<RecentSliceEntry> got = load_recent(path);
    REQUIRE(got.size() == 3);
    CHECK(got[0].source == "C:/m/4.stl");   // newest kept
    CHECK(got[2].source == "C:/m/2.stl");   // oldest kept
    boost::filesystem::remove(path);
}

TEST_CASE("load_recent tolerates an invalid file", "[BackgroundSlice]") {
    const std::string path = temp_recent_path();
    { boost::nowide::ofstream f(path.c_str()); f << "{ not json"; }
    CHECK(load_recent(path).empty());
    boost::filesystem::remove(path);
}
```

(Add `#include <boost/nowide/fstream.hpp>` to the test file's includes if not already present.)

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build --config Release --target libslic3r_tests -- -m -p:CL_MPCount=3`
Expected: FAIL — `RecentSlices.hpp` not found.

- [ ] **Step 3: Write the header**

Create `src/libslic3r/BackgroundSlice/RecentSlices.hpp`:

```cpp
#pragma once
#include <string>
#include <vector>

namespace Slic3r { namespace BackgroundSlice {

// One recorded background slice: the source model and the files it produced.
struct RecentSliceEntry {
    std::string              when;       // display timestamp, e.g. "2:14 PM"
    std::string              source;     // full path to the source .stl/.3mf
    std::vector<std::string> outputs;    // full paths of produced files (g-code(s) + sliced 3mf)
    bool                     ok = false;
    long                     exit_code = 0;
};

// Read the history newest-first. Missing or invalid file -> empty vector (never throws).
std::vector<RecentSliceEntry> load_recent(const std::string& json_path);

// Prepend `e` as the newest entry, truncate to `cap`, and write atomically
// (temp file + rename) so a concurrent read never sees a torn file.
void append_recent(const std::string& json_path, const RecentSliceEntry& e, std::size_t cap = 15);

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 4: Write the implementation**

Create `src/libslic3r/BackgroundSlice/RecentSlices.cpp`:

```cpp
#include "RecentSlices.hpp"

#include <nlohmann/json.hpp>
#include <boost/nowide/fstream.hpp>
#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>

namespace Slic3r { namespace BackgroundSlice {

using nlohmann::json;
namespace fs = boost::filesystem;

std::vector<RecentSliceEntry> load_recent(const std::string& json_path)
{
    std::vector<RecentSliceEntry> out;
    boost::nowide::ifstream in(json_path.c_str());
    if (!in.good())
        return out;
    try {
        json root = json::parse(in);
        if (!root.contains("entries") || !root["entries"].is_array())
            return out;
        for (const json& j : root["entries"]) {
            RecentSliceEntry e;
            e.when      = j.value("when", std::string());
            e.source    = j.value("source", std::string());
            e.ok        = j.value("ok", false);
            e.exit_code = j.value("exit_code", 0L);
            if (j.contains("outputs") && j["outputs"].is_array())
                for (const json& o : j["outputs"])
                    if (o.is_string())
                        e.outputs.push_back(o.get<std::string>());
            out.push_back(std::move(e));
        }
    } catch (...) {
        out.clear();   // invalid JSON -> treat as empty
    }
    return out;
}

void append_recent(const std::string& json_path, const RecentSliceEntry& e, std::size_t cap)
{
    std::vector<RecentSliceEntry> entries = load_recent(json_path);
    entries.insert(entries.begin(), e);            // newest first
    if (entries.size() > cap)
        entries.resize(cap);

    json arr = json::array();
    for (const RecentSliceEntry& x : entries) {
        json j;
        j["when"]      = x.when;
        j["source"]    = x.source;
        j["outputs"]   = x.outputs;
        j["ok"]        = x.ok;
        j["exit_code"] = x.exit_code;
        arr.push_back(std::move(j));
    }
    json root;
    root["entries"] = std::move(arr);

    // Atomic write: dump to a temp sibling, then rename over the target.
    const std::string tmp = json_path + ".tmp";
    {
        boost::nowide::ofstream f(tmp.c_str(), std::ios::binary | std::ios::trunc);
        if (!f.good())
            return;
        f << root.dump(2);
    }
    boost::system::error_code ec;
    fs::rename(tmp, json_path, ec);                 // MOVEFILE_REPLACE_EXISTING on Windows
    if (ec) {                                       // fall back if rename-over failed
        fs::remove(json_path, ec);
        fs::rename(tmp, json_path, ec);
    }
}

}} // namespace Slic3r::BackgroundSlice
```

- [ ] **Step 5: Register in CMake**

In `src/libslic3r/CMakeLists.txt`, in the `BackgroundSlice/` block, add:

```cmake
    BackgroundSlice/RecentSlices.cpp
    BackgroundSlice/RecentSlices.hpp
```

- [ ] **Step 6: Run test to verify it passes**

Run: `cmake --build build --config Release --target libslic3r_tests -- -m -p:CL_MPCount=3`
then: `ctest --test-dir build/tests/libslic3r -C Release -R BackgroundSlice --output-on-failure`
Expected: PASS (all four new TEST_CASEs green).

- [ ] **Step 7: Commit**

```bash
git add src/libslic3r/BackgroundSlice/RecentSlices.hpp src/libslic3r/BackgroundSlice/RecentSlices.cpp src/libslic3r/CMakeLists.txt tests/libslic3r/test_background_slice.cpp
git commit -m "feat(bgslice): JSON-backed recent-slices store with atomic append (tested)"
```

---

## Task 3: Structured outputs on `SliceResult` + record every slice

**Files:**
- Modify: `src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.hpp:19-26` (SliceResult)
- Modify: `src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.cpp` (finalize_outputs, spawn_slice_async)

No unit test (filesystem-renaming + async process); verified via the store's tests and manual runs.

- [ ] **Step 1: Extend `SliceResult`**

In `BackgroundSliceRunner.hpp`, add two fields to `struct SliceResult` (after `reveal_path`):

```cpp
    std::string              source;    // full path to the source model
    std::vector<std::string> outputs;   // full paths of produced files (g-code(s) + sliced 3mf)
```

Add `#include <vector>` at the top if not present.

- [ ] **Step 2: Fill them in `finalize_outputs`**

In `BackgroundSliceRunner.cpp`, `finalize_outputs`: set `r.source = target_file;` right after
`r.source_name = ...`. In the success branch, after building `written`, populate outputs
(sliced 3mf first, then each g-code) — reuse the existing `written`/`paths.threemf` values:

```cpp
    r.ok          = true;
    r.reveal_path = written.empty() ? paths.threemf : written.front();
    r.source      = target_file;
    r.outputs.clear();
    if (fs::exists(paths.threemf, ec))
        r.outputs.push_back(paths.threemf);
    for (const std::string& w : written)
        r.outputs.push_back(w);
    std::string files_msg = paths.threemf;
    for (const std::string& w : written)
        files_msg += "\n" + w;
    r.message = files_msg;
    return r;
```

Also set `r.source = target_file;` in the early `code != 0` failure branch (before its `return r;`).

- [ ] **Step 3: Record to the store at the choke point**

In `BackgroundSliceRunner.cpp`, add includes:

```cpp
#include "libslic3r/BackgroundSlice/RecentSlices.hpp"
#include "libslic3r/Utils.hpp"     // Slic3r::data_dir
#include <ctime>
```

Add a file-local helper above `AsyncSliceProcess`:

```cpp
// Human-readable local clock time, e.g. "2:14 PM". Falls back to empty on failure.
static std::string local_clock_string()
{
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32] = {};
    if (std::strftime(buf, sizeof(buf), "%I:%M %p", &tm) == 0)
        return std::string();
    // Trim a leading zero ("02:14 PM" -> "2:14 PM").
    std::string s(buf);
    if (s.size() > 1 && s[0] == '0')
        s.erase(s.begin());
    return s;
}

static void record_slice(const SliceResult& r)
{
    RecentSliceEntry e;
    e.when      = local_clock_string();
    e.source    = r.source;
    e.outputs   = r.outputs;
    e.ok        = r.ok;
    e.exit_code = r.code;
    const std::string path =
        (fs::path(Slic3r::data_dir()) / "bgslice_recent.json").string();
    append_recent(path, e, 15);
}
```

In `AsyncSliceProcess::OnTerminate`, record before invoking the callback:

```cpp
        SliceResult res = finalize_outputs(m_job.target_file, static_cast<long>(status));
        cleanup_temp();
        record_slice(res);
        if (m_cb) m_cb(res);
        delete this;
```

Do the same in `AsyncSliceProcess::fail` (set `res.source = m_job.target_file;` then
`record_slice(res);` before the callback), so launch failures are also logged.

- [ ] **Step 4: Build to verify it compiles**

Run: `cmake --build build --config Release --target libslic3r_gui -- -m -p:CL_MPCount=3`
Expected: compiles clean (no link needed yet).

- [ ] **Step 5: Commit**

```bash
git add src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.hpp src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.cpp
git commit -m "feat(bgslice): record every slice (source -> outputs) to the recent store"
```

---

## Task 4: `BgTrayAgent` (Windows-only tray icon + recent submenu)

**Files:**
- Create: `src/slic3r/GUI/BackgroundSlice/BgTrayAgent.hpp`, `.cpp`
- Modify: `src/slic3r/CMakeLists.txt:233-236` (add the two files near the other bgslice GUI sources)

Manual verification (GUI). Compile-checked here; behaviour checked in Task 9.

- [ ] **Step 1: Write the header**

Create `src/slic3r/GUI/BackgroundSlice/BgTrayAgent.hpp`:

```cpp
#pragma once

#include "BackgroundSliceRunner.hpp"                       // SliceResult
#include "libslic3r/BackgroundSlice/BgTrayMode.hpp"        // TrayIconMode

#include <string>
#include <wx/icon.h>

class wxTimer;
class wxTimerEvent;

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

class TrayAgentIcon;   // wxTaskBarIcon subclass, defined in the .cpp

// Persistent main-app notification-area presence for background slicing. Owned by
// MainFrame; lives for the app's lifetime. Windows-only in practice (the whole
// background-slice feature is Windows-first); the class compiles everywhere but only
// does anything under __WXMSW__.
class BgTrayAgent
{
public:
    BgTrayAgent();
    ~BgTrayAgent();

    // Re-read the preference and apply the current show/hide state.
    void refresh_from_config();

    // Warm-slice lifecycle hooks (called from run_warm).
    void on_slice_started(const std::string& source_name);
    void on_slice_finished(const SliceResult& r);

    // Menu actions (public so the icon's menu lambdas can reach them).
    void show_main_window();
    void slice_a_file();                    // file dialog -> run_warm
    void open_path(const std::string& p);   // open a file with its default app
    void reveal_path(const std::string& p); // select the file in Explorer

private:
    void apply_visibility();                // show/hide per tray_should_be_visible
    void set_tooltip(const wxString& text);
    void on_grace_timeout(wxTimerEvent&);

    TrayIconMode   m_mode = TrayIconMode::Always;
    bool           m_slicing = false;
    wxIcon         m_img;
    TrayAgentIcon* m_icon = nullptr;
    wxTimer*       m_grace = nullptr;       // hides the icon after a slice in OnlyWhileSlicing
    std::string    m_last_reveal;

    friend class TrayAgentIcon;
};

}}} // namespace Slic3r::GUI::BackgroundSlice
```

- [ ] **Step 2: Write the implementation**

Create `src/slic3r/GUI/BackgroundSlice/BgTrayAgent.cpp`:

```cpp
#include "BgTrayAgent.hpp"
#include "BackgroundSliceRunner.hpp"

#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/GUI.hpp"            // desktop_open_any_folder
#include "slic3r/GUI/wxExtensions.hpp"  // append_menu_item, append_submenu
#include "libslic3r/BackgroundSlice/RecentSlices.hpp"
#include "libslic3r/AppConfig.hpp"
#include "libslic3r/Utils.hpp"          // Slic3r::var, data_dir

#include <boost/filesystem.hpp>
#include <boost/log/trivial.hpp>

#include <wx/taskbar.h>
#include <wx/timer.h>
#include <wx/menu.h>
#include <wx/bitmap.h>
#include <wx/filedlg.h>
#include <wx/utils.h>                   // wxLaunchDefaultApplication

namespace Slic3r { namespace GUI { namespace BackgroundSlice {

namespace fs = boost::filesystem;

// Hide the icon this long after a slice completes in OnlyWhileSlicing mode.
static constexpr int kGraceMs = 12000;

static std::string recent_json_path()
{
    return (fs::path(Slic3r::data_dir()) / "bgslice_recent.json").string();
}

// wxTaskBarIcon subclass that rebuilds its menu on demand from the agent's state.
class TrayAgentIcon : public wxTaskBarIcon
{
public:
    explicit TrayAgentIcon(BgTrayAgent* a) : m_agent(a) {}
    wxMenu* CreatePopupMenu() override;
private:
    // Build the "Recent slices" submenu from the on-disk store.
    wxMenu* build_recent_menu();
    BgTrayAgent* m_agent;
};

wxMenu* TrayAgentIcon::build_recent_menu()
{
    wxMenu* recent = new wxMenu();
    std::vector<RecentSliceEntry> entries = load_recent(recent_json_path());
    if (entries.empty()) {
        wxMenuItem* none = recent->Append(wxID_ANY, _L("No recent slices"));
        none->Enable(false);
        return recent;
    }
    for (const RecentSliceEntry& e : entries) {
        const wxString src_name = wxString::FromUTF8(fs::path(e.source).filename().string().c_str());
        wxString label = (e.ok ? "" : wxString(wxString::FromUTF8("\u2717 ")))   // ✗ on failure
                       + src_name;
        if (!e.when.empty())
            label += "  (" + wxString::FromUTF8(e.when.c_str()) + (e.ok ? ")" : " \u2014 failed)");

        wxMenu* job = new wxMenu();
        const std::string source = e.source;
        append_menu_item(job, wxID_ANY, _L("Open source") + ": " + src_name, "",
            [this, source](wxCommandEvent&) { m_agent->open_path(source); }, "", this);
        for (const std::string& out : e.outputs) {
            const wxString out_name = wxString::FromUTF8(fs::path(out).filename().string().c_str());
            const std::string outp = out;
            append_menu_item(job, wxID_ANY, _L("Open") + ": " + out_name, "",
                [this, outp](wxCommandEvent&) { m_agent->open_path(outp); }, "", this);
        }
        if (!e.outputs.empty() || !e.source.empty()) {
            const std::string reveal = e.outputs.empty() ? e.source : e.outputs.front();
            append_menu_item(job, wxID_ANY, _L("Reveal output folder"), "",
                [this, reveal](wxCommandEvent&) { m_agent->reveal_path(reveal); }, "", this);
        }
        append_submenu(recent, job, wxID_ANY, label, "");
    }
    return recent;
}

wxMenu* TrayAgentIcon::CreatePopupMenu()
{
    wxMenu* menu = new wxMenu();
    append_menu_item(menu, wxID_ANY, _L("Show OrcaSlicer"), "",
        [this](wxCommandEvent&) { m_agent->show_main_window(); }, "", this);
    append_menu_item(menu, wxID_ANY, _L("Slice a file in background…"), "",
        [this](wxCommandEvent&) { m_agent->slice_a_file(); }, "", this);
    append_submenu(menu, build_recent_menu(), wxID_ANY, _L("Recent slices"), "");
    menu->AppendSeparator();
    append_menu_item(menu, wxID_ANY, _L("Preferences…"), "",
        [](wxCommandEvent&) { wxGetApp().open_preferences(); }, "", this);
    return menu;
}

BgTrayAgent::BgTrayAgent()
{
    wxBitmap bmp(wxString::FromUTF8(Slic3r::var("OrcaSlicer_128px.png").c_str()), wxBITMAP_TYPE_PNG);
    if (bmp.IsOk())
        m_img.CopyFromBitmap(bmp);

    m_icon  = new TrayAgentIcon(this);
    m_grace = new wxTimer();
    m_grace->SetOwner(m_icon);
    m_icon->Bind(wxEVT_TIMER, &BgTrayAgent::on_grace_timeout, this);
    m_icon->Bind(wxEVT_TASKBAR_LEFT_DCLICK, [this](wxTaskBarIconEvent&) { show_main_window(); });
#ifdef __WXMSW__
    m_icon->Bind(wxEVT_TASKBAR_BALLOON_CLICK, [this](wxTaskBarIconEvent&) {
        if (!m_last_reveal.empty()) reveal_path(m_last_reveal);
    });
#endif

    refresh_from_config();
}

BgTrayAgent::~BgTrayAgent()
{
    if (m_grace) { m_grace->Stop(); delete m_grace; m_grace = nullptr; }
    if (m_icon)  { m_icon->RemoveIcon(); m_icon->Destroy(); m_icon = nullptr; }
}

void BgTrayAgent::refresh_from_config()
{
    // AppConfig::get(key) returns a string (there is no int overload); parse it.
    int index = 0;
    if (GUI::wxGetApp().app_config) {
        const std::string v = GUI::wxGetApp().app_config->get("bgslice_tray_icon");
        if (!v.empty()) {
            try { index = std::stoi(v); } catch (...) { index = 0; }
        }
    }
    m_mode = tray_mode_from_index(index);
    apply_visibility();
}

void BgTrayAgent::apply_visibility()
{
    if (m_icon == nullptr)
        return;
    const bool want = tray_should_be_visible(m_mode, m_slicing);
    if (want) {
        if (m_img.IsOk())
            m_icon->SetIcon(m_img, m_slicing ? _L("OrcaSlicer — slicing in background…")
                                             : _L("OrcaSlicer — background slicing available"));
    } else if (m_icon->IsIconInstalled()) {
        m_icon->RemoveIcon();
    }
}

void BgTrayAgent::set_tooltip(const wxString& text)
{
    if (m_icon && m_icon->IsIconInstalled() && m_img.IsOk())
        m_icon->SetIcon(m_img, text);
}

void BgTrayAgent::on_slice_started(const std::string& source_name)
{
    m_slicing = true;
    if (m_grace) m_grace->Stop();
    apply_visibility();   // reveals the icon in OnlyWhileSlicing; stays hidden in Never
    set_tooltip(wxString::Format(_L("Slicing %s…"), wxString::FromUTF8(source_name.c_str())));
}

void BgTrayAgent::on_slice_finished(const SliceResult& r)
{
    m_slicing = false;
    m_last_reveal = r.reveal_path;

    apply_visibility();   // reverts tooltip (Always) or keeps icon up briefly (OnlyWhileSlicing)
    set_tooltip(r.ok ? _L("OrcaSlicer — slice complete") : _L("OrcaSlicer — slice failed"));

#ifdef __WXMSW__
    if (m_icon && m_icon->IsIconInstalled())
        m_icon->ShowBalloon(
            r.ok ? _L("Background slice complete") : _L("Background slice failed"),
            wxString::FromUTF8(r.source_name.c_str()),
            kGraceMs,
            r.ok ? wxICON_INFORMATION : wxICON_ERROR);
#endif

    // In OnlyWhileSlicing mode, retire the icon after a grace period.
    if (m_mode == TrayIconMode::OnlyWhileSlicing && m_grace)
        m_grace->Start(kGraceMs, wxTIMER_ONE_SHOT);
}

void BgTrayAgent::on_grace_timeout(wxTimerEvent&)
{
    apply_visibility();
}

void BgTrayAgent::show_main_window()
{
    wxWindow* top = GUI::wxGetApp().GetTopWindow();
    if (top == nullptr)
        return;
    top->Show();
    if (wxTopLevelWindow* tlw = dynamic_cast<wxTopLevelWindow*>(top))
        tlw->Iconize(false);
    top->Raise();
    top->SetFocus();
}

void BgTrayAgent::slice_a_file()
{
    wxFileDialog dlg(nullptr, _L("Choose a model to slice in the background"), "", "",
                     "Models (*.stl;*.3mf)|*.stl;*.3mf|All files|*.*",
                     wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dlg.ShowModal() != wxID_OK)
        return;
    run_warm(&GUI::wxGetApp(), dlg.GetPath().ToUTF8().data());
}

void BgTrayAgent::open_path(const std::string& p)
{
    if (!p.empty() && fs::exists(p))
        wxLaunchDefaultApplication(wxString::FromUTF8(p.c_str()));
}

void BgTrayAgent::reveal_path(const std::string& p)
{
    if (!p.empty())
        desktop_open_any_folder(p);
}

}}} // namespace Slic3r::GUI::BackgroundSlice
```

- [ ] **Step 3: Register in CMake**

In `src/slic3r/CMakeLists.txt`, in the bgslice GUI block (after `BgTrayHost.hpp`, ~line 234):

```cmake
    GUI/BackgroundSlice/BgTrayAgent.cpp
    GUI/BackgroundSlice/BgTrayAgent.hpp
```

- [ ] **Step 4: Build to verify it compiles**

Run: `cmake --build build --config Release --target libslic3r_gui -- -m -p:CL_MPCount=3`
Expected: compiles clean.

- [ ] **Step 5: Commit**

```bash
git add src/slic3r/GUI/BackgroundSlice/BgTrayAgent.hpp src/slic3r/GUI/BackgroundSlice/BgTrayAgent.cpp src/slic3r/CMakeLists.txt
git commit -m "feat(bgslice): BgTrayAgent — persistent tray icon + recent-slices submenu"
```

---

## Task 5: Own the agent in MainFrame

**Files:**
- Modify: `src/slic3r/GUI/MainFrame.hpp:422` (near `m_taskbar_icon`)
- Modify: `src/slic3r/GUI/MainFrame.cpp` (construct after the frame is built; accessor)

- [ ] **Step 1: Add the member + accessor to the header**

In `MainFrame.hpp`, near `std::unique_ptr<wxTaskBarIcon> m_taskbar_icon;` (line 422), add:

```cpp
    std::unique_ptr<Slic3r::GUI::BackgroundSlice::BgTrayAgent> m_bg_tray_agent;
```

Add a forward declaration near the top of the `Slic3r::GUI` namespace in `MainFrame.hpp`:

```cpp
namespace BackgroundSlice { class BgTrayAgent; }
```

And a public accessor in the `MainFrame` class:

```cpp
    Slic3r::GUI::BackgroundSlice::BgTrayAgent* bg_tray_agent() { return m_bg_tray_agent.get(); }
```

- [ ] **Step 2: Construct it in MainFrame.cpp**

Add the include near the other GUI includes in `MainFrame.cpp`:

```cpp
#include "BackgroundSlice/BgTrayAgent.hpp"
```

At the end of the `MainFrame::MainFrame(...)` constructor body (after the frame is fully
built), add:

```cpp
#ifdef __WXMSW__
    // Persistent background-slice tray presence (visibility governed by the
    // "bgslice_tray_icon" preference). Windows-only for now.
    m_bg_tray_agent = std::make_unique<Slic3r::GUI::BackgroundSlice::BgTrayAgent>();
#endif
```

- [ ] **Step 3: Build to verify it compiles**

Run: `cmake --build build --config Release --target libslic3r_gui -- -m -p:CL_MPCount=3`
Expected: compiles clean.

- [ ] **Step 4: Commit**

```bash
git add src/slic3r/GUI/MainFrame.hpp src/slic3r/GUI/MainFrame.cpp
git commit -m "feat(bgslice): MainFrame owns the persistent tray agent (Windows)"
```

---

## Task 6: Warm path reports to the agent

**Files:**
- Modify: `src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.cpp:284-301` (`run_warm`)

- [ ] **Step 1: Route start/finish through the agent**

Add includes to `BackgroundSliceRunner.cpp`:

```cpp
#include "slic3r/GUI/MainFrame.hpp"
#include "BgTrayAgent.hpp"
```

Replace the body of `run_warm` with:

```cpp
void run_warm(GUI_App* app, const std::string& target_file)
{
    SliceJob job;
    if (!resolve_job_from_bundle(app, target_file, job))
        return;

    const std::string source_name = fs::path(target_file).filename().string();

    auto agent = [app]() -> BgTrayAgent* {
        MainFrame* mf = app ? app->mainframe : nullptr;
        return mf ? mf->bg_tray_agent() : nullptr;
    };

    if (BgTrayAgent* a = agent())
        a->on_slice_started(source_name);

    spawn_slice_async(job, [app, agent](const SliceResult& r) {
        if (BgTrayAgent* a = agent())
            a->on_slice_finished(r);

        // Keep the in-app notification too (useful when focused, and the sole
        // feedback when the tray mode is "Never").
        Plater* plater = app ? app->plater() : nullptr;
        if (plater == nullptr)
            return;
        NotificationManager* nm = plater->get_notification_manager();
        if (nm == nullptr)
            return;
        nm->push_notification(r.ok
            ? ("Background slice complete: " + r.source_name)
            : ("Background slice failed: " + r.source_name));
    });
}
```

(`GUI_App` exposes `MainFrame* mainframe` as a public member — `app->mainframe`, no parens.
Confirmed at `GUI_App.hpp:701`.)

- [ ] **Step 2: Build to verify it compiles**

Run: `cmake --build build --config Release --target libslic3r_gui -- -m -p:CL_MPCount=3`
Expected: compiles clean.

- [ ] **Step 3: Commit**

```bash
git add src/slic3r/GUI/BackgroundSlice/BackgroundSliceRunner.cpp
git commit -m "feat(bgslice): warm slices drive the tray agent (start/finish + balloon)"
```

---

## Task 7: Preference dropdown + default + live refresh

**Files:**
- Modify: `src/libslic3r/AppConfig.cpp:171-172` area (set_defaults)
- Modify: `src/slic3r/GUI/Preferences.cpp` (General page, near `item_single_instance` ~line 1636)

- [ ] **Step 1: Default the config key**

In `AppConfig::set_defaults()`, next to the `single_instance` default (~line 171), add:

```cpp
        if (get("bgslice_tray_icon").empty())
            set("bgslice_tray_icon", "0");   // 0 = Always while running
```

- [ ] **Step 2: Add the dropdown in Preferences**

In `Preferences.cpp`, where the General-page items are built (near `item_single_instance`,
~line 1636), add:

```cpp
    std::vector<wxString> BgTrayModes = { _L("Always while running"),
                                          _L("Only while slicing"),
                                          _L("Never") };
    auto item_bgslice_tray = create_item_combobox(
        _L("Background-slice tray icon"),
        _L("Show the background-slice icon in the notification area while OrcaSlicer is running, "
           "only while a background slice is active, or never."),
        "bgslice_tray_icon", BgTrayModes,
        [](wxString) {
            // Apply immediately to the live agent (no restart needed).
            if (MainFrame* mf = wxGetApp().mainframe)
                if (auto* a = mf->bg_tray_agent())
                    a->refresh_from_config();
        });
```

Then add it to the General page sizer exactly as the neighbouring items do (confirmed at
`Preferences.cpp:1644`, `g_sizer->Add(item_single_instance);`):

```cpp
    g_sizer->Add(item_bgslice_tray);
```

Add includes at the top of `Preferences.cpp` if not present:

```cpp
#include "MainFrame.hpp"
#include "BackgroundSlice/BgTrayAgent.hpp"
```

Note: this `create_item_combobox` overload
(`Preferences.hpp:88`, signature `(title, tooltip, param, vlist, std::function<void(wxString)> onchange, wiki_url)`)
writes the selected index to the config key itself via `create_item_combobox_base`; the
`onchange` callback only needs to push the change to the live agent.

- [ ] **Step 3: Build to verify it compiles**

Run: `cmake --build build --config Release --target libslic3r_gui -- -m -p:CL_MPCount=3`
Expected: compiles clean.

- [ ] **Step 4: Commit**

```bash
git add src/libslic3r/AppConfig.cpp src/slic3r/GUI/Preferences.cpp
git commit -m "feat(bgslice): Preferences dropdown for tray-icon visibility (live-applied)"
```

---

## Task 8: Full build + link

**Files:** none (integration build).

- [ ] **Step 1: Ensure no OrcaSlicer is running** (locks the exe → LNK1104)

Run (PowerShell): `Get-Process *orca* -ErrorAction SilentlyContinue | Stop-Process`
Only after confirming there is no unsaved work in an open instance.

- [ ] **Step 2: Full build**

Run: `cmake --build build --config Release --target ALL_BUILD -- -m -p:CL_MPCount=3`
Expected: exit 0, `orca-slicer.exe` relinked under `build/src/Release/`.

- [ ] **Step 3: Commit** (nothing to commit unless CMake caches changed; skip if clean)

---

## Task 9: Manual verification (Windows)

**Files:** none.

- [ ] **Step 1: Unit tests green**

Run: `ctest --test-dir build/tests/libslic3r -C Release -R BackgroundSlice --output-on-failure`
Expected: all `[BackgroundSlice]` cases pass (Tasks 1-2).

- [ ] **Step 2: Default mode (Always)**

Launch `build/src/Release/orca-slicer.exe`. Expect the Orca icon in the notification area.
Right-click → menu shows *Show OrcaSlicer*, *Slice a file in background…*, *Recent slices ▸*,
*Preferences…*. Double-click the icon → main window raises.

- [ ] **Step 3: Warm slice + recent entry**

Tray → *Slice a file in background…* → pick an STL. Expect tooltip "Slicing …", then a
completion balloon. Re-open *Recent slices ▸* → newest job at top; expand it → *Open source*,
*Open* (per g-code / sliced 3MF), *Reveal output folder*, each opening the right file/folder.

- [ ] **Step 4: Mode switches (live)**

Preferences → set *Background-slice tray icon* = *Only while slicing* → icon disappears while
idle; run a slice → icon appears, then hides ~12s after completion. Set = *Never* → no icon;
run a slice → no icon, but the in-app notification still fires. Set back to *Always* → icon
returns immediately. (No restart at any point.)

- [ ] **Step 5: Cold-start still records**

Close OrcaSlicer. Run `orca-slicer.exe --background-slice "C:\path\model.stl"` → transient
`BgTrayHost` icon + balloon as before. Re-open OrcaSlicer → that slice is in *Recent slices*.

- [ ] **Step 6: Final commit / notes**

If verification surfaced fixes, commit them. Update the memory note that the feature is
runtime-verified.

---

## Self-review notes

- **Spec coverage:** persistent icon (Tasks 4-5), 3-way pref + default + live apply (Task 7),
  recent list shared with cold start (Tasks 2-3), nested submenu (Task 4), BgTrayHost untouched
  (unchanged), unit tests for the two pure pieces (Tasks 1-2). All covered.
- **Assumptions resolved against source:** `GUI_App::mainframe` is a public member
  (`GUI_App.hpp:701`) → `app->mainframe`; General items add via `g_sizer->Add(...)`
  (`Preferences.cpp:1644`); the `create_item_combobox` onchange overload is `Preferences.hpp:88`.
- **One remaining runtime check:** confirm the MainFrame constructor has a clean tail point to
  construct the agent (Task 5) — if the ctor is large, place the construction just before its
  final `Show`/layout call; the agent only needs `data_dir()` + `app_config`, both ready early.
