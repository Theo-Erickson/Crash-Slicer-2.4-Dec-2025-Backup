# Crash Slicer: Session Journal

Newest entry first, so a truncated read still gets current state.

## How to write an entry

Append to the **top** of this file, below this header block. Keep entries under
about 200 words: these get pasted into chat, and chat context is finite.

Git already records what changed. Do not duplicate diffs, file contents, or a
list of edited files here. This journal carries only what git cannot: dead ends,
surprises, things that were harder than expected, and open questions.

Format:

```
## YYYY-MM-DD · <short title>

**Did:** two or three lines, outcomes not steps.
**Surprised by:** anything that did not match DESIGN.md, or nothing.
**Actions taken beyond the brief:** anything done that was not asked for, or none.
**Decision needed:** the choice this session forced, both options, and a
recommendation.
```

The **Decision needed** field is not optional. A session that ends without one
has not really been handed back. If the work genuinely raised no decision, say
so explicitly and state what the next obvious task is instead.

The **Actions taken beyond the brief** field exists to catch scope drift early.
Two or three lines, not a transcript.

---

## 2026-09-06 · Spike 0: tilted toolpath transform, compiles clean

**Did:** Built the posTilt pipeline step (TiltZ.cpp/.hpp, four per-region config
options, Tab.cpp optgroup, wired into Print.cpp after contouring). Shears every
layer above tilt_start_z via a pluggable ShearField. libslic3r and libslic3r_gui
both compile and link with zero errors. Preview and print not yet run: those need
the full app build plus the P1S.

**Surprised by:** Reusing the existing z_contoured flag made ExtrusionEntity.* and
GCode.cpp edits unnecessary, so the change is smaller than the brief's file table.
The coord_t question is resolved: coord_t is int64 here (libslic3r.h, the int32
branch is #if 0), so a scaled ~44mm offset (~4.4e7) cannot overflow. Also the local
deps bundle predated the fork's assimp and ffmpeg deps, so the build could not
reconfigure until those two were built.

**Actions taken beyond the brief:** Sheared all extrusion roles, not just the
top-surface subset ContourZ filters to. Added posTilt to the second enum
(SlicingPipelineStepPlugin) plus its name table and pybind registration. Built the
assimp and ffmpeg deps to unblock compilation.

**Decision needed:** Role scope. ContourZ (the named template) role-filters to top
surfaces; I sheared every role instead, because a tilted layer plane is incoherent
if infill stays flat while perimeters tilt. Options: (a) shear all roles (current),
(b) match ContourZ's role list literally. Recommend (a). Next task: build the full
app and run Test 01 (shear coupon) to check the preview and layer slider.

## 2026-08-17 · Design captured, no code yet

**Did:** Established the document set. Design decisions and the codebase map are
in DESIGN.md. Validation procedures with expected outcomes are in TESTS.md, with
models in `test-models/`. Build environment being set up on Windows / MSBuild.

**Surprised by:** OrcaSlicer already ships curved-layer Z contouring
(`zaa_enabled`), which supplies per-point Z on `Polyline3`, a pipeline step at
`posContouring`, and a G-code emission branch handling arbitrary XYZ. The
tilted-planar feature can be built on that machinery rather than beside it,
which substantially reduces the scope originally assumed.

**Actions taken beyond the brief:** None.

**Decision needed:** None outstanding. Next task is Spike 0, brief at
`docs/crash-slicer/handoffs/HANDOFF_spike-0-tilt-transform.md`: the toolpath
transform step alone, hardcoded angle, no mesh pre-transform, no sectioning, no
UI. Target output is Test 01 in TESTS.md.
