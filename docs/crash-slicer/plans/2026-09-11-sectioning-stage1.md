# Sectioning Stage 1: Tilted Wedge Boundary — Implementation Plan

> **For agentic workers:** implement task-by-task; steps use `- [ ]` for tracking.
> Verification here is build + slice-inspect (this is a C++ slicer, not a
> unit-test-per-behavior codebase), plus one Catch2 test where it fits.

**Goal:** Replace the flat horizontal base/tilt cut with a *tilted wedge boundary*
so the flat base fills up to the tilted section's underside and the interface is
solid (closes the uphill void), for the existing single-tilt (two-section) case.

**Architecture:** In `slice_volume`'s tilt branch, pre-shear the mesh so the
tilted boundary becomes horizontal, cut there, slice the tilt section flat in that
sheared frame (= tilted in machine space) and the base flat in machine space (the
wedge), then merge each nominal-Z layer as the union of base + tilt slices.

**Tech stack:** C++17, libslic3r, MSVC build on `O:\build` (subst drive),
`cmake --build O:/build --config Release`.

**Design:** `docs/crash-slicer/design/2026-09-11-sectioning-design.md` (§3, §4).

---

## Build & verify conventions (used by every task)

Sweep stray compilers first (they cause PCH locks/OOM), then build capped:

```bash
powershell -Command "Get-Process cl,MSBuild,link,mspdbsrv,vctip -ErrorAction SilentlyContinue | Stop-Process -Force"
```
- Compile-check core: `cmake --build O:/build --config Release --target libslic3r -- "-m:2" "-p:CL_MPCount=6"`
- Full app (needs OrcaSlicer closed): `--target OrcaSlicer` then `--target OrcaSlicer_app_gui`.
- Launch to slice-verify: `O:\build\src\Release\orca-slicer.exe`.

The change is confined to `slice_volume` in `src/libslic3r/PrintObjectSlice.cpp`
(the `tilt.enabled` branch added in Spike 0). `slice_volumes`, `slice_volumes_inner`,
`compute_object_tilt_params`, `tilt_inverse_shear_transform`, and the layer-range
extension in `PrintObject::slice()` stay as-is.

---

## File structure

- Modify: `src/libslic3r/PrintObjectSlice.cpp` — `slice_volume` tilt branch only.
- Test (optional, Task 2): `tests/libslic3r/test_tilt_slicing.cpp` (new Catch2 suite)
  + register in `tests/libslic3r/CMakeLists.txt`.

No new files required for the geometry itself; the helper is a static function in
`PrintObjectSlice.cpp`.

---

## Task 1: Forward-shear transform helper

The tilt branch already has `tilt_inverse_shear_transform(theta, phi)` (subtracts
`tan(theta)*proj` from z). The tilted-boundary cut needs the inverse to un-shear
the base back to machine space. Add its sibling.

**Files:** Modify `src/libslic3r/PrintObjectSlice.cpp` (beside `tilt_inverse_shear_transform`).

- [ ] **Step 1: Add the forward-shear helper**

```cpp
// Forward shear in slice space: z -> z + tan(theta) * (x*cos(phi) + y*sin(phi)).
// Inverse of tilt_inverse_shear_transform; used to return the wedge base to
// machine space after cutting along the (now horizontal) tilted boundary.
static Transform3d tilt_forward_shear_transform(double theta, double phi)
{
    Transform3d t = Transform3d::Identity();
    t(2, 0) = std::tan(theta) * std::cos(phi);
    t(2, 1) = std::tan(theta) * std::sin(phi);
    return t;
}
```

- [ ] **Step 2: Compile-check**

Run the libslic3r compile-check command above. Expected: builds clean (function
is unused for now, no warning since it is `static` and will be used in Task 3).
If MSVC warns unused-static, proceed — Task 3 uses it in the same build cycle;
otherwise fold Task 1 and Task 3 into one commit.

- [ ] **Step 3: Commit**

```bash
git add src/libslic3r/PrintObjectSlice.cpp
git commit -m "feat: add forward-shear transform helper for tilt wedge cut"
```

---

## Task 2 (optional): Catch2 test for the tilted cut

A focused unit test on a known cube pins the cut math before wiring it into
slicing. Skip only if the tests target is not already configured
(`cmake -S O:/ -B O:/build -DBUILD_TESTS=ON`).

**Files:** Create `tests/libslic3r/test_tilt_slicing.cpp`; modify
`tests/libslic3r/CMakeLists.txt` to add it to the suite sources.

- [ ] **Step 1: Write the failing test**

```cpp
#include <catch2/catch_test_macros.hpp>
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleMeshSlicer.hpp"
#include "libslic3r/libslic3r.h"

using namespace Slic3r;

// A tilted plane z = start + tan(theta)*x, cut via shear->horizontal->cut, should
// split a 20mm cube (centered at origin in XY, z in [0,20]) so the upper piece's
// lowest vertex sits on that tilted plane, i.e. its min-z rises with +x.
TEST_CASE("tilt wedge cut splits along a tilted plane", "[TiltZ]")
{
    TriangleMesh cube = TriangleMesh::make_cube(20, 20, 20); // origin at corner
    indexed_triangle_set its = cube.its;
    const double theta = 15.0 * M_PI / 180.0, phi = 0.0, start = 6.0;

    Transform3d inv = Transform3d::Identity();
    inv(2,0) = -std::tan(theta) * std::cos(phi);
    inv(2,1) = -std::tan(theta) * std::sin(phi);
    its_transform(its, inv, true);                 // tilted plane -> horizontal at `start`

    indexed_triangle_set upper, lower;
    cut_mesh(its, float(start), &upper, &lower, true);

    REQUIRE(!upper.vertices.empty());
    REQUIRE(!lower.vertices.empty());
    // In sheared space the cut is horizontal at `start`: every upper vertex z >= start-eps.
    float min_upper_z = upper.vertices.front().z();
    for (auto &v : upper.vertices) min_upper_z = std::min(min_upper_z, v.z());
    REQUIRE(min_upper_z >= float(start) - 1e-3f);
}
```

- [ ] **Step 2: Build and run, expect FAIL (suite/file not compiled yet)**

Run: `cmake --build O:/build --config Release --target libslic3r_tests`
then `O:/build/tests/libslic3r/Release/libslic3r_tests.exe "[TiltZ]"`
Expected: fails to find the test until the file is added to CMake; after adding,
the assertions should PASS (this validates the cut approach, not new code). If the
REQUIRE on `min_upper_z` fails, the shear sign or `make_cube` origin assumption is
wrong — fix before proceeding, this is the core math.

- [ ] **Step 3: Commit**

```bash
git add tests/libslic3r/test_tilt_slicing.cpp tests/libslic3r/CMakeLists.txt
git commit -m "test: tilted wedge cut splits a cube along the tilted plane"
```

---

## Task 3: Rewrite the tilt branch to a tilted wedge boundary

Replace the horizontal-cut base/tilt split with the tilted-boundary version. The
current branch (after `its_transform(its, params2.trafo, true)` puts the mesh in
machine space) does: horizontal `cut_mesh` at `start_z`, slice base from full mesh
flat, slice `upper` with `InvShear`, merge by "z < cut_z ? base : tilt".

**Files:** Modify `src/libslic3r/PrintObjectSlice.cpp`, the block from
`its_transform(its, params2.trafo, true);` to the `return layers;` at the end of
the `tilt.enabled` branch.

- [ ] **Step 1: Replace the branch body**

Replace everything after `its_transform(its, params2.trafo, true);` (keep that
line) up to the branch's `return layers;` with:

```cpp
    // `its` is now in machine space. The section boundary is the tilted plane
    // z = start_z + tan(theta)*proj (parallel to the tilt above it). Pre-shear
    // the mesh by the INVERSE shear so that boundary becomes a horizontal plane
    // at start_z, cut there, then:
    //   - tilt section (upper): slice flat in the sheared frame -> tilted layers.
    //   - base (lower): un-shear back to machine space and slice flat -> the wedge.
    const Transform3d inv_shear = tilt_inverse_shear_transform(tilt.theta, tilt.phi);
    const Transform3d fwd_shear = tilt_forward_shear_transform(tilt.theta, tilt.phi);

    indexed_triangle_set its_sheared = its;
    its_transform(its_sheared, inv_shear); // det=1, no winding flip needed
    const float cut_z = float(tilt.start_z);

    indexed_triangle_set upper_sheared, lower_sheared;
    cut_mesh(its_sheared, cut_z, &upper_sheared, &lower_sheared, true);

    // Un-shear the base back to machine space so it slices as flat, bed-parallel
    // layers (the wedge). Winding is preserved (det=1).
    indexed_triangle_set lower_machine = lower_sheared;
    its_transform(lower_machine, fwd_shear);

    // Base layers: flat slices of the wedge, at all zs (empty where the wedge does
    // not reach). Tilt layers: flat slices of the pre-sheared upper, at all zs.
    MeshSlicingParamsEx flat_params { params };
    flat_params.trafo = Transform3d::Identity();

    std::vector<ExPolygons> base_layers = lower_machine.indices.empty()
        ? std::vector<ExPolygons>(zs.size())
        : slice_mesh_ex(lower_machine, zs, flat_params, throw_on_cancel_callback);
    std::vector<ExPolygons> tilt_layers = upper_sheared.indices.empty()
        ? std::vector<ExPolygons>(zs.size())
        : slice_mesh_ex(upper_sheared, zs, flat_params, throw_on_cancel_callback);

    // Merge: each nominal-Z layer is the union of the base (below the boundary)
    // and the tilt (above it). In the wedge overlap both contribute and union to
    // a solid cross-section; elsewhere one side is empty.
    layers.resize(zs.size());
    for (size_t i = 0; i < zs.size(); ++i) {
        const ExPolygons &b = i < base_layers.size() ? base_layers[i] : ExPolygons();
        const ExPolygons &t = i < tilt_layers.size() ? tilt_layers[i] : ExPolygons();
        if (b.empty())      layers[i] = t;
        else if (t.empty()) layers[i] = b;
        else                layers[i] = union_ex(b, t);
    }
    throw_on_cancel_callback();
    return layers;
```

Notes for the implementer:
- `union_ex` is declared in `ClipperUtils.hpp` (already included). It takes two
  `ExPolygons` and returns their union.
- Both `base_layers` and `tilt_layers` are now sliced at the **full** `zs` (not
  split ranges), because in the wedge region both sections legitimately have
  content at the same nominal Z. Slicing the whole `zs` on each piece is correct:
  a piece contributes empty polygons where it has no geometry at that height.
- The old `base_zs`/`tilt_zs` split and the `z < cut_z` merge are removed.
- `tilt_forward_shear_transform` is from Task 1.
- The layer-range extension in `PrintObject::slice()` still applies (top section).

- [ ] **Step 2: Compile-check**

Run the libslic3r compile-check. Expected: clean. If `union_ex` overload is not
found for two `ExPolygons`, use `union_ex(append(b_copy, t))` pattern instead:
`ExPolygons m = b; m.insert(m.end(), t.begin(), t.end()); layers[i] = union_ex(m);`

- [ ] **Step 3: Commit**

```bash
git add src/libslic3r/PrintObjectSlice.cpp
git commit -m "feat: tilted wedge boundary for tilt/base interface (closes void)"
```

---

## Task 4: Slice-verify the interface (the payoff)

**Files:** none (verification).

- [ ] **Step 1: Build the full app**

Close OrcaSlicer, then:
`cmake --build O:/build --config Release --target OrcaSlicer -- "-m:2" "-p:CL_MPCount=6"`

- [ ] **Step 2: Slice the interface block (Test 03)**

Launch `O:\build\src\Release\orca-slicer.exe`, load `test-models/03_interface_block.stl`
(or a solid 40mm cube), settings: 2 walls, 25% infill, top/bottom on, tilt enabled
15 degrees, azimuth 0, start 6mm. Slice, open preview, cut view at the interface.

Expected PASS:
- No triangular void on the uphill side; the base wedge rises to meet the tilted
  section, interface is solid.
- The tilted section's underside rests on the wedge (no exposed floating infill).
- Walls vertical, top flat (unchanged from before).

If a void remains on the uphill side: the boundary is still effectively flat —
recheck the shear signs (inv vs fwd) and that `lower_machine` is un-sheared, not
double-sheared.

- [ ] **Step 3: Regression — tilt off is unchanged**

Slice the same model with tilt disabled. Export G-code; confirm it is identical to
a pre-change build (or at least that geometry/layer count match). The `!tilt.enabled`
path was untouched, so this should hold.

- [ ] **Step 4: Regression — coupon still correct**

Slice `test-models/01_shear_coupon.stl` (1 wall, 0 top/bottom, 0 infill, tilt 15).
Expected: vertical walls, flat top, ramp-on base as before; min extrusion Z still
>= start_z (no below-plate moves).

- [ ] **Step 5: Journal + wrap**

Append a `docs/crash-slicer/JOURNAL.md` entry (format in that file; include a
Decision-needed line), commit separately `journal: sectioning stage 1`.

---

## Self-review notes

- Spec coverage: this plan implements design §3 (tilted wedge boundary) and §4
  (slicing) for the two-section case. §2 (N-section model), §5-6 (panel/storage),
  §8 (auto-seam) are later stages, out of scope here by design.
- Types: `tilt_inverse_shear_transform`/`tilt_forward_shear_transform`,
  `TiltSlicingParams` (fields `enabled/theta/phi/start_z`), `slice_mesh_ex`,
  `cut_mesh`, `its_transform`, `union_ex` — all defined in Task 1 or pre-existing.
- Verification is build+slice because libslic3r has no per-behavior slice test
  harness; Task 2 adds the one unit test that fits (the cut math).

## Follow-on (not this plan)

- Stage 2: N sections — loop the cut/slice/merge over an ordered section list;
  per-section shear in `make_tilt_z`.
- Stage 3: dedicated ImGui sections panel + `tilt_sections` on `ModelObject` + 3MF.
- Stage 4: boundary-plane overlay, guardrail wording, auto-suggest stub.
