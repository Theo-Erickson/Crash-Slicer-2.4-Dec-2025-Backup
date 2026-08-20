# Background Slice via Shell Context Menu — Design

**Date:** 2026-08-07
**Status:** Approved design, pending implementation plan
**Scope (v1):** Windows only

## Summary

Add a Windows Explorer right-click action on `.stl` and `.3mf` files —
**"Slice in background with OrcaSlicer"** — that slices the file without
opening the full application UI. A small quick-picker collects the printer and
process presets, then the work runs in the background under a notification-area
(tray) icon that reports progress and completion. Each job produces both a
`.gcode` file and a settings-laden sliced `.3mf`, written next to the source
file.

This feature is deliberately built on two pieces OrcaSlicer already has:

- A **headless slicing pipeline** (`--slice`) in `src/OrcaSlicer.cpp`, which
  already reports progress over a named pipe via `cli_callback_mgr` and returns
  coded exit statuses (`cli_errors`).
- **Single-instance / file-open routing** in
  `src/slic3r/GUI/InstanceCheck.cpp`, used to hand a file path to an
  already-running instance.

There is no tray/menu-bar icon today; that is net-new (`wxTaskBarIcon`, which
wxWidgets supports natively on Windows).

## User Flow

1. Right-click `foo.stl` or `foo.3mf` in Explorer →
   **"Slice in background with OrcaSlicer."**
2. A small **quick-picker** dialog appears: *Printer preset*, *Process preset*,
   and *Filament preset* dropdowns (pre-filled with last-used),
   **Slice** / **Cancel**.
3. The dialog closes; work moves to the **tray icon**. Tooltip shows
   `Slicing foo.stl — 47%`.
4. On finish: a **toast** notification `Sliced foo.stl — 42 g, 1h 18m`; the
   `.gcode` and sliced `.3mf` are written next to the source file.
   - Clicking the toast reveals the output in Explorer.
   - The tray item offers "open result in OrcaSlicer," which restores the
     window and loads the sliced `.3mf` into the **Preview tab**.

## Architecture

The slice runs as a **detached `orca-slicer.exe --slice …` child process** per
job (full isolation — an open project session is never touched; maximum reuse of
already-working CLI code). A **tray host** process owns the queue, the picker,
and the tray icon, and monitors child processes via the existing progress pipe.

### Components

Each component has one clear purpose and, where practical, is independently
testable.

#### 1. Shell integration (Windows registry)

- Register a verb under
  `HKCU\Software\Classes\SystemFileAssociations\.stl\shell\OrcaBackgroundSlice`
  (and the equivalent for `.3mf`), with command
  `orca-slicer.exe --background-slice "%1"`.
- **HKCU** (per-user) is used so no administrator elevation is required.
- Registered during install (NSIS) and controllable at runtime via a
  **Preferences toggle** that adds/removes the registry entries.
- The menu entry carries the OrcaSlicer icon.
- `.obj` / `.step` support is deferred to a later version.

#### 2. Launch flag `--background-slice <path>`

- Parsed early during startup (`src/slic3r/GUI/GUI_Init.cpp` /
  `src/OrcaSlicer.cpp`).
- Routes through the existing **InstanceCheck** IPC:
  - If an OrcaSlicer instance is already running, the path is sent to it tagged
    as a `bg-slice` request.
  - Otherwise, this process becomes the **tray host** and initializes the app
    **minimized to tray** — presets load normally, but no main window is shown.

#### 3. `BackgroundSliceManager` (new, GUI)

The coordinating "brain." Responsibilities:

- Maintains a **job queue**. Repeated right-clicks enqueue additional jobs.
- **Concurrency: default 2, configurable** in Preferences. The cap exists
  because each individual slice is already heavily multithreaded (TBB), so
  running unlimited slices in parallel oversubscribes the CPU and is slower
  overall.
- For each job: presents the quick-picker, then spawns a **detached
  `orca-slicer.exe --slice …`** child pointed at the chosen presets, with the
  output directory set to the source file's folder, and requesting **both**
  g-code and a sliced project `.3mf`.
- Listens on the existing `cli_callback_mgr` **progress pipe** for percent and
  status text.
- Contains two pure, unit-testable helpers:
  - **child-arg builder** — (source path, presets, output paths) → CLI argv.
  - **pipe-progress parser** — raw pipe messages → structured progress/status.

#### 4. `OrcaTaskBarIcon` (`wxTaskBarIcon` subclass)

- Reflects aggregate state: idle / slicing *N* / done / error.
- Tooltip shows current progress.
- Emits toast notifications on completion and failure.
- Right-click menu: *Open OrcaSlicer · Show last output · Clear completed ·
  Quit*.

#### 5. Preferences additions

- Enable/disable shell integration (writes/removes the registry entries).
- "Remember last presets" vs "always ask" in the quick-picker.
- Concurrency limit.
- Keep-resident-after-cold-slice.

## Output Files

Each job writes, next to the source file:

- `foo.gcode` — the sliced g-code.
- A sliced project **`.3mf`** with the chosen printer / process / filament
  presets embedded, so reopening it in OrcaSlicer restores the full setup.

**Collision guard:** if the *source itself is a `.3mf`*, writing `foo.3mf` would
overwrite the original. In that case the sliced project is written as
`foo (sliced).3mf`. A plain `.stl` source produces `foo.3mf` directly.

## Data Flow

```
right-click
  → shell verb
  → orca --background-slice "<path>"
  → InstanceCheck route (existing instance, or become tray host)
  → BackgroundSliceManager
  → quick-picker (printer + process + filament presets)
  → enqueue job
  → spawn detached `orca --slice …` child
  → progress pipe → tray icon updates
  → child exit → parse stats + exit code
  → toast + write .gcode and sliced .3mf
  → click actions (reveal folder / open in Orca)
```

## Error Handling

- **Slice failure** (unsliceable geometry, preset incompatibility): red tray
  state + toast `Failed to slice foo.stl: <reason>`; menu → *Show log*.
- **Child crash / error**: detected via the child's **exit code** (Orca CLI
  already returns coded errors via the `cli_errors` map).
- **Missing/locked source file**: toast, job dropped.
- **Picker Cancel**: aborts that single job; the rest of the queue continues.

## Lifecycle

- A **cold-launched tray host quits after the queue drains** (once the final
  toast is dismissed or times out).
- If OrcaSlicer was **already open**, the tray persists for the life of the app
  and background jobs never disturb the visible session.

## Testing

- **Unit tests:** child-arg builder, pipe-progress parser, queue state
  transitions.
- **Manual test matrix:**
  - Instance already running vs cold start.
  - Single job vs multiple queued/concurrent jobs.
  - Success vs slice-failure vs user-cancel.
  - Source `.stl` vs source `.3mf` (verify `.3mf` collision guard).

## Non-Goals (v1)

- macOS and Linux support (menu-bar status item / `.desktop` actions +
  `libappindicator` tray) — planned follow-ups.
- `.obj` / `.step` context-menu entries.
- Auto-send-to-printer on completion.
- Drag-multiple-files-onto-icon batch entry (multiple files are still supported
  via repeated right-clicks).
