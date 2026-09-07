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

} // namespace Slic3r

#endif // slic3r_TiltZ_hpp_
