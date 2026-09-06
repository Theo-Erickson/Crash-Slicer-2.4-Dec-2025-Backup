"""
Generate the five validation test models for the crash slicer tilted-planar
slicing work.

Every model is emitted with its minimum Z at zero and centred on the origin in
XY, so it drops onto the plate correctly without manual positioning.

The tilt direction throughout the test sequence is +X, so parts that need the
tilt to be legible are made longer in X than in Y.
"""

import numpy as np
import trimesh
from shapely.geometry import Polygon

OUT = "/home/claude/kit2/test-models"


def seat(mesh):
    """Centre the mesh in XY and sit it on the plate at Z = 0."""
    lo, hi = mesh.bounds
    mesh.apply_translation([
        -(lo[0] + hi[0]) / 2.0,
        -(lo[1] + hi[1]) / 2.0,
        -lo[2],
    ])
    return mesh


def save(mesh, name):
    seat(mesh)
    path = "{}/{}".format(OUT, name)
    mesh.export(path)
    lo, hi = mesh.bounds
    print("{:34s} {:6.1f} x {:5.1f} x {:5.1f} mm   {:5d} tris".format(
        name, hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], len(mesh.faces)))


# ---------------------------------------------------------------------------
# 01: Shear coupon.
#
# A plain cylinder. Sliced with 1 perimeter and no top, bottom or infill it
# becomes a single-wall tube, which means one closed loop per layer and almost
# no travel moves. That isolates the transform from the untested travel code.
# Round rather than square so Z rises and falls smoothly around each loop,
# which makes the tilt unmistakable on the machine.
# ---------------------------------------------------------------------------
coupon = trimesh.creation.cylinder(radius=15.0, height=40.0, sections=96)
save(coupon, "01_shear_coupon.stl")


# ---------------------------------------------------------------------------
# 02: Angle ladder.
#
# A tall slab, long in X so the tilt of each band is visible in profile. The
# slicer applies a different tilt angle to each 10mm band, so the print itself
# reports the angle at which the hotend starts striking printed material.
# ---------------------------------------------------------------------------
ladder = trimesh.creation.box(extents=[50.0, 16.0, 60.0])
save(ladder, "02_angle_ladder.stl")


# ---------------------------------------------------------------------------
# 03: Interface block.
#
# Deliberately boring geometry. The subject of this test is the seam where a
# flat section meets a tilted one, so the part is a plain block and everything
# interesting happens at Z = 20.
# ---------------------------------------------------------------------------
block = trimesh.creation.box(extents=[40.0, 40.0, 50.0])
save(block, "03_interface_block.stl")


# ---------------------------------------------------------------------------
# 04: Cantilever bracket.
#
# An upright post with an arm leaving it at 40 degrees. Built as a 2D profile
# in the XZ plane, extruded along Y. Printed flat this needs supports under the
# arm; printed with the arm's layers tilted to follow the arm it should need
# none, which is the first genuinely useful result in the sequence.
# ---------------------------------------------------------------------------
POST_W = 16.0     # post thickness in X
POST_H = 55.0     # total post height
ARM_DEG = 40.0    # arm angle above horizontal
ARM_LEN = 55.0    # arm length along its own axis
ARM_T = 10.0      # arm thickness, measured vertically
ARM_Z = 22.0      # height at which the arm leaves the post

a = np.radians(ARM_DEG)
dx, dz = np.cos(a) * ARM_LEN, np.sin(a) * ARM_LEN

# Profile traced anticlockwise, starting at the bottom left of the post.
profile = Polygon([
    (0.0, 0.0),
    (POST_W, 0.0),
    (POST_W, ARM_Z),                       # underside of the arm root
    (POST_W + dx, ARM_Z + dz),             # arm tip, lower corner
    (POST_W + dx, ARM_Z + dz + ARM_T),     # arm tip, upper corner
    (POST_W, ARM_Z + ARM_T),               # topside of the arm root
    (POST_W, POST_H),                      # post continues above the arm
    (0.0, POST_H),
])

bracket = trimesh.creation.extrude_polygon(profile, height=18.0)
# extrude_polygon builds in XY and extrudes along Z. Stand it up so the profile
# lives in XZ and the extrusion runs along Y.
bracket.apply_transform(trimesh.transformations.rotation_matrix(
    np.radians(90.0), [1, 0, 0]))
save(bracket, "04_cantilever_bracket.stl")


# ---------------------------------------------------------------------------
# 05: Dome.
#
# Not a test of the tilted slicing code. This one is printed with stock Orca
# Z contouring to establish what curved layers already achieve on the stair
# stepping problem, which is the baseline the fork has to beat.
# ---------------------------------------------------------------------------
sphere = trimesh.creation.icosphere(subdivisions=4, radius=30.0)
dome = trimesh.intersections.slice_mesh_plane(
    sphere, plane_normal=[0, 0, 1], plane_origin=[0, 0, 0], cap=True)
save(dome, "05_dome.stl")

print("\nAll models seated at Z = 0 and centred in XY.")
