# Option 1: Region-Split Tilt Wedge — Implementation Plan

> **For agentic workers:** this plan front-loads a de-risking spike. Do NOT skip
> it. The full feature is only worth building if the spike proves the region split
> is tractable. Verification is build + slice-inspect (C++ slicer).

**Goal:** Give the flat base wedge and the tilted section their own `LayerRegion`s
so `make_tilt_z` shears only the tilt region, producing a solid base-to-tilt
interface (no void) while keeping correct tilt geometry (vertical walls, flat top).

**Why regions:** `make_tilt_z` shears every path in a layer uniformly (see
`docs/crash-slicer/design/2026-09-11-sectioning-design.md` §2a). Flat-base and
tilt-sheared cannot share a layer. They must be separate regions so the shear is
selective. This is the load-bearing decision.

**Baseline:** the working horizontal-cut pre-transform (`aee6a0cd7a`): correct tilt
geometry, printable, with the known uphill interface void. Build on it.

---

## The hard part, named

A single-material object gets ONE `PrintRegion` (`generate_print_object_regions`,
`PrintApply.cpp:979`). We need a *second* region for the same object/material,
distinguished only by geometry (below vs above the tilted boundary). Everything
downstream assumes `region_id` maps to a config-distinct `PrintRegion`:

- `slices_to_regions` (`PrintObjectSlice.cpp:363`) fills `slices_by_region[region_id]`.
- `Layer` holds one `LayerRegion` per `PrintRegion` (`PrintObjectSlice.cpp:1290`).
- `make_tilt_z` loops `this->regions()` (`TiltZ.cpp:113`).
- G-code iterates `layer->regions()` by `region_id` and looks up
  `printing_region(region_id)` / `get_print_region(...)` (`GCode.cpp:2653`, `5981`).
- `PrintApply` caches and diffs regions across edits.

So the split must be consistent everywhere, or slicing/preview/G-code break.

---

## Stage 0 (SPIKE, mandatory): can we get two LayerRegions from one object?

Prove the region split in isolation before building the wedge. Success gate for
the whole plan.

**Approach to try (least invasive first):** a *paired tilt region*. For a
tilt-enabled object, create a second `PrintRegion` in
`PrintObjectRegions::all_regions` that copies the object's region config but is
tagged (e.g. a transient `is_tilt_region` bool, not serialized). Assign base
slices to the original region and tilt slices to the paired region in
`slices_to_regions`, split by the tilted boundary plane.

- [x] **Step 1: Read the region setup end to end.** (Done 2026-09-16.)
  **Finding — GREEN, the approach is feasible.** `get_create_region`
  (`PrintApply.cpp:1031`) already supports **two regions with identical config**:
  it keys the dedup on `(config_hash, config, gradient_volume_id)`, so a non-empty
  `volume_tag`/`gradient_volume_id` forces a separate region even when the config
  matches. Precedent: the per-part-gradient feature (`compute_volume_tag`,
  `PrintApply.cpp:1072`) uses exactly this so two volumes with identical settings
  get separate regions. So "a second same-config region" is a supported concept.
  **Region model shape:** regions are per-`ModelVolume` (and per overlapping
  *modifier* mesh). Each `LayerRangeRegions.volume_regions` entry is a
  `VolumeRegion{model_volume, parent, PrintRegion*, bbox}`; `slices_to_regions`
  (`PrintObjectSlice.cpp:363`) routes a volume's slices to its region, and the
  "complex" path clips overlapping regions **by bbox**, not by an arbitrary plane.
  **Implication for the split:** the base/tilt split is *geometric within one
  volume*, which the volume model does not express directly. Two viable routes:
  (a) add a second `VolumeRegion` for the same volume tagged as the tilt region,
  and add a plane-aware branch to `slices_to_regions` that assigns each layer's
  slice to base vs tilt by the tilted boundary (custom routing, most control); or
  (b) model the tilt section as a synthetic *modifier region* (reuses the existing
  modifier-overlap machinery that already creates a child region for a sub-area),
  distinguished by a hidden `tilt_*`-bearing config so line 1121's
  `config != parent` check fires. Route (a) is the cleaner fit for a plane split.
- [x] **Step 2: Force two regions.** (Done 2026-09-16.) `generate_print_object_regions`
  (`PrintApply.cpp`) now mints a paired same-config region for a tilt-enabled model part,
  forced separate by tagging it with the volume id (the `gradient_volume_id` mechanism) and
  marked via the transient `PrintRegion::is_tilt_section()` flag (`Print.hpp`). The
  ref-count assert in `verify_update_print_object_regions` requires every region to be
  referenced, so the tilt region gets a real paired `VolumeRegion` (not an orphan).
- [x] **Step 3: Split slices by a horizontal plane.** (Done 2026-09-16.) A tilt-aware branch
  in `slices_to_regions` (`PrintObjectSlice.cpp`) routes slices below `start_z` to the base
  region and at/above to the tilt region. The mesh is already pre-sliced (base flat, tilt
  inverse-sheared) so routing by Z separates them.
- [x] **Step 4/5: Selective shear.** (Done 2026-09-16.) `make_tilt_z` (`TiltZ.cpp`) shears
  only the `is_tilt_section()` region; the base region stays flat by construction.
- [x] **Step 6: STOP and assess. GREEN.** (Done 2026-09-16.) Sliced plate 3
  (`03_interface_block`, tilt 15 deg, start_z 6mm) in the GUI. Log confirmed:
  `object regions=2`, `[BASE] nonempty_layers=30` (below 6mm), `[TILT] nonempty_layers=247`
  (at/above 6mm), cleanly Z-separated. Slice + preview + G-code export finished with no
  crash and no error. Two same-config regions flow through the whole pipeline. **Approach
  viable, proceed to Stage 1.**

If Step 2 proves a same-config second region is not feasible, the fallback is a
distinguishing config knob (a hidden per-region option that makes the two configs
differ so the dedupe keeps both) — try that before abandoning.

---

## Stage 1: Tilted boundary split (only if Stage 0 passes)

- [ ] Replace the horizontal split (Stage 0 Step 3) with the tilted wedge boundary:
  region 0 (base) = mesh below the tilted plane `z = start_z - tan(theta)*proj_min
  + tan(theta)*proj`; region 1 (tilt) = above. Reuse the shear/cut helpers from the
  reverted wedge attempt (`tilt_inverse_shear_transform`, `cut_mesh` on the pre-
  sheared mesh) but route the two pieces to two regions instead of merging.
- [ ] Base region sliced flat; tilt region sliced in the sheared frame; each gets
  its own perimeters/infill (normal per-region generation).
- [ ] `make_tilt_z` shears only region 1.
- [ ] Verify: solid interface block — the base wedge and tilt meet with solid
  perimeters/infill on both sides, no void, no plate-diving (min extrusion Z >=
  start_z). Front + cut view.

## Stage 2: N sections

- [ ] Generalize the two-region split to an ordered section list: one region per
  section, boundaries tilted to match the section above. `make_tilt_z` shears each
  region by its section's angle.
- [ ] Verify: cantilever (flat post + tilted arm), supports off.

## Stage 3: UI + storage

- [ ] Dedicated sections panel (ImGui) editing the section list; `tilt_sections`
  on `ModelObject`; 3MF round-trip. (Design §5-6.)

---

## Risks / stop conditions

- **Region cache/diff (PrintApply).** A synthetic region may confuse config diffing
  across edits (re-slice loops, stale regions). Watch for regions multiplying or
  vanishing on edits. If unstable, this is a stop-and-reconsider.
- **G-code per-region assumptions.** Two same-config regions must emit correctly
  (no doubled skirts/wipe, correct object labels). Verify G-code, not just preview.
- **Effort.** This is core slicing surgery. Timebox Stage 0; if it is not clearly
  working after the spike, fall back to Approach 3 (continuous ramp, single region)
  which sidesteps regions at the cost of a diagonal top.

## Verification conventions

Same as the reverted Stage 1 plan: sweep stray `cl.exe`/`MSBuild` before building,
`cmake --build O:/build --config Release --target OrcaSlicer -- "-m:2" "-p:CL_MPCount=6"`,
close OrcaSlicer before relinking the DLL, verify the DLL is a valid PE (`MZ`)
after an interrupted build.
