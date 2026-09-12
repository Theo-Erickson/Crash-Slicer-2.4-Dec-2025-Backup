# Crash Slicer: Sectioning Design

Design for multi-section tilted slicing with tilted wedge interfaces. Extends the
Spike 0 single-tilt work into stacked constant-angle sections, and fixes the
base-to-tilt interface void. Companion to `DESIGN.md`; closed decisions there
still hold (notably shear over rotation, §2.1).

Status: design approved 2026-09-11, not yet implemented.

---

## 1. Context

Spike 0 gave correct single-tilt geometry (mesh pre-transform: slice the tilted
region through an inverse shear, forward-shear the toolpaths). Two gaps remain:

1. **Interface void.** The flat base and the tilted section are sliced as two
   stacks with a *horizontal* boundary at `tilt_start_z`. The tilted section's
   uphill edge can only reach down to a sub-`start_z` layer, which stays flat, so
   it floats above the flat base leaving a triangular void. Exposed infill, no
   solid bond.
2. **One tilt only.** There is a single object-level tilt above a start height.
   Real parts (a cantilever: vertical post, angled arm) need different tilt in
   different regions.

The inciting concept (Reddit r/3Dprinting, "our printers have 3 axes...") is
"segment the part into pieces stacked at different angles, constant layer height,
joined by an angled wedge interface." That is exactly this design. The post says
"rotated"; we implement the same tilted planes as a **shear** per §2.1 (shear and
rotation give the same plane family; shear moves only Z, fits `Polyline3`, needs
no new path type, keeps the vertical nozzle gap constant).

---

## 2. The section model

A model carries an ordered, bottom-to-top list of **tilt sections**. Each section:

- `angle` (theta), tilt from horizontal.
- `azimuth` (phi), tilt direction in XY.
- an upper boundary height (its lower boundary is the section below's upper one;
  the lowest section's lower boundary is the bed).

Rules:

- **Constant layer height** throughout (shear, §2.1).
- **Section 0 is always flat (theta = 0) and locked** — the bed-adhesion
  foundation (§2.5). A tilted first layer cannot adhere to a fixed flat bed.
- The Spike 0 single-tilt config is the degenerate case: section 0 flat, section 1
  tilted. Existing behavior does not regress.

Stored as a serialized `tilt_sections` list on `ModelObject`, written to 3MF so a
saved project round-trips (verify 3MF persistence in this fork, per §3.4).

---

## 2a. Hard constraint found in Stage 1 (2026-09-11)

The first wedge attempt sliced the flat base and the tilted section separately and
**merged them into shared layers** (union of the two slices per nominal Z). That
does not work, because the toolpath shear (`Layer::make_tilt_z` / `posTilt`) shears
**every path in a layer above `start_z` uniformly** — it cannot shear only part of
a layer. So the flat base wedge, sharing those layers, was sheared too and dived
toward the plate (the first tilted layer spanned Z 0.86..11.4 in G-code).

**Constraint: flat-base and tilt-sheared toolpaths cannot coexist in one layer
under the shear-the-whole-layer model.** The elegant pre-transform (slice flat ->
shear whole layer) is only valid for a *uniform* tilt within a layer.

**Implication for the design:** the base wedge and the tilted section must be kept
as **separate `LayerRegion`s** through toolpath generation, so `make_tilt_z` shears
only the tilt region and leaves the base region flat. Orca creates one LayerRegion
per PrintRegion (config); splitting one object's area into a flat-base region and a
tilt region per layer uses the region-assignment path (`slices_to_regions`,
`PrintObjectRegions`). This is the load-bearing part of the slicing work, not a
merge. The reverted Stage 1 (`aee6a0cd7a`) restored the horizontal-cut
pre-transform (correct tilt geometry, printable, with the known uphill interface
void) as the working baseline to build this on.

---

## 3. Boundaries are tilted wedge planes

The interface primitive. The boundary between section *i* and section *i+1* is a
plane **tilted to match the section above it** (theta of *i+1*), positioned so the
lower section still clears the bed by the minimum start height.

- The **lower section fills flat up to that tilted plane** — a wedge.
- The **upper section sits flush on it** — its tilted layers begin at the plane.
- No void: the lower section now rises to meet the tilted boundary instead of
  stopping at a flat top.

This generalizes: every boundary is "tilted to match the section above," and the
bottom of section 0 is the flat bed. It is the corrected form of DESIGN §2.3 (the
boundary matches the section *above*, not the one below; matching below is what
produced the uphill void).

```
flat base + horizontal cut (broken):     tilted wedge boundary (this design):
   ___________                              ___________
  /  tilt     |                            /  tilt     |
 [····void···]|   uphill floats           /____________/|  tilt sits flush
 |__flat base_|                           |__wedge base_|  base rises to meet it
 ==== bed ====                            ===== bed =====
```

---

## 4. Slicing

Per object, when tilt is enabled:

1. Cut the mesh at each tilted boundary plane into per-section sub-meshes (clip
   against the plane; generalizes the current `cut_mesh` at a horizontal Z to an
   arbitrary tilted plane).
2. Slice each sub-mesh with that section's inverse-shear transform
   (`tilt_inverse_shear_transform(theta_i, phi_i)`), flat for section 0.
3. Assemble layers by nominal Z. Near a boundary, the lower section's wedge layers
   and the upper section's ramp-on layers coexist at overlapping nominal Z and
   tile the transition solidly.
4. Keep the top-of-model layer-range extension already built, applied to the top
   section (extra layers up to `height + tan(theta)*extent` so the downhill side
   of the top section reaches full height).

Tilt-disabled objects take the original single-slice path unchanged.

---

## 5. Toolpaths

Generalize `Layer::make_tilt_z` from one object-level shear to **per-section**:
each layer's toolpaths are sheared by the section that owns that layer's height.
Reuses the machinery already in place: the `z_tilted` flag (protects per-point Z
from simplify/arc-fit, routes to the XYZ emission branch), and flow ratio = 1 for
sheared paths (no compensation, §2.1).

Step invalidation already re-runs `posTilt` whenever the toolpaths regenerate, so
editing a section re-slices cleanly.

---

## 6. UI: the sections panel

A dedicated panel listing the section stack, one row per section: boundary height,
angle, azimuth, with add / remove / reorder. Section 0 is shown flat and locked.

- Built as an **ImGui panel** (matches the transform-copy-paste feature's approach
  in this fork and overlays the 3D view well for drawing boundary planes), not wx.
- Editing a section invalidates slicing; the preview updates live.
- A boundary-plane preview overlay in the 3D view (polish stage) shows where each
  section starts.

---

## 7. Guardrails

- Keep the angle-ceiling caution: default max tilt <= 15 degrees until Test 02
  measures the real clearance on the P1S (DESIGN §4). Per-section.
- The below-plate warning is now largely moot: a well-formed wedge base fills
  rather than dropping below the plate. It downgrades to informational / a
  per-section clearance check.

---

## 8. Auto-sectioning (deferred, seam reserved)

Manual sections in v1; an analyzer populates the same list later (§2.6). The
**sections list is the interface** — an analyzer only needs to *produce a proposed
list*, which the panel shows for the user to accept or edit. The panel carries an
"Auto-suggest sections" action, stubbed/disabled in v1, so the entry point exists.

Two future analyzer flavors, same output structure:

- **Feature / normal clustering** — detect angled features and emit a flat section
  for vertical parts and a tilted section following each angled feature (the
  cantilever: flat post, tilted arm).
- **Surface-fit displacement field** — fit a field to a curved top for minimal
  stair stepping (§2.6); this is also where a *curved* displacement field (the
  continuous-ramp strategy) eventually plugs in, reusing the pluggable
  `ZDisplacementField` (§2.4).

No analyzer is built now; the model and panel just leave room for it.

---

## 9. Staging

Each stage builds and verifies before the next.

1. **Tilted boundary, two sections** (flat base + one tilt). Replace the current
   horizontal cut with a tilted wedge boundary; confirm the void closes and the
   wedge base fills. The make-or-break geometry step.
2. **Generalize to N sections.** Arbitrary stack; per-section shear in both
   slicing and `make_tilt_z`; per-section boundaries.
3. **Sections panel + 3MF storage.** The UI and persistence; migrate the single
   config into the section list.
4. **Polish.** Boundary-plane preview overlay; guardrail wording; auto-suggest
   stub.

---

## 10. Testing and verification

- **Test 03, interface block** — solid, flat to Z=20 then 20 degrees. Cut or
  inspect the interface: success is a solid bond with no void. Direct proof the
  wedge works. This is the case that voids today.
- **Test 04, cantilever bracket** — multi-section (flat post + tilted arm),
  supports off. The real payoff; also confirms overhang detection still sees slice
  space so the support generator produces nothing.
- **Regression** — tilt-disabled objects slice byte-identical to before; a solid
  cube with one tilt slices solid with a flush wedge base.

---

## 11. Out of scope

- Rotation instead of shear (§2.1 closed).
- The auto-sectioning analyzer itself (§8 seam only).
- The continuous-ramp / curved-field strategy (Approach 3) beyond leaving the
  `ZDisplacementField` seam.
- Collision simulation beyond angle limits (§1).
