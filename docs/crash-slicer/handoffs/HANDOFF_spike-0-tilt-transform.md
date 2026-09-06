# Handoff: Spike 0, tilted toolpath transform

**Target:** crash-slicer (OrcaSlicer fork) @ `spike/tilt-transform`
**Goal:** A build that emits G-code with diagonal toolpaths above a hardcoded Z height, renders them correctly in the Orca preview, and prints on a P1S. The output part is deliberately geometrically wrong. The motion is the deliverable.
**Status entering handoff:** design complete, no code written.

---

## 1. Context

Crash Slicer is a fork of OrcaSlicer adding tilted-planar (3-axis non-planar) slicing for a stock Bambu Lab P1S. The part stays fixed to the bed and the toolpath planes tilt. Full background is in `docs/crash-slicer/DESIGN.md`; read sections 2 and 3 before starting.

This spike is the smallest change that proves the end-to-end chain works: a transform step writes per-point Z offsets, `GCodeProcessor` renders them in the preview, and the printer executes continuous coordinated XYZ motion.

It deliberately skips the mesh pre-transform. Without that compensation the printed solid is a sheared version of the model, which is fine: a sheared tube is still a printable solid. Getting the geometry right is the *next* task, not this one.

## 2. Design Decisions & Rationale

- **Decision:** Implement as a new `PrintObject` pipeline step modeled on the existing Z contouring step, not as a G-code post-processor.
  - **Why:** Orca does not auto-reload the preview after an external post-processor runs (upstream issue #7489), and in-slicer preview is a firm requirement for this feature. An in-pipeline step gets preview for free.
  - **Alternatives rejected:** external Python post-processor (breaks preview); modifying `TriangleMeshSlicer` (far higher risk, breaks downstream assumptions).

- **Decision:** The transform is a shear, `z_offset = tan(theta) * (x*cos(phi) + y*sin(phi))`.
  - **Why:** shear moves only Z, which `Polyline3` already carries. It also holds the vertical nozzle-to-layer gap constant at the nominal layer height, which is the axis a vertical nozzle actually squishes along, so no flow compensation is needed. Full reasoning in DESIGN.md section 2.1.
  - **Alternatives rejected:** rotation. It moves XY as a function of Z, and there is nowhere in the extrusion tree to put an XY delta.

- **Decision:** The displacement is computed by a function object, not inlined.
  - **Why:** conical and surface-fitted displacement fields are planned and flow through the same step. The abstraction costs nothing now.

- **Decision:** Hardcode the angle and the start height as config options with fixed defaults. No UI work, no sectioning, no `layer_config_ranges` plumbing.
  - **Why:** this spike is about proving motion. Every hour spent on UI is an hour not spent finding out whether the P1S accepts the G-code.

- **Decision:** Test with a single-wall round tube.
  - **Why:** one closed loop per layer means almost no travel moves. Travel inside a tilted layer is the one piece with no existing template, and it is expected to be wrong in this spike. The tube isolates the transform from that known-bad code so a failure is interpretable. A circular path also makes Z rise and fall smoothly around each loop, which makes the tilt unmistakable when watching the machine.

## 3. Targets

**Files touched / created:**

| Path | Change |
|------|--------|
| `src/libslic3r/TiltZ.cpp` | created: the transform step, modeled on `ContourZ.cpp` |
| `src/libslic3r/TiltZ.hpp` | created: declares the displacement field interface and `Layer::make_tilt_z` entry |
| `src/libslic3r/Print.hpp` | modified: add `posTilt` to the `PrintObjectStep` enum (near `posContouring`, line ~98); declare `PrintObject::need_tilt()` and `PrintObject::tilt_z()` |
| `src/libslic3r/Print.cpp` | modified: invoke the step, immediately after the Z-contouring block (~line 2437) |
| `src/libslic3r/PrintObject.cpp` | modified: implement `need_tilt()` and `tilt_z()`, modeled on `need_z_contouring()` / `contour_z()` (~lines 816 and 827) |
| `src/libslic3r/Layer.hpp` | modified: declare `make_tilt_z()` alongside `make_contour_z()` |
| `src/libslic3r/PrintConfig.hpp` | modified: add `tilt_enabled`, `tilt_angle`, `tilt_azimuth`, `tilt_start_z` to the per-region config block (~line 1421) |
| `src/libslic3r/PrintConfig.cpp` | modified: define those four options (~line 4819, beside the `zaa_*` definitions) |
| `src/slic3r/GUI/Tab.cpp` | modified: add a "Tilted slicing" optgroup so the options are reachable (~line 2690, beside the Z contouring group) |

**Branch:** `spike/tilt-transform`

**Key symbols:** `ContourZ.cpp` (the template, read first), `ExtrusionPath::polyline`, `ExtrusionPath::z_contoured`, `Layer::make_contour_z`, `PrintObject::contour_z`, `posContouring`, `MeshSlicingParamsEx::trafo`

## 4. Code

No code was written in advance. `ContourZ.cpp` is the template and should be read in full before starting; the extrusion-tree walk in its lower half (`contour_extrusion_entity`, `contour_extrusion_loop`, `contour_extrusion_multipath`, `contour_extrusion_entitiy_collection`) is directly reusable and handles the dynamic_cast dispatch correctly, including throwing on the sloped path types.

The one piece of structure worth fixing up front is the displacement field, because the whole point of it is that later work plugs into it:

```cpp
// src/libslic3r/TiltZ.hpp

// A Z displacement field maps a point in the layer plane to a vertical offset,
// in millimetres, from that layer's nominal Z. Shear is the only implementation
// for now. Conical and surface-fitted fields are planned and will slot in here
// without touching the step that consumes them.
class ZDisplacementField
{
public:
    virtual ~ZDisplacementField() = default;

    // x and y are unscaled millimetres in object space.
    // Returns the offset in unscaled millimetres.
    virtual double offset(double x, double y) const = 0;
};

// z' = z + tan(theta) * (x*cos(phi) + y*sin(phi))
//
// theta is the tilt angle from horizontal, phi is the azimuth of the tilt
// direction in the XY plane. Holds the vertical layer gap constant, which is
// the gap a vertical nozzle actually squishes along, so no flow compensation
// is required.
class ShearField : public ZDisplacementField
{
public:
    ShearField(double theta_rad, double phi_rad)
        : m_tan_theta(std::tan(theta_rad))
        , m_cos_phi(std::cos(phi_rad))
        , m_sin_phi(std::sin(phi_rad))
    {}

    double offset(double x, double y) const override
    {
        return m_tan_theta * (x * m_cos_phi + y * m_sin_phi);
    }

private:
    double m_tan_theta;
    double m_cos_phi;
    double m_sin_phi;
};
```

## 5. Implementation Steps

Ordered by dependency. Build after step 4 and again after step 7.

1. [ ] Read `src/libslic3r/ContourZ.cpp` in full. It is 245 lines and it is the template for everything below.
2. [ ] Add the four config options and their definitions, and the Tab.cpp optgroup so they are reachable in the UI. Defaults: `tilt_enabled` false, `tilt_angle` 15, `tilt_azimuth` 0, `tilt_start_z` 6.0. Touches `PrintConfig.hpp`, `PrintConfig.cpp`, `Tab.cpp`.
3. [ ] Add `posTilt` to the `PrintObjectStep` enum, placed immediately after `posContouring`. Touches `Print.hpp`.
4. [ ] Create `TiltZ.hpp` with the `ZDisplacementField` / `ShearField` code above, plus the `Layer::make_tilt_z` declaration. Build. This should compile with nothing calling it yet.
5. [ ] Create `TiltZ.cpp`. Reuse `ContourZ.cpp`'s extrusion-tree walk. For each point in each `ExtrusionPath::polyline`, add `scale_(field.offset(unscale_(p.x()), unscale_(p.y())))` to the point's z, then set `path.z_contoured = true`. Skip layers whose `print_z` is below `tilt_start_z`. Touches `TiltZ.cpp`, `Layer.hpp`.
6. [ ] Implement `PrintObject::need_tilt()` and `PrintObject::tilt_z()`, modeled on `need_z_contouring()` and `contour_z()`. Note that `contour_z()` starts its `parallel_for` at layer index 1 to avoid a plate collision; start at the first layer above `tilt_start_z` for the same reason. Touches `PrintObject.cpp`.
7. [ ] Wire the step into `Print.cpp` immediately after the Z-contouring block. Build.
8. [ ] Slice a 30mm diameter, 40mm tall single-wall tube: 1 perimeter, 0 top, 0 bottom, 0% infill, `tilt_enabled` on. Confirm in the preview that toolpaths above 6mm are diagonal and that the layer slider still functions.
9. [ ] Export to SD card and print on the P1S. Watch for stutter between segments.

## 6. Open Questions / TODOs

- **Open:** does the layer slider in the preview behave sensibly with tilted layers? It keys off Z. If it breaks, note how and stop; do not fix it in this spike.
- **Open:** does the P1S motion planner handle the segment density without stuttering? Unknown until step 9. If it stutters, capture the segment count per layer before reporting back.
- **Assumption:** `z_contoured` paths are excluded from `simplify()` and arc fitting (`ExtrusionEntity.cpp:33,47`), so setting the flag is sufficient to protect the per-point Z. Verify this holds for the paths this step touches, which are a wider set than contouring touches.
- **Assumption:** the `coord_t` z field on `Point3` can hold the offsets involved. Contouring uses offsets bounded by roughly one layer height; this spike produces offsets up to about 8mm on a 30mm part, and eventually tens of millimetres. Check the `coord_t` width in `libslic3r.h` (it is conditionally 32 or 64 bit) and confirm no overflow.
- **Assumption:** the clearance ceiling on a stock P1S is somewhere near 15 to 20 degrees, set by the part cooling fan shroud rather than the nozzle tip. This is inference, not measurement. 15 degrees is chosen as the spike default to stay well inside it.
- **Deferred:** mesh pre-transform for correct geometry. The printed part will be sheared. This is expected.
- **Deferred:** sectioning, section boundaries, interface handling, `layer_config_ranges` storage, and all UI beyond the four raw config options.
- **Deferred:** travel and Z-hop inside a tilted layer. Expected to be wrong. The test part is chosen to minimise travel so this does not obscure the result.

## 7. Conventions & Gotchas

- Full first build on Windows / MSBuild is slow, tens of minutes. Incremental is much faster. Build before claiming anything compiles.
- Preserve existing comments when editing. Write real comments in new code.
- No em dashes or en dashes in prose or comments. Use colons or commas.
- Prefer surgical diffs over regenerating files.
- `ContourZ.cpp` throws a `RuntimeError` on `ExtrusionPathSloped` and `ExtrusionLoopSloped` rather than handling them. Match that behaviour for now; do not silently skip them, since a silent skip would produce a partially transformed layer that is hard to diagnose.
- Z offsets on `Point3` are stored scaled and are *offsets from nominal layer Z*, not absolute. `GCode.cpp` reads them back as `m_nominal_z + unscale_(p.z())`.
- On finishing, append a journal entry to the top of `docs/crash-slicer/JOURNAL.md` per the format documented in that file. Report back specifically on: whether the preview rendered tilted paths, whether the layer slider survived, whether the printer stuttered, and what the `coord_t` check in the assumptions above turned up.
