# Background-slice tray agent — persistent icon + recent-slices list

Date: 2026-08-24
Branch: `ContextMenuOptionsFeature`
Status: design approved, pending spec review

## Summary

The background-slice feature currently shows a notification-area (tray) icon **only**
during an app-closed `--background-slice` child process (`BgTrayHost`), which exits a
few seconds after the slice finishes. This adds a **persistent tray presence for the
running main application**: an icon that lives for the app's lifetime, indicates that
background slicing is available, gives quick access to background-slice actions, and —
the substantive new capability — carries a **recent-slices history** that maps each
source model (`.stl` / `.3mf`) to the g-code (and sliced `.3mf`) it produced.

Windows-only (matching the rest of the feature). macOS/Linux are out of scope.

## Goals

- A main-app tray icon whose visibility follows a new 3-way preference:
  `Always while running` (default) / `Only while slicing` / `Never`.
- A recent-slices list, persisted across runs and **shared** with the app-closed
  cold-start path, surfaced as a nested submenu that links source → outputs and lets
  the user open any file or reveal the folder.
- No regression to the existing cold-start (`BgTrayHost`) path or the warm path.

## Non-goals

- No genuine hover-preview panel (native tray menus have no status bar; the nested
  submenu is the chosen realization). May be revisited as a follow-up.
- No incremental slice progress (%): the slice runs in a separate process that only
  reports start and terminal exit. Tooltip shows "slicing…" and a balloon on done.
- No changes to macOS Dock icon behaviour.
- No unification of `BgTrayHost` (cold start) with the new agent — see Rationale.

## Architecture

Three pieces, all under `src/slic3r/GUI/BackgroundSlice/`:

### 1. `BgTrayAgent` (new `BgTrayAgent.cpp/.hpp`) — Windows-only

A wrapper around a `wxTaskBarIcon`, owned by `MainFrame`, living for the app's
lifetime. Holds:

- `TrayIconMode m_mode` — read from config (`Always` / `OnlyWhileSlicing` / `Never`).
- `bool m_slicing` — whether a warm background slice is currently in flight.
- The recent-slices list (loaded from disk; see piece 3).

Public surface (called from MainFrame / run_warm / Preferences):

- `void refresh_visibility()` — apply the current mode + slicing state (show/hide the
  icon). Called on construction and whenever the preference changes.
- `void on_slice_started(const std::string& source_name)` — set `m_slicing = true`,
  tooltip "Slicing <name>…", then `refresh_visibility()`. Visibility still obeys the
  mode via the pure helper: `OnlyWhileSlicing` reveals the icon, but `Never` keeps it
  hidden even during a slice (feedback then comes only from the in-app notification).
- `void on_slice_finished(const SliceResult& r)` — clear `m_slicing`, append to the
  recent store, show a completion balloon, then `refresh_visibility()` (which hides the
  icon after a grace period in `OnlyWhileSlicing` mode, or reverts to the idle tooltip
  in `Always` mode).

`CreatePopupMenu()` rebuilds the menu on demand from current state (see Menu below).

### 2. Pure visibility helper (in `BgTrayAgent.hpp` or a tiny header)

```cpp
enum class TrayIconMode { Always, OnlyWhileSlicing, Never };
bool tray_should_be_visible(TrayIconMode mode, bool slicing_active);
```

The entire show/hide rule as one pure function:
`Always → true`; `Never → false`; `OnlyWhileSlicing → slicing_active`.
Unit-tested with Catch2 (the GUI itself is not headlessly testable).

### 3. `RecentSlices` (new `RecentSlices.cpp/.hpp`) — pure-ish, testable

Persistence + accessors for the recent-slices history.

```cpp
struct RecentSliceEntry {
    std::string when;                 // human/ISO timestamp string
    std::string source;               // full path to the source .stl/.3mf
    std::vector<std::string> outputs; // full paths: g-code(s) + sliced .3mf
    bool ok = false;
    long exit_code = 0;
};
std::vector<RecentSliceEntry> load_recent(const std::string& json_path);
void append_recent(const std::string& json_path, const RecentSliceEntry& e,
                   size_t cap = 15);   // prepend newest, truncate to cap
```

Storage: `<datadir>/bgslice_recent.json`. JSON read-modify-write via the project's
existing JSON facility (nlohmann/`json.hpp`, as `BgPresetCache` already uses).
Unit-tested against a temp file (load empty/missing → {}, append + cap, round-trip).

## Data flow

`spawn_slice_async` (in `BackgroundSliceRunner.cpp`) is the single choke point every
slice funnels through (cold, warm, and the agent's own "Slice a file…"). Its
completion wrapper (currently `AsyncSliceProcess::OnTerminate → finalize_outputs →
on_done`) is extended to:

1. `finalize_outputs` now fills a structured `outputs` vector and the `source` path on
   `SliceResult` (today it only builds a flat `message` string). `message` stays for
   existing callers.
2. Immediately record the result to `bgslice_recent.json` via `append_recent`, **before**
   invoking `on_done`. This guarantees cold-start slices (app closed) are recorded and
   appear in the main app's list on next launch.
3. `on_done` fires as before. For the warm path, the callback also calls
   `MainFrame`'s agent `on_slice_finished(r)`.

`SliceResult` additions:
```cpp
std::string              source;    // full path to the source model
std::vector<std::string> outputs;   // full paths of produced files
```

## Menu (nested submenu)

Rebuilt each right-click from current state.

Idle (Always mode, nothing slicing):
```
Show OrcaSlicer
Slice a file in background…        → file dialog → run_warm(app, chosen_file)
Recent slices ▸
   cube.3mf   (2:14 PM) ▸
      Open source: cube.3mf
      Open g-code: cube.gcode
      Open sliced 3MF: cube (sliced).3mf
      Reveal output folder
   bracket.stl (1:52 PM) ▸  …
   ✗ portal.3mf (1:30 PM — failed)      (no children, or a single "Reveal folder")
   ── (empty state: a disabled "No recent slices" item)
─────────
Preferences…                        → open Preferences to the relevant page
```

Slicing: same, plus tooltip "Slicing <name>…"; the icon is revealed while slicing in
`OnlyWhileSlicing` mode (and stays hidden in `Never`).

Actions:
- **Show OrcaSlicer** / **double-click icon** → raise + restore the main window.
- **Open source / g-code / sliced 3MF** → open the file with the OS default app
  (`wxLaunchDefaultApplication`), guarded by existence check.
- **Reveal output folder** → `desktop_open_any_folder` (already used by `BgTrayHost`).
- Recent entries whose files no longer exist show the item disabled/greyed.

## Preferences

In `Preferences.cpp`, add a `create_item_combobox` (General page, near the other
startup/instance options):

- Title: "Background-slice tray icon"
- Options (index order): `Always while running` / `Only while slicing` / `Never`
- Config key: `bgslice_tray_icon` (integer index string, matching `default_page` /
  `use_inches` convention)
- On change: call the live agent's `refresh_visibility()` so the change takes effect
  immediately (no restart).

`AppConfig::set_defaults()`: `if (get("bgslice_tray_icon").empty()) set("bgslice_tray_icon", "0");`

## Wiring in MainFrame

- Add `std::unique_ptr<BgTrayAgent> m_bg_tray_agent;` (Windows-only) to `MainFrame`.
- Construct it after the frame is built; call `refresh_visibility()` once.
- Provide `BgTrayAgent* bg_tray_agent()` accessor so `run_warm` and Preferences reach it.
- Destroyed with the frame → icon removed when the app closes (satisfies "while
  OrcaSlicer is running").

## Warm path (`run_warm`) change

Currently pushes only a `NotificationManager` notification. New behaviour:
- On start: `agent->on_slice_started(source_name)`.
- On done: `agent->on_slice_finished(r)` **and** keep the existing in-app
  `NotificationManager` notification (useful when the window is focused, and it is the
  fallback feedback when mode == `Never`).

## Cold-start (`BgTrayHost`) — unchanged behaviour

`BgTrayHost` keeps its current transient icon + grace-timer + balloon. It runs when no
main app exists, so the preference does not gate it (you always get feedback for an
app-closed slice). Its slices are recorded to `bgslice_recent.json` via the shared
choke point in `spawn_slice_async`, so they appear in the main app's Recent list later.

## Rationale: why not unify BgTrayHost and BgTrayAgent

They target different lifecycles: `BgTrayHost` runs pre-main-loop with no `MainFrame`,
pumping its own `wxEventLoop`, and must exit the process when done. `BgTrayAgent` lives
inside the running app's main loop for the app's lifetime. Merging them would entangle
two lifecycles for the sake of a shared icon-load + one balloon call — a poor trade.
The small duplication (icon bitmap load, `ShowBalloon`) is accepted.

## Testing / verification

- **Unit (Catch2):** `tray_should_be_visible` truth table; `RecentSlices` load/append/cap
  round-trip against a temp JSON file. These run headlessly in CI.
- **Manual (Windows, requires a build):**
  1. Default (Always): open app → icon present; right-click shows menu; Recent slices
     populated from prior runs.
  2. Run a warm background slice → tooltip "slicing…", balloon on done, new entry at top
     of Recent with correct source→outputs, each link opens the right file.
  3. Switch preference to "Only while slicing" → icon disappears when idle, reappears
     during a slice, hides after grace.
  4. Switch to "Never" → no icon; a warm slice still notifies via the in-app toast.
  5. Cold-start slice (app closed) → transient `BgTrayHost` icon as before; then open the
     app and confirm that slice is in Recent.

## Backward compatibility

- New config key defaults to `Always`; absent key handled by `set_defaults`.
- `bgslice_recent.json` absent/invalid → treated as empty list, never fatal.
- `SliceResult` gains fields; existing `message` consumers unaffected.
- No change to `.3mf`/profile formats.
