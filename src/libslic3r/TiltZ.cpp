// Crash Slicer: tilted-planar slicing (Spike 0).
//
// A PrintObject pipeline step (posTilt) that shears the toolpaths of every layer
// above tilt_start_z, so the layers print on a tilted plane instead of flat.
// Modeled on ContourZ.cpp: it reuses the same per-point Z mechanism (a Polyline3
// carrying an offset from the layer's nominal Z, protected by z_contoured and
// emitted by the z_contoured branch in GCode.cpp) and the same extrusion-tree
// walk. It is simpler than contouring: the displacement is analytic, so there is
// no mesh, no ray-casting, no resampling, and no clamping.
//
// Spike 0 deliberately skips the mesh pre-transform, so the printed part comes
// out sheared. The motion is the deliverable, not the geometry.

#include "Exception.hpp"
#include "ExtrusionEntity.hpp"
#include "ExtrusionEntityCollection.hpp"
#include "Layer.hpp"
#include "Point.hpp"
#include "Print.hpp"
#include "TiltZ.hpp"
#include "libslic3r.h"
#include <cmath>
#include <string>
#include <typeinfo>

namespace Slic3r {

static void tilt_extrusion_entity(const ZDisplacementField &field, ExtrusionEntity *extr);

// Shear a single path in place: add the field's vertical offset to every point's
// Z, then flag it so simplification and arc fitting leave the per-point Z alone
// and so GCode.cpp emits it as coordinated XYZ motion.
static void tilt_extrusion_path(const ZDisplacementField &field, ExtrusionPath &path)
{
    for (Point3 &p : path.polyline.points) {
        double off_mm = field.offset(unscale_(p.x()), unscale_(p.y()));
        p.z() += coord_t(std::llround(scale_(off_mm)));
    }
    // z_contoured routes the path through the per-point-Z emission branch and
    // protects it from simplify/arc-fit. z_tilted additionally tells that branch
    // this is a shear, which needs no flow compensation (DESIGN.md 2.1).
    path.z_contoured = true;
    path.z_tilted = true;
}

static void tilt_extrusion_multipath(const ZDisplacementField &field, ExtrusionMultiPath &multipath)
{
    for (ExtrusionPath &path : multipath.paths) {
        tilt_extrusion_path(field, path);
    }
}

static void tilt_extrusion_loop(const ZDisplacementField &field, ExtrusionLoop &loop)
{
    for (ExtrusionPath &path : loop.paths) {
        tilt_extrusion_path(field, path);
    }
}

static void tilt_extrusion_collection(const ZDisplacementField &field, ExtrusionEntityCollection &collection)
{
    for (ExtrusionEntity *entity : collection.entities) {
        tilt_extrusion_entity(field, entity);
    }
}

// dynamic_cast dispatch over the extrusion tree, mirroring ContourZ. Sloped path
// types are thrown on rather than silently skipped: a silent skip would leave a
// partially transformed layer that is hard to diagnose.
static void tilt_extrusion_entity(const ZDisplacementField &field, ExtrusionEntity *extr)
{
    const ExtrusionPathSloped *sloped = dynamic_cast<const ExtrusionPathSloped*>(extr);
    if (sloped != nullptr) {
        throw RuntimeError("TiltZ: ExtrusionPathSloped not implemented");
    }

    ExtrusionMultiPath *multipath = dynamic_cast<ExtrusionMultiPath*>(extr);
    if (multipath != nullptr) {
        tilt_extrusion_multipath(field, *multipath);
        return;
    }

    ExtrusionPath *path = dynamic_cast<ExtrusionPath*>(extr);
    if (path != nullptr) {
        tilt_extrusion_path(field, *path);
        return;
    }

    ExtrusionLoop *loop = dynamic_cast<ExtrusionLoop*>(extr);
    if (loop != nullptr) {
        tilt_extrusion_loop(field, *loop);
        return;
    }

    const ExtrusionLoopSloped *loop_sloped = dynamic_cast<const ExtrusionLoopSloped*>(extr);
    if (loop_sloped != nullptr) {
        throw RuntimeError("TiltZ: ExtrusionLoopSloped not implemented");
    }

    ExtrusionEntityCollection *collection = dynamic_cast<ExtrusionEntityCollection*>(extr);
    if (collection != nullptr) {
        tilt_extrusion_collection(field, *collection);
        return;
    }

    throw RuntimeError("TiltZ: ExtrusionEntity type not implemented: " + std::string(typeid(*extr).name()));
}

void Layer::make_tilt_z()
{
    static constexpr double deg2rad = 3.14159265358979323846 / 180.0;

    for (LayerRegion *region : this->regions()) {
        const PrintRegionConfig &config = region->region().config();
        if (!config.tilt_enabled)
            continue;
        // Crash Slicer: with the region split (design 2026-09-11 section 2a) the tilt
        // and base sections are separate regions of the same config. Shear only the
        // tilt section; the base region stays flat even above start_z. The paired base
        // region shares tilt_enabled, so is_tilt_section is what distinguishes them.
        if (!region->region().is_tilt_section())
            continue;
        // No print_z >= start_z guard: the tilt region only holds tilt-section geometry
        // (empty elsewhere), and with the tilted wedge boundary its lowest layer can sit
        // below start_z on the downhill side. Every tilt-region layer must shear so its
        // bottom lands on the boundary plane; a print_z gate would leave the lowest layers
        // flat and reopen the interface void.

        // Unlike contouring, which only follows top surfaces, the whole layer
        // plane tilts, so every extrusion role is sheared, not a subset.
        //
        // The shear reference is proj_max: the slicer lifted this section up in the nominal
        // layer stack by tan(theta)*proj_max so it prints above the finished base wedge, and
        // the drop here (offset <= 0, zero at proj_max) lands it back on the tilted boundary.
        // proj_max is derived from the same (scaled, centered) object bounding box as the
        // slicer's compute_object_tilt_params, so the two agree exactly.
        const double phi = config.tilt_azimuth * deg2rad;
        const BoundingBox bb = this->object()->bounding_box();
        double proj_min = 0., proj_max = 0.;
        tilt_projection_bounds(unscale<double>(bb.min.x()), unscale<double>(bb.min.y()),
                               unscale<double>(bb.max.x()), unscale<double>(bb.max.y()),
                               phi, proj_min, proj_max);
        ShearField field(config.tilt_angle * deg2rad, phi, proj_max);
        tilt_extrusion_collection(field, region->fills);
        tilt_extrusion_collection(field, region->perimeters);
    }
}

} // namespace Slic3r
