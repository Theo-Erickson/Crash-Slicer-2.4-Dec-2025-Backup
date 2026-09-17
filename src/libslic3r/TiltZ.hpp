#ifndef slic3r_TiltZ_hpp_
#define slic3r_TiltZ_hpp_

#include <cmath>

namespace Slic3r {

// Crash Slicer: tilted-planar slicing (Spike 0).
//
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

// Crash Slicer: min and max of the shear projection proj = x*cos(phi) + y*sin(phi)
// over an axis-aligned XY box (unscaled mm). Shared by the slicer (boundary cut and
// tilt-stack shift) and by make_tilt_z (shear drop reference) so they agree on
// proj_min / proj_max for the same object.
inline void tilt_projection_bounds(double min_x, double min_y, double max_x, double max_y,
                                   double phi, double &proj_min, double &proj_max)
{
    const double c = std::cos(phi), s = std::sin(phi);
    const double corners[4] = {
        min_x * c + min_y * s,
        min_x * c + max_y * s,
        max_x * c + min_y * s,
        max_x * c + max_y * s
    };
    proj_min = proj_max = corners[0];
    for (int i = 1; i < 4; ++i) {
        if (corners[i] < proj_min) proj_min = corners[i];
        if (corners[i] > proj_max) proj_max = corners[i];
    }
}

// z' = z + tan(theta) * (x*cos(phi) + y*sin(phi) - proj_ref)
//
// theta is the tilt angle from horizontal, phi is the azimuth of the tilt
// direction in the XY plane. Holds the vertical layer gap constant, which is
// the gap a vertical nozzle actually squishes along, so no flow compensation
// is required.
//
// proj_ref shifts the projection origin. Crash Slicer sets it to proj_max so the
// offset is always <= 0: the tilt section, which is placed above the finished base
// wedge in the nominal layer stack, is dropped back down onto the tilted boundary
// (zero drop at the uphill edge proj_max, full tan(theta)*span drop at proj_min).
// proj_ref = 0 reproduces the plain forward shear.
class ShearField : public ZDisplacementField
{
public:
    ShearField(double theta_rad, double phi_rad, double proj_ref = 0.0)
        : m_tan_theta(std::tan(theta_rad))
        , m_cos_phi(std::cos(phi_rad))
        , m_sin_phi(std::sin(phi_rad))
        , m_proj_ref(proj_ref)
    {}

    double offset(double x, double y) const override
    {
        return m_tan_theta * (x * m_cos_phi + y * m_sin_phi - m_proj_ref);
    }

private:
    double m_tan_theta;
    double m_cos_phi;
    double m_sin_phi;
    double m_proj_ref;
};

} // namespace Slic3r

#endif // slic3r_TiltZ_hpp_
