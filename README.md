<p align="center">
  <img src=".github/readme/banner.gif" alt="CrashSlicer: real footage cycling through the path preview player, dual axis handles, snap ticks and the unit swap" width="100%">
</p>

<p align="center">
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases"><img alt="Version 2.4.0-v2" src="https://img.shields.io/badge/version-2.4.0--v2-f89939?style=flat-square"></a>
  <img alt="Windows, macOS, Linux" src="https://img.shields.io/badge/platform-Windows%20%7C%20macOS%20%7C%20Linux-2e2e2e?style=flat-square">
  <a href="https://github.com/OrcaSlicer/OrcaSlicer"><img alt="Based on OrcaSlicer 2.4.0-dev" src="https://img.shields.io/badge/based%20on-OrcaSlicer%202.4.0--dev-009688?style=flat-square"></a>
  <img alt="20 features" src="https://img.shields.io/badge/features-20-ffd27a?style=flat-square">
  <a href="https://blog.crashspace.org/facilities/orca-slicer-fork-feature-development-future-downloads-page/"><img alt="Made for CRASH Space" src="https://img.shields.io/badge/made%20for-CRASH%20Space-5588ff?style=flat-square"></a>
  <img alt="AGPL-3.0" src="https://img.shields.io/badge/license-AGPL--3.0-6cc785?style=flat-square">
</p>

<p align="center">
  <a href="#whats-new-in-240-v2">What's new</a> ·
  <a href="#the-features">Features</a> ·
  <a href="#see-it-in-action">See it in action</a> ·
  <a href="#path-preview-player">Path preview</a> ·
  <a href="#alignment-snapping">Alignment snapping</a> ·
  <a href="#transform-copy-and-paste">Transform copy and paste</a> ·
  <a href="#background-slicing">Background slicing</a> ·
  <a href="#part-stacking">Part stacking</a> ·
  <a href="#print-version-control">Version control</a> ·
  <a href="#animated-print-status">Print status</a> ·
  <a href="#all-in-preferences">Preferences</a> ·
  <a href="#download">Download</a> ·
  <a href="#building">Building</a> ·
  <a href="#roadmap">Roadmap</a>
</p>

<table>
<tr>
<td width="48%">
  <img src=".github/readme/hero.gif" alt="CrashSlicer: the path preview player orbiting a sliced Benchy, dual axis plane handles, snap ticks lining up a copy, and the unit swap" width="100%">
</td>
<td>

### <img src=".github/readme/icon.png" width="36" align="top" alt=""> OrcaSlicer, with the features CRASH Space wanted

CrashSlicer is a fork of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) built for
[CRASH Space](https://blog.crashspace.org), the Los Angeles hackerspace. It bundles the
features I've been building for the slicer into one ready-to-run build, so members (and
anyone else) can use them without waiting for each one to land upstream.

Play back a toolpath like a video, drag objects along two axes at once, snap copies into
place, star the settings you always touch, and watch your printer's status animate.
Everything else is the OrcaSlicer you already know: same profiles, same printers.

It ships with a CRASH Space theme and icon, and community default profiles.

</td>
</tr>
</table>

<p align="center">
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download CrashSlicer 2.4.0-v2" src="https://img.shields.io/badge/Download%20CrashSlicer-2.4.0--v2-f89939?style=for-the-badge&logo=github&logoColor=white" width="520"></a>
</p>
<p align="center">
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download for Windows" src="https://img.shields.io/badge/Windows-Download-0078d4?style=for-the-badge&logo=windows&logoColor=white" width="240"></a>
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download for macOS" src="https://img.shields.io/badge/macOS-Download-2e2e2e?style=for-the-badge&logo=apple&logoColor=white" width="240"></a>
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download for Linux" src="https://img.shields.io/badge/Linux-Download-e95420?style=for-the-badge&logo=linux&logoColor=white" width="240"></a>
</p>

> [!NOTE]
> CrashSlicer is a beta and isn't affiliated with the OrcaSlicer team. Features marked
> *In review* are being tidied up to offer upstream; *In progress* ones are new in 2.4
> and still changing, and *New in v2* ones arrived in 2.4.0-v2. Found a bug? [Open an issue](https://github.com/Theo-Erickson/CrashSlicer/issues).

## What's new in 2.4.0-v2

| | |
|---|---|
| **Alignment snapping** | Objects snap to each other's edges and centers while you drag, with guides, spacing badges and click-to-place targets |
| **Transform copy and paste** | Copy an object's position, rotation, scale, size or mirroring and paste it onto another, with an eyedropper to pick from the scene |
| **Background slicing** (Windows) | Right-click a model in Explorer and slice it without opening the app; a tray icon keeps your recent slices |
| **Arrange animation** | After an auto-arrange, objects glide into their new places instead of jumping |
| **Its own name** | Installs as **CrashSlicer**, next to OrcaSlicer instead of over it |

## What's new in 2.4

| | |
|---|---|
| **Path preview player** | Play, pause, scrub and step the toolpath preview, with an orbiting camera and a beta animation export |
| **Dual axis move and scale** | Plane handles move or scale an object along two axes while the third stays put |
| **Plate position snapping** | Snap to the plate's center, center lines and edges, with guides while you drag |
| **Quick position shift ticks** | Ticks at 1x, 2x and 3x an object's size, for lining up copies |
| **User model library** | Add your go-to parts (holders, brackets, adapters) from a right-click menu |
| **Animated splash screen** | 9 animated themes, from Circuit to Techs-alotl |
| **Part stacking** (alpha) | Stack copies in Z with generated blockers and supports to fit more on a plate |
| **3 new print states** | Bed leveling, Error pause and Heating join the animated print status icons |

## The features

```mermaid
%%{init: {'theme':'base','themeVariables':{'pie1':'#f89939','pie2':'#ffd27a','pie3':'#5588ff','pie4':'#009688','pie5':'#8a8f98','pieTitleTextColor':'#8a8f98','pieLegendTextColor':'#8a8f98','pieSectionTextColor':'#141414','pieStrokeColor':'#141414','fontFamily':'Segoe UI, sans-serif'}}}%%
pie showData
    title 20 features, by status
    "New in v2" : 4
    "In review" : 7
    "In progress (new in 2.4)" : 6
    "Researching" : 1
    "Alpha" : 1
    "On hold" : 1
```

| Feature | What it does | Status |
|---|---|---|
| **Alignment snapping** | Objects snap to each other's edges, centers and sides while dragging, can keep a row's spacing, and show click-to-place targets. A magnet button on the toolbar holds its settings ([more](#alignment-snapping)) | New in v2 |
| **Transform copy and paste** | A Transform clipboard in the Move, Rotate and Scale panels, per component or whole, with an eyedropper ([more](#transform-copy-and-paste)) | New in v2 |
| **Background slicing** | *Slice in background with CrashSlicer* in the Windows Explorer right-click menu, with a printer, process and filament picker and a tray icon ([more](#background-slicing)) | New in v2 |
| **Arrange animation** | Objects glide into place after an auto-arrange, with the motion set in Preferences ([more](#arrange-animation)) | New in v2 |
| **Path preview player** | A floating playback bar for the toolpath preview: play, pause, scrub, step by layer or by move, speed, camera motion, and a beta animation export | In progress |
| **Dual axis move and scale** | Colored plane handles (red YZ, green XZ, blue XY) move or scale across two axes while the third stays locked. Has its own Preferences page | In progress |
| **Plate position snapping** | Snap objects to the plate's center, its center X or Y line, or its edges, with guides while dragging. Each target can be switched off | In progress |
| **Quick position shift ticks** | Gray ticks at 1x, 2x and 3x an object's bounding box, for lining up copies. The snap distance is a setting | In progress |
| **User model library** | A right-click menu that adds models from a folder you choose | In progress |
| **Animated splash screen** | 9 animated splash themes, plus the classic splash and *Match print status theme* | In progress |
| **Part stacking** | Stacks copies along Z with generated blockers and supports. Trades some surface quality and risk for a fuller plate | Alpha |
| **Favorites panel** | Star any process setting to pin it to a Favorites tab, grouped by category, with jump-to links | In review |
| **Alt unit display** | Hold <kbd>Alt</kbd> to see sizes in the other unit system, and add a key to make the switch stick ([how it works](#alt-unit-display)). Upstream as [OrcaSlicer#13168](https://github.com/OrcaSlicer/OrcaSlicer/pull/13168) | In review |
| **Slice settings history** | Saves a settings snapshot on every slice, so you can browse, diff and restore them, with per-extruder filament breakdowns | In review |
| **Animated print status** | Looping animated icons for 15 printer states, in 12 themes | In review |
| **Animated tab icons** | Hover, press, ripple and fill animations on the top tabs | In review |
| **Transform tool cycling** | <kbd>Space</kbd> and <kbd>Shift</kbd>+<kbd>Space</kbd> cycle Move, Rotate and Scale | In review |
| **Local version control** | A History tab that keeps 3MF snapshots of each project you can roll back to ([more](#print-version-control)) | In review |
| **New infill patterns** | Experimental fills for strength-to-weight and flexible filaments | Researching |
| **UI color settings** | Pick the interface's accent color, with light and dark variants | On hold |

Every feature has its own settings in Preferences ([see which](#all-in-preferences)).

The full write-up, with every feature's screenshots and changelog, is on the
[CRASH Space blog](https://blog.crashspace.org/facilities/orca-slicer-fork-feature-development-future-downloads-page/).

## See it in action

Every clip is the real app, recorded while building each feature.

<table>
<tr>
<td align="center"><img src=".github/readme/clip_relative_snap.gif" width="400" alt="Dragging a cube beside a nut: it snaps edge to edge, and the alignment targets show where else it could go"><br><b>Alignment snapping</b>: edges, centers and targets</td>
<td align="center"><img src=".github/readme/clip_arrange_glide.gif" width="400" alt="Objects gliding along arcs into their arranged places"><br><b>Arrange animation</b>: glide, don't jump</td>
</tr>
<tr>
<td align="center"><img src=".github/readme/clip_path_preview.gif" width="400" alt="The path preview player drawing a Benchy's toolpath while the camera orbits"><br><b>Path preview</b>: play the toolpath back</td>
<td align="center"><img src=".github/readme/clip_dual_axis.gif" width="400" alt="Dragging a Benchy by its red, green and blue plane handles"><br><b>Dual axis</b>: drag on a plane, not a line</td>
</tr>
<tr>
<td align="center"><img src=".github/readme/clip_snap_ticks.gif" width="400" alt="Ticks at multiples of a Benchy's size, lining up a copy"><br><b>Snap ticks</b>: line copies up one size apart</td>
<td align="center"><img src=".github/readme/clip_plate_snap.gif" width="400" alt="A Benchy snapping to the plate's center and edges"><br><b>Plate snapping</b>: center, center lines and edges</td>
</tr>
<tr>
<td align="center"><img src=".github/readme/clip_unit_swap.gif" width="400" alt="The scale panel switching between millimeters and inches"><br><b>Unit swap</b>: mm and inches, one key away</td>
<td align="center"><img src=".github/readme/clip_favorites.gif" width="400" alt="Starring process settings and opening the Favorites tab"><br><b>Favorites</b>: star the settings you always change</td>
</tr>
</table>

<p align="center">
  <img src=".github/readme/clip_tab_icons.gif" width="851" alt="The top tabs animating on hover and click"><br>
  <sub>The animated tab icons.</sub>
</p>

<p align="center">
  <img src=".github/readme/screenshot_slice_history.jpg" width="860" alt="Slice settings history comparing two slices side by side"><br>
  <sub>Slice settings history: every slice keeps its settings, so you can diff two and restore either.</sub>
</p>

<table>
<tr>
<td align="center" width="50%"><img src=".github/readme/screenshot_user_models.jpg" alt="The right-click user model menu listing models from a folder"><br><sub>The user model library</sub></td>
<td align="center" width="50%"><img src=".github/readme/screenshot_favorites.jpg" width="300" alt="The Favorites tab with starred settings grouped by category"><br><sub>The Favorites tab</sub></td>
</tr>
</table>

## Path preview player

Slice, open **Preview**, and click the player button in the corner of the view
(right-click it to move it or change its look).

<p align="center">
  <img src=".github/readme/screenshot_path_player.jpg" width="860" alt="The path preview player under a sliced Benchy, with the timeline, layer counter and transport buttons">
</p>

| | |
|---|---|
| **Modes** | *XY path* draws every move in a layer before the next; *Layers* builds up one layer at a time |
| **Speed** | 0.125x to 8x, or a custom speed |
| **Transport** | First and last layer, step back and forward, play and pause, and a scrubber over the whole print |
| **Camera** | Orbit (horizontal rotation), pitch (vertical tilt) and rise (Z tracking), each with its own speed, optionally scaled with the playback rate |
| **Export** (beta) | PNG sequence, animated GIF, MP4 (with FFmpeg) or a screen recording, with resolution presets, a watermark and a print-info overlay |

<details>
<summary><b>The export dialog</b></summary>

<p align="center">
  <img src=".github/readme/screenshot_path_export.jpg" width="640" alt="The animation export dialog with its four tabs and a live preview">
</p>

Exports render frames as fast as the GPU allows rather than in real time. While one runs,
the main view is busy, so let it finish before you keep working.

</details>

## Alignment snapping

Drag an object near another and it snaps into line with it: edge to edge, center to center,
or touching. Green guides show what it lined up with, and when objects sit in a row a badge
shows the spacing, so the next one can continue the row at the same gap.

<table>
<tr>
<td align="center" width="60%"><img src=".github/readme/clip_relative_snap.gif" alt="A cube snapping beside a nut, with dashed green alignment targets around the other objects"><br><sub>With <b>Show alignment targets</b> on, the dashed boxes are places the selected object can go: click one to place it there</sub></td>
<td align="center"><img src=".github/readme/screenshot_relative_snap_settings.png" width="290" alt="The snapping panel under the magnet toolbar button: preset, targets, sensitivity, strength, alignment types, guide colors and suppress key"><br><sub>The magnet button's panel, in Advanced mode</sub></td>
</tr>
</table>

| Setting | What it does |
|---|---|
| **Preset** | Everything, None or a mix in between; changing a box below makes it *Custom* |
| **Show alignment targets** | Outlines every spot that would line the selected object up with another, to click to place |
| **Sensitivity** and **Strength** | How close, in pixels, an object has to come before it snaps, and how firmly it holds |
| **Edge**, **Center**, **Contact** | Which alignments it snaps to |
| **Fixed gap** | Snap a set distance apart, rather than touching |
| **Propagate spacing (row)** | Carries a row's spacing on to the next object |
| **Guide colors** | The alignment line, the ghost box and the spacing badge |
| **Suppress key** | Hold it (<kbd>Alt</kbd> by default) while dragging to switch snapping off for that drag |

*Simple mode* keeps only the on/off switch and the preset. To leave one object out of
snapping, untick **Enable snap alignment** in its right-click menu; the choice is saved in
the project.

## Transform copy and paste

Copy one object's transform and paste it onto another: all of it, or just its position,
rotation, scale, size or mirroring.

<table>
<tr>
<td align="center" width="50%"><img src=".github/readme/clip_transform_clipboard.gif" alt="Copying one object's rotation from the Transform clipboard and pasting it onto another"><br><sub>Copy a rotation, select another object, paste</sub></td>
<td align="center" width="50%"><img src=".github/readme/clip_eyedropper.gif" alt="The eyedropper: hovering objects highlights them, and clicking one applies its transform to the selection"><br><sub>The eyedropper: pick a donor in the scene</sub></td>
</tr>
</table>

<table>
<tr>
<td align="center" width="40%"><img src=".github/readme/screenshot_transform_clipboard.png" alt="The Transform clipboard dropdown with Position, Rotation, Scale %, Size mm and Mirror rows, Held from, and the Whole transform buttons"></td>
<td>

The **Transform clipboard** sits in the Move, Rotate and Scale panels. The current tool's
row is always showing; open the dropdown for the rest:

- **Position, Rotation, Scale %, Size mm and Mirror**: a copy and a paste button each. The
  held value shows as X, Y and Z chips, and switching a chip off leaves that axis alone on
  paste.
- **Whole transform**: copy and paste everything at once.
- **Pick apply**: click another object in the scene to copy its transform onto the selection.
- **Copy from**: click an object to load the clipboard without pasting.
- **Held from** names the object it came from. Each paste is one undo step.

The eyedropper highlights what it can pick in green, names it by the cursor, and says why
when it can't. Hold <kbd>Alt</kbd> to pick a single part instead of the whole object.

</td>
</tr>
</table>

## Background slicing

On Windows, right-click an `.stl` or `.3mf` in Explorer and choose **Slice in background
with CrashSlicer**. A small picker asks for the printer, process and filament (filled in with
the last ones you used), and the slice runs without opening the main window. The output
lands in a folder named after the model, next to it.

<p align="center">
  <img src=".github/readme/clip_background_slice.gif" width="640" alt="Right-clicking Mushroom.stl in Explorer, choosing a printer and filament in the picker, and the slice finishing into a Mushroom folder"><br>
  <sub>From right-click to G-code, without the main window.</sub>
</p>

<table>
<tr>
<td align="center" width="50%"><img src=".github/readme/screenshot_background_slice_picker.png" alt="The Slice in background picker with its printer list open"><br><sub>The picker lists your printers, processes and filaments</sub></td>
<td align="center" width="50%"><img src=".github/readme/screenshot_background_slice_done.png" alt="Slice complete, with Open output folder, and the new Mushroom folder in Explorer"><br><sub>Done: open the output folder, or close</sub></td>
</tr>
</table>

The tray icon shows progress, and its menu keeps your **recent slices** (open the source or
reveal the output), **Slice a file in background…** and **Open CrashSlicer**. When it shows
is set by **Background-slice tray icon** in Preferences: only while slicing, whenever
CrashSlicer is open, or from launch until you remove it. The Explorer entry is registered
each time CrashSlicer starts.

> [!NOTE]
> Background slicing is Windows only for now.

## Arrange animation

After **Arrange**, objects glide to their new places instead of jumping there. Under
**Preferences → Control → Behaviour** you pick the motion: the easing (such as overshoot),
the path (such as an arc), whether objects move together or staggered, and the duration,
overshoot, path amount and stagger. Untick **Animate objects into place when arranging** to
turn it off.

<p align="center">
  <img src=".github/readme/screenshot_arrange_prefs.png" width="560" alt="The arrange motion settings in Preferences: interpolation, path, sequence, duration, overshoot, path amount and stagger">
</p>

## Alt unit display

Millimeters or inches, without opening Preferences:

| Do this | What happens |
|---|---|
| **Hold** <kbd>Alt</kbd> | Every size and position switches to the other unit system while you hold it, and the unit label glows light blue to show it's temporary. Let go and it switches back |
| **Hold** <kbd>Alt</kbd>, **then press** <kbd>U</kbd> | The switch sticks: it's saved as your **Units** setting in Preferences, so it's still there when you let go and next time you open the app |

> [!NOTE]
> That's the key in this build. In the version offered upstream
> ([OrcaSlicer#13168](https://github.com/OrcaSlicer/OrcaSlicer/pull/13168), branch
> `AltUnitDisplayImprovements`) the switch sticks with <kbd>Shift</kbd> instead: hold
> <kbd>Alt</kbd>, press <kbd>Shift</kbd>.

<table>
<tr>
<td align="center" width="50%"><img src=".github/readme/screenshot_unit_temp.jpg" alt="Holding Alt: the Size row shows inches with a glowing label while Preferences still says Metric"><br><sub>Holding <kbd>Alt</kbd>: inches for now, Preferences still says Metric</sub></td>
<td align="center" width="50%"><img src=".github/readme/screenshot_unit_perm.jpg" alt="After Alt and U: the Units preference has switched to Imperial"><br><sub>Adding <kbd>U</kbd>: the Units preference itself switches</sub></td>
</tr>
</table>

## Part stacking

Right-click an object and choose **Stack Objects** to print copies on top of each other.
CrashSlicer puts a thin separator disc between each copy and fills a breakaway gap above
each disc with support interface material, so every copy peels off on its own once it's
printed. Tree supports hold the discs up between objects.

<table>
<tr>
<td align="center" width="50%"><img src=".github/readme/screenshot_stacking_dialog.jpg" alt="The Stack Objects dialog with copies, separator and breakaway settings and a diagram of the stack"><br><sub>The Stack Objects dialog</sub></td>
<td align="center" width="50%"><img src=".github/readme/screenshot_stacking_assembly.jpg" alt="Three Benchys stacked in Z on separator discs, listed as one stack assembly in the object list"><br><sub>Three copies, one stack assembly</sub></td>
</tr>
<tr>
<td align="center"><img src=".github/readme/screenshot_stacking_preview.jpg" alt="Part stacking's sliced preview: copies stacked in Z with supports between them"><br><sub>Sliced</sub></td>
<td align="center"><img src=".github/readme/screenshot_stacking_real.jpg" width="300" alt="A real stacked print off a Bambu Lab P1S"><br><sub>And off a Bambu Lab P1S</sub></td>
</tr>
</table>

| Setting | What it sets |
|---|---|
| **Number of copies** | How many to stack. **Max** fits as many as the printer's height allows, and **Fill Bed** repeats the stack across the plate |
| **Separator thickness** | The disc between copies, in layers |
| **Breakaway gap** | The support interface layers above each disc that let a copy peel off |
| **Separator size** | How far the disc reaches past the object, as a multiple of its size |
| **Base separator** | An optional wider disc on the build plate, with its own size |
| **Separator type** | **Disc** (simple, least material) · **Bounding box** (for boxy objects) · **Object silhouette** (a flattened copy of the shape: best fit, more material) · **Perimeter ring** (least material, less stable) |
| **Support objects** | Off: only the breakaway gaps get support. On: the objects themselves too, for big overhangs |

> [!WARNING]
> Part stacking is an alpha. Stacked copies trade some surface quality on their
> undersides, and a failure partway up costs every copy above it.

## Print version control

The **History** tab keeps every project you've opened, with its path and when you last
used it, under **Projects** and **G-code Files**. Pick one and its **VCBackups** are listed
underneath: 3MF snapshots taken as you work, with when each was saved.

<table>
<tr>
<td align="center" width="40%"><img src=".github/readme/clip_version_control.gif" alt="Picking a project in the History tab and scrolling its VCBackups"><br><sub>Browsing a project's backups</sub></td>
<td>

- **VCBackup now** takes a snapshot on the spot.
- **Restore this VCBackup** opens a snapshot; **Delete VCBackup** and **Delete all
  VCBackups** tidy up.
- **Open Folder** shows the project on disk, and **Remove Entry** or **Clear All** trims
  the list.
- Coming: a **Backup Storage Location** menu, to move the backup folder somewhere else.

</td>
</tr>
</table>

<p align="center">
  <img src=".github/readme/screenshot_version_control.png" width="860" alt="The History tab: projects at the top, and the selected project's VCBackups below with restore and delete buttons">
</p>

## Animated print status

The slicing and printing status in the corner animates, in the theme of your choice.
These are the theme files themselves, from
[`resources/images/print_status/gifs/themes/`](resources/images/print_status/gifs/themes):

| Theme | Slicing | Printing | Finished | Failed |
|---|:-:|:-:|:-:|:-:|
| **Circuit** | <img src="resources/images/print_status/gifs/themes/Circuit/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Circuit/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Circuit/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Circuit/status_failed.gif" width="32"> |
| **Synthwave** | <img src="resources/images/print_status/gifs/themes/Synthwave/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Synthwave/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Synthwave/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Synthwave/status_failed.gif" width="32"> |
| **Deep Sea** | <img src="resources/images/print_status/gifs/themes/Deep%20Sea/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Deep%20Sea/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Deep%20Sea/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Deep%20Sea/status_failed.gif" width="32"> |
| **Retro Gaming** | <img src="resources/images/print_status/gifs/themes/Retro%20Gaming/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Retro%20Gaming/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Retro%20Gaming/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Retro%20Gaming/status_failed.gif" width="32"> |
| **Fantasy** | <img src="resources/images/print_status/gifs/themes/Fantasy/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Fantasy/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Fantasy/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Fantasy/status_failed.gif" width="32"> |
| **Techs-alotl** | <img src="resources/images/print_status/gifs/themes/Techs-alotl/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Techs-alotl/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Techs-alotl/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Techs-alotl/status_failed.gif" width="32"> |
| **Splatter** | <img src="resources/images/print_status/gifs/themes/Splatter/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Splatter/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Splatter/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Splatter/status_failed.gif" width="32"> |
| **Bambu** | <img src="resources/images/print_status/gifs/themes/Bambu%20Theme/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Bambu%20Theme/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Bambu%20Theme/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Bambu%20Theme/status_failed.gif" width="32"> |
| **Prusa** | <img src="resources/images/print_status/gifs/themes/Prusa%20Theme/status_slicing.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Prusa%20Theme/status_running.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Prusa%20Theme/status_finish.gif" width="32"> | <img src="resources/images/print_status/gifs/themes/Prusa%20Theme/status_failed.gif" width="32"> |

Each theme covers 15 states: idle, slicing, sliced, sending, preparing, heating, bed
leveling, calibrating, printing, filament change, paused, error pause, finished, failed and
offline. Pick one under **Print Status Customization** in Preferences, which also sets the splash screen when
it's on *Match print status theme*.

<details>
<summary><b>The 9 splash themes</b></summary>

Circuit · Makerspace · CRASH Space · Synthwave · Cyberpunk · Deep Sea · Retro Gaming ·
Fantasy · Techs-alotl. Choose one in Preferences, where a live preview plays it; the choice
is saved as `app/splash_theme`.

</details>

## All in Preferences

Every feature can be tuned or switched off. Most live on two new Preferences tabs, and
the rest are set where you use them:

| Where | Section | Features |
|---|---|---|
| **General** | Units | Metric or Imperial, the same setting <kbd>Alt</kbd>+<kbd>U</kbd> changes |
| | Background-slice tray icon | When the background slicing tray icon shows |
| **Control** | Behaviour | Arrange animation: on or off, easing, path, sequence, duration, overshoot, path amount, stagger |
| **Customization** | Tab Icons | The animated tab icons |
| | Splash Screen | Which splash theme plays, with a live preview |
| | Print Status Customization | The print status theme, and its icons |
| **Gizmo** | Plane Handles | Dual axis handles: position, shape, size and drag plane opacity |
| | Snap Ticks | Axis ticks (display, start multiplier, increment, tick count, opacity), which axes get them, and plate ticks (display, divisions, opacity, which edges) |
| Magnet toolbar button | Snapping panel | Alignment snapping: preset, targets, sensitivity, strength, alignment types, guide colors, suppress key |
| Object right-click menu | Enable snap alignment | Leaves one object out of snapping |
| Move, Rotate and Scale panels | Transform clipboard | Copy, paste and the eyedropper |
| Path preview player | Right-click its button · Camera motion | Where the player sits and how it looks · orbit, pitch and rise |
| Right-click menu | Quick Add: User Model Menu | The model folder and which file types show |
| Stack Objects dialog | | Every stacking setting, per stack |

<p align="center">
  <img src=".github/readme/screenshot_preferences_gizmo.jpg" width="760" alt="The Gizmo tab in Preferences: plane handle, snap tick, axis tick and plate tick settings"><br>
  <sub>The Gizmo tab: plane handles and snap ticks.</sub>
</p>

<details>
<summary><b>More of the settings</b></summary>

<table>
<tr>
<td align="center" width="50%"><img src=".github/readme/screenshot_dual_axis_settings.jpg" alt="Dual axis plane handle settings"><br><sub>Dual axis plane handles</sub></td>
<td align="center" width="50%"><img src=".github/readme/screenshot_plate_snap_prefs.jpg" alt="Plate snap target settings"><br><sub>Plate snap targets</sub></td>
</tr>
<tr>
<td align="center" colspan="2"><img src=".github/readme/screenshot_user_models_settings.jpg" width="560" alt="The user model library's settings: model folder and file types"><br><sub>The user model library's folder and file types</sub></td>
</tr>
</table>

</details>

## Download

<p align="center">
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download CrashSlicer 2.4.0-v2" src="https://img.shields.io/badge/Download%20CrashSlicer-2.4.0--v2-f89939?style=for-the-badge&logo=github&logoColor=white" width="520"></a>
</p>
<p align="center">
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download for Windows" src="https://img.shields.io/badge/Windows-Download-0078d4?style=for-the-badge&logo=windows&logoColor=white" width="240"></a>
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download for macOS" src="https://img.shields.io/badge/macOS-Download-2e2e2e?style=for-the-badge&logo=apple&logoColor=white" width="240"></a>
  <a href="https://github.com/Theo-Erickson/CrashSlicer/releases/latest"><img alt="Download for Linux" src="https://img.shields.io/badge/Linux-Download-e95420?style=for-the-badge&logo=linux&logoColor=white" width="240"></a>
</p>

Every download is on the [latest release page](https://github.com/Theo-Erickson/CrashSlicer/releases/latest).
Under **Assets**, pick the file for your system:

| System | File | Size |
|---|---|---|
| Windows | `CrashSlicer_Windows_Installer_…exe` (installer, recommended) · `…_portable.zip` (unzip and run `crash-slicer.exe`) · `…MSIX….msix` | 132 MB · 167 MB · 170 MB |
| macOS (universal, Apple Silicon and Intel) | `CrashSlicer_Mac_universal_….dmg` | 262 MB |
| Linux (Ubuntu 24.04) | `CrashSlicer_Linux_ubuntu_2404_….AppImage` (mark it executable, then run) | 132 MB |

Older builds, including the [2.4 beta](https://github.com/Theo-Erickson/CrashSlicer/releases/tag/Beta),
are on the [releases page](https://github.com/Theo-Erickson/CrashSlicer/releases).

> [!TIP]
> From 2.4.0-v2 the Windows installer installs **CrashSlicer** into its own folder, so it sits
> next to an OrcaSlicer install instead of replacing it. Both still read the same profiles
> folder, so your printers, filaments and processes carry over. Back up your OrcaSlicer
> folder first if you want to be able to go back.

<details>
<summary><b>First launch</b></summary>

The builds aren't code-signed, so:

- **Windows:** SmartScreen may say "Windows protected your PC". Click **More info → Run anyway**.
- **macOS:** right-click the app and choose **Open** the first time, or run
  `xattr -dr com.apple.quarantine /Applications/OrcaSlicer.app`.

</details>

## Building

CrashSlicer builds exactly like OrcaSlicer, from the `CrashSlicer-main` branch:

| On | Run |
|---|---|
| Windows | `build_release_vs2022.bat` |
| macOS | `./build_release_macos.sh` |
| Linux | `./build_linux.sh -dsi` |

The [OrcaSlicer build guide](https://www.orcaslicer.com/wiki) has the prerequisites for each.

<details>
<summary><b>Where each feature lives</b></summary>

Each feature started on its own branch, then merged into `CrashSlicer-main`:

| Feature | Branch | Code |
|---|---|---|
| Path preview player | `SlicePathPreviewTimelineFeature` | `src/slic3r/GUI/PathPreview*` |
| Dual axis, snap ticks | `DualAxisMoveAndScaleFeature` | |
| Part stacking | `PartStackingFeature` | |
| User model library | `RightClickMenuFrequentAddModelsFeature` | |
| Animated splash screen | `CustomSplashScreenFeature` | `src/slic3r/GUI/Splash/` |
| Favorites panel | `FavoritesTab` | `src/slic3r/GUI/Favorites*` |
| Alt unit display | `AltUnitDisplayImprovements` | |
| Slice settings history | `SliceHistory` | `src/slic3r/GUI/SliceHistory*` |
| Animated print status | `AnimatedPrintStatus` | `src/slic3r/GUI/PrintStatus*` |
| Animated tab icons | `AnimatedTabIcons` | `resources/images/tab_icon_gifs/` |
| Transform tool cycling | `TransformToolCyclingFeature` | |
| Transform copy and paste | `TransformCopyOptionsFeature` | |
| Alignment snapping | `RelativeAlignmentFeature` | |
| Arrange animation | `ArrangeSnapAnimationFeature` | |
| Background slicing | `ContextMenuOptionsFeature` | `src/slic3r/GUI/BackgroundSlice/` |
| Local version control | | `src/slic3r/GUI/HistoryPanel*`, `ProjectVCBackupManager*` |
| New infill patterns | `NewInfil` | |
| UI color settings | `TheoMain` | |

</details>

## Roadmap

- [x] Favorites panel, alt unit display, slice settings history
- [x] Animated print status and tab icons
- [x] Local version control
- [x] Path preview player with camera motion
- [x] Dual axis move and scale, plate snapping and snap ticks
- [x] User model library and animated splash screens
- [x] 2.4 beta builds for Windows, macOS and Linux
- [x] Preferences for every feature
- [x] Transform copy and paste, alignment snapping and arrange animation
- [x] Background slicing from the Windows right-click menu
- [x] 2.4.0-v2: installs as CrashSlicer
- [ ] A Backup Storage Location menu for version control
- [ ] Path preview export that leaves the main view free
- [ ] Part stacking out of alpha
- [ ] Background slicing on macOS and Linux
- [ ] Transform tool cycling that ignores text fields
- [ ] New infill patterns
- [ ] More UI color targets
- [ ] Offer the finished features upstream to OrcaSlicer

## Credits and license

CrashSlicer's features are by [Theo Erickson](https://github.com/Theo-Erickson), for
[CRASH Space](https://blog.crashspace.org), a 501(c)(3) hackerspace in Los Angeles.

It stands on [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) by SoftFever and its
contributors, which grew out of Bambu Studio, PrusaSlicer and Slic3r. Like them, it's under the
[GNU Affero General Public License v3](LICENSE.txt). The GIF export uses `gif.h` by Charlie
Tangora (public domain).
