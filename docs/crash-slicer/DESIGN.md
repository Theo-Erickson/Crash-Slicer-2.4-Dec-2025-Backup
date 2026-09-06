# Crash Slicer: Design

Closed decisions, the transform math, and a map of the OrcaSlicer internals this
feature touches. This document is the thing that should not have to be
rediscovered. If you find yourself grepping the codebase for something that
belongs here, add it here afterwards.

---

## 1. The problem

Target hardware is a stock Bambu Lab P1S: 3-axis CoreXY, fixed non-rotating bed,
fixed vertical nozzle. There is no 5-axis kinematics and no manual reorientation
of the part between sections.

Therefore the part stays fixed and the toolpath planes tilt. A model is split
into stacked sections. Each section is sliced with planar layers whose plane is
tilted relative to Z, at constant layer height. The user sets the tilt angle per
section.

Collision avoidance is by angle limit only. There is no geometric simulation of
the hotend against printed material.

---

## 2. Closed decisions

### 2.1 Shear, not rotation

**Decision:** the transform from slice space to machine space is a shear:

```
z_machine = z_slice + tan(theta) * (x*cos(phi) + y*sin(phi))
```

where `theta` is the section tilt and `phi` is the tilt azimuth. XY is untouched.

**Why.** Both shear and rotation produce the same family of tilted planes, so
both print the same part with the same layer orientation. They differ in four
ways, and shear wins all four on this hardware:

1. **Gap.** Shear holds the gap constant at `h` measured *vertically*. The nozzle
   is bolted vertical and squishes along that axis, so this is the axis that
   matters physically. Rotation holds `h` perpendicular to the plane, which means
   `h / cos(theta)` vertically: the nozzle sits too high and under-squishes.
2. **Flow.** Shear needs no compensation. The volume between two sheared planes
   over a given XY length is exactly `width * h * length`. Rotation needs a
   `1/cos(theta)` correction.
3. **Toolpath coordinates.** Shear moves only Z, which is exactly what
   `ExtrusionPath::polyline` (a `Polyline3`) can already carry. Rotation moves XY
   as a function of Z, and there is nowhere in the extrusion tree to put an XY
   delta. Rotation would need a new path type and a second emission branch.
4. **Slice-space wall angles.** Under shear, vertical walls stay vertical in
   slice space, so Orca's overhang detection, bridging, and support generation
   all see the truth. Under rotation every vertical wall leans by `theta` and
   Orca generates supports for a part that does not need them.

**Alternative rejected:** rotation (`R_y(theta)`). It is the correct choice for a
machine whose nozzle tilts with the plane. This one does not.

**The concession:** under shear the perpendicular bead spacing is `h*cos(theta)`
rather than `h`, so beads are slightly over-squished. At 20 degrees that is about
6 percent, which is on the good side of wrong.

### 2.2 Pre-transform the mesh, slice normally, transform toolpaths

**Decision:** three stages.

1. Cut the mesh at the section boundary planes.
2. Slice each section with the inverse shear composed into the slicing transform,
   so ordinary horizontal slicing in slice space yields tilted planes in machine
   space.
3. Apply the forward shear to the resulting toolpaths as per-point Z offsets, in
   a new pipeline step.

**Why.** Everything upstream of stage 3 (overhang detection, supports, bridging,
seams, cooling) then runs in slice space where "up" is still +Z, so all of it
stays correct with no modification. This is the pattern used by ZHAW RotBot /
ConicalSlicer and by belt-printer slicers.

**Alternative rejected:** modifying `TriangleMeshSlicer` to intersect the mesh
with tilted planes directly. Far higher risk, and it breaks every downstream
assumption that layers are horizontal.

**Alternative rejected:** an external post-processing script. Orca does not
auto-reload the preview after an external post-processor runs (see upstream issue
#7489), and in-slicer preview is a firm requirement.

### 2.3 Section boundaries are parallel to the layers below them

**Decision:** each section boundary plane is parallel to the layer planes of the
section *below* it. So the cut between section 1 (locked flat) and section 2 is
horizontal. If section 2 tilts 15 degrees, the cut between section 2 and section
3 is itself tilted 15 degrees.

**Why.** Each section then terminates on a surface that is flat in its own frame,
and the section above ramps onto it. Generalizes to N sections with no special
cases.

**Consequence, and it may be a free win:** in slice space, an upper section's
bottom face is tilted. Its first layers therefore come out as partial slivers
that grow from one edge, which in machine space reads as a staircase of tilted
layers ramping onto the flat top below. If this works in practice, the interface
problem needs no special handling at all. Test 03 in the validation sequence
exists to check this. If it produces voids, fall back to a thin flat adapter
layer at the base of each tilted section.

### 2.4 The displacement field is pluggable

**Decision:** the toolpath transform step takes a Z displacement function
`f(x, y)` rather than hardcoding shear.

**Why.** Shear is `f = tan(theta) * (x*cos(phi) + y*sin(phi))`. The RotBot conical
transform is `f = tan(theta) * |r - r0|`. A surface-fitted field is a third. All
three flow through the same pipeline step, the same `Polyline3`, and the same
G-code branch. Building the abstraction now costs nothing and makes conical
slicing a single additional function later.

### 2.5 Bottom section locked to 0 degrees

Non-negotiable on a fixed bed. The first layer must be flat on the plate. Enforce
in the UI, do not rely on the user.

### 2.6 Manual angles in v1, auto-derive later

**Decision:** the user sets the tilt angle. Auto-derivation is deferred.

**Why.** Auto-derivation cannot be debugged until everything underneath it works,
because a failed print would not distinguish a bad angle choice from a broken
transform. Store manual angles in fields an analyzer can later populate, so
nothing is wasted.

**Note on direction:** the eventual goal includes curved surfaces such as domes
with minimal stair stepping. Tilted planes give a dome flat facets, so that goal
is served by a *curved* displacement field, not by more sections. The interesting
analyzer is therefore "fit a displacement field to the top surface", which is
close to what the existing contouring code already does by ray-casting, not
"cluster surface normals into build directions".

---

## 3. Codebase map

Paths are relative to repo root. Line numbers were accurate at the time of
writing and may drift; treat them as strong hints, not addresses.

### 3.1 The mechanism this feature reuses

OrcaSlicer already ships curved-layer Z contouring (upstreamed from Theaninova's
GCodeZAA work, exposed in the UI as "Z contouring" under Quality). It brings
three things this feature needs.

**Per-point Z on extrusion paths.** `ExtrusionPath::polyline` is a `Polyline3`,
not a 2D polyline. Every point carries a Z offset relative to the layer's nominal
Z.

| Path | What is there |
|------|---------------|
| `src/libslic3r/ExtrusionEntity.hpp:163` | `Polyline3 polyline;` on `ExtrusionPath` |
| `src/libslic3r/ExtrusionEntity.hpp:175` | `bool z_contoured = false;` |
| `src/libslic3r/ExtrusionEntity.cpp:33,47` | `simplify()` and `simplify_by_fitting_arc()` both early-return when `z_contoured` is set. Any new transform must set the flag for the same reason: simplification would destroy the per-point Z. |

**A pipeline step to clone.**

| Path | What is there |
|------|---------------|
| `src/libslic3r/Print.hpp:98` | `posContouring` in the `PrintObjectStep` enum |
| `src/libslic3r/Print.cpp:2437` | The step's invocation block, sitting between ironing and support |
| `src/libslic3r/PrintObject.cpp:816` | `PrintObject::need_z_contouring()` |
| `src/libslic3r/PrintObject.cpp:827` | `PrintObject::contour_z()`, sets up the mesh and runs layers in a `tbb::parallel_for` |
| `src/libslic3r/ContourZ.cpp` | 245 lines, the whole implementation. `Layer::make_contour_z()` at the bottom, then a recursive walk over the extrusion tree by dynamic_cast. |

`ContourZ.cpp` is the single most useful file in the repo for this work. Its
extrusion-tree walk (`contour_extrusion_entity` and friends) handles
`ExtrusionPath`, `ExtrusionLoop`, `ExtrusionMultiPath`, and
`ExtrusionEntityCollection`, and throws on `ExtrusionPathSloped` /
`ExtrusionLoopSloped`. That walk is directly reusable.

**G-code emission that already handles arbitrary XYZ.**

| Path | What is there |
|------|---------------|
| `src/libslic3r/GCode.cpp:8398` | The `if (path.z_contoured)` branch: `double z = m_nominal_z + z_diff;` then `extrude_to_xyz(...)` |
| `src/libslic3r/GCode.cpp:8188` | A second emission site with the same pattern |
| `src/libslic3r/GCode.cpp:7502-7526` | Travel Z-sync for contoured paths, including a "reset Z after contouring" |
| `src/libslic3r/GCodeWriter.hpp:82,88` | `travel_to_xyz()` and `extrude_to_xyz()` |

Z offsets are stored scaled, as `coord_t`, in the `Point3` z field, and read back
with `unscale_()`. They are *offsets from nominal layer Z*, not absolute.

### 3.2 The slicing transform hook

| Path | What is there |
|------|---------------|
| `src/libslic3r/PrintObjectSlice.cpp:169` | `params_base.trafo = object_trafo;` |
| `src/libslic3r/PrintObjectSlice.cpp:88` | `params2.trafo = params2.trafo * volume.get_matrix();` then `slice_mesh_ex(its, zs, params2, ...)` |

`MeshSlicingParamsEx::trafo` is a `Transform3d`. A shear is affine, so the
inverse shear can be composed straight into this existing transform. No mesh
rewriting and no RotBot-style STL pre-processing step is needed for the shear
itself. Note the determinant check just below line 88.

### 3.3 Preview

| Path | What is there |
|------|---------------|
| `src/libslic3r/GCode/GCodeProcessor.{hpp,cpp}` | Parses exported G-code text into `MoveVertex` records. Carries full XYZ per move. |
| `src/slic3r/GUI/GCodeViewer.{hpp,cpp}` | Consumes `GCodeProcessorResult`, builds the GL buffers |
| `src/slic3r/GUI/GUI_Preview.cpp` | Hosts the viewer |

Because the preview is driven by parsing real G-code and `MoveVertex` carries
full XYZ, tilted toolpaths should render with no viewer changes. The known risk
is layer-slider behaviour, which keys off Z, and which tilted layers will
confuse unless sensible layer-change markers are emitted.

### 3.4 Config and UI

| Path | What is there |
|------|---------------|
| `src/libslic3r/PrintConfig.hpp:1421` | `zaa_enabled`, `zaa_min_z` etc. on the per-region config |
| `src/libslic3r/PrintConfig.cpp:4819` | Their definitions |
| `src/slic3r/GUI/Tab.cpp:2690` | The "Z contouring" optgroup, the pattern for adding a settings section |
| `src/libslic3r/Model.hpp:370` | `t_layer_config_ranges layer_config_ranges;` on `ModelObject`. This is the height-range modifier storage, already serialized into 3MF, already has right-click UI. It is the natural home for per-section tilt angle and azimuth. |

Caveat to verify: Bambu Studio historically did not persist height-range results
to 3MF reliably. Confirm serialization in this fork before depending on it.

---

## 4. Known hard parts

Listed because each one is a place where a session is likely to get stuck.

**Travel and Z-hop inside a tilted layer.** The one piece with no existing
template. The current contouring travel code assumes small Z deltas. A 20 degree
tilt across a 120mm part means about 44mm of Z variation inside one logical
layer. Travel must either ride the tilted plane or lift above the local maximum.

**Long move subdivision.** A straight move between two points on a tilted plane
is fine, but any move whose endpoints straddle geometry needs subdividing before
the transform, or it cuts a chord through printed material. RotBot exposes this
as a `max_length` parameter. Note that AtomSlicer (ACM TOG 2025) reports no
measurable quality gain below about 1mm partitioning length, which is a
reasonable floor.

**Clearance angle is unmeasured.** The working assumption is that the P1S part
cooling fan shroud, not the nozzle tip, is the binding constraint, and that the
ceiling is somewhere around 15 to 20 degrees. This is inference, not measurement.
Community practice on other 3-axis printers clusters at 15 to 30 degrees. The
angle ladder test part exists to turn this into a number. Do not ship a default
above 15 degrees until it has been measured.

**Bambu firmware G-code acceptance.** The P1S accepts standard G0/G1 with
simultaneous XYZ, so tilted-plane G-code is mechanically fine. Two real
constraints: Orca's Bambu profile emits required custom codes (M624/M625 object
skipping, P-indexed fan control, various macros) which must stay intact; and LAN
upload authorization changed in the January 2025 firmware, so target the SD card
workflow rather than LAN streaming.

---

## 5. Validation sequence

Each test is only diagnostic if the one before it passed.

1. **Shear coupon.** Single-wall round tube, 30mm diameter, 40mm tall, 1
   perimeter, no top/bottom/infill. Flat to 6mm, then 15 degrees. Proves the
   whole chain: offsets reach the writer, the preview renders them, the printer
   executes continuous coordinated XYZ. The part comes out with a diagonally cut
   top because the spike skips the mesh pre-transform. That is expected, not a
   bug. A round tube is chosen because one closed loop per layer means almost no
   travel moves, isolating the transform from the untested travel code.
2. **Angle ladder.** Single wall, 60mm tall, tilt stepping 5 degrees every 10mm
   up to 30. Measures the real clearance ceiling and exercises five interfaces at
   five angles in one print.
3. **Interface block.** 40 x 40 x 50mm, flat to 20mm then 20 degrees. First part
   with real infill and real travel inside a tilted layer. Tests whether the
   ramp-on interface bonds without an adapter layer.
4. **Cantilever bracket.** Upright post with a 40 degree arm, supports off. The
   first useful rather than diagnostic result. Also confirms that slice-space
   pre-transform keeps overhang detection honest: the support generator should
   produce nothing.
5. **Dome.** Not a test of this code. Print it with stock `zaa_enabled` to
   establish what curved-layer contouring already achieves on the stair-stepping
   goal, since that reshapes what the fork is for.

---

## 6. Prior art worth reading

- **ZHAW RotBot / ConicalSlicer.** `github.com/RotBotSlicer/Transform`,
  `github.com/CNCKitchen/ConicalSlicer`. The architectural template: pre-deform
  the mesh, slice with a stock slicer, inverse-transform the G-code. Their
  `max_length` subdivision and extrusion-error corrections are directly relevant.
  GPL-3.0.
- **Hamburg non-planar Slic3r fork.** `github.com/Zip-o-mat/Slic3r`, branch
  `nonplanar`. Ahlers et al., IEEE CASE 2019. Source of the two-parameter
  collision model (max angle, max non-planar height) and the flow compensation
  factor `m = cos(arctan(dz/length))`. Note that factor is *not* needed for pure
  shear, which is one of the arguments for shear.
- **Theaninova GCodeZAA.** `github.com/Theaninova/GCodeZAA`. The origin of the
  Z contouring feature now in Orca.
- **Upstream issues.** OrcaSlicer #1118, #3455, #5053, #7541, #7872. Community
  demand exists, no merged core implementation, no maintainer commitment. Design
  as a self-contained fork feature and do not expect upstream to carry it.
