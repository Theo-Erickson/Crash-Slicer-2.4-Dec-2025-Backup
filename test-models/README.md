# Test Models

Five validation models for the tilted-planar slicing work. Procedures, slicer
settings and expected outcomes for each are in `docs/crash-slicer/TESTS.md`.

All models are seated at Z = 0 and centred in XY, so they drop onto the plate
without positioning. The tilt direction throughout the test sequence is +X, so
parts that need the tilt to be legible are longer in X than in Y.

| File | Size (mm) | Purpose |
|---|---|---|
| `01_shear_coupon.stl` | 30 dia x 40 | Proves diagonal motion end to end. Slice as a single-wall tube. |
| `02_angle_ladder.stl` | 50 x 16 x 60 | Measures the real clearance ceiling on a stock P1S. |
| `03_interface_block.stl` | 40 x 40 x 50 | Tests the section interface, and travel inside a tilted layer. |
| `04_cantilever_bracket.stl` | 58 x 18 x 67 | The support elimination case. Arm at 40 degrees. |
| `05_dome.stl` | 60 dia x 30 | Baseline for stock Z contouring. Not a test of fork code. |

All five are watertight with consistent winding.

## Regenerating

`make_models.py` builds all five. Requires `trimesh`, `shapely` and `manifold3d`.

```bash
pip install trimesh shapely manifold3d
python3 make_models.py
```

Edit the constants near the top of each section to change dimensions. The
cantilever bracket's `ARM_DEG` is the one most likely to need changing: it is set
to 40 degrees, which may be past the clearance ceiling that Test 02 establishes.
