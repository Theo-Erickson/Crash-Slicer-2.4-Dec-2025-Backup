#pragma once

#include "libslic3r/AlignmentSnap.hpp"
#include "slic3r/GUI/GLTexture.hpp"

#include <chrono>
#include <optional>
#include <utility>

class wxKeyEvent;

namespace Slic3r {
class Model;
namespace GUI {
struct Camera;
class Selection;

// Orca: alignment snapping while dragging objects on the plate. Owns the user settings and the
// per-drag state, draws the settings panel, the guides and the idle alignment targets.
// The geometry lives in libslic3r/AlignmentSnap; GLCanvas3D only forwards its events here.
class AlignmentSnapTool
{
public:
    // Settings are kept in the "snap_align" AppConfig section.
    void load_settings();
    void save_settings() const;

    // The panel opened by the "snap_align" toolbar button, its top left corner at (x, y).
    void render_panel(float x, float y, float scale);

    // While the panel waits for a suppress key, takes the key events. Returns true if it used one.
    bool on_key(const wxKeyEvent& evt);
    void stop_key_capture() { m_listening_key = false; }

    // Drag lifecycle: the selection is about to move, moves by raw_delta, and was released.
    void  begin_drag(const Model& model, const Selection& selection);
    Vec3d snap_delta(const Vec3d& raw_delta, double px_per_mm);
    void  end_drag();

    // Draws the drag guides (and their fade-out), or the targets of an idle selection when
    // show_targets is true. Returns true while the canvas must keep repainting for the fade.
    bool render(const Model* model, const Selection& selection, const BoundingBoxf& bed, const Camera& camera, bool dragging, bool show_targets);

    bool has_targets() const { return !m_targets.spots.empty(); }
    // XY offset that moves the selection onto the target under the mouse, if there is one.
    std::optional<Vec2d> hovered_target_offset() const;
    // A click that placed the object eats its own button release.
    void swallow_next_left_up() { m_hover_spot = -1; m_swallow_left_up = true; }
    bool take_swallowed_left_up() { return std::exchange(m_swallow_left_up, false); }

private:
    void render_guides(const Camera& camera, float alpha);
    void render_targets(const Model& model, const Selection& selection, const BoundingBoxf& bed, const Camera& camera);

    AlignmentSnap::SnapSettings m_settings;
    bool                        m_advanced_mode = false;
    int                         m_suppress_key  = 0;     // wx keycode that bypasses snapping; 0 = none
    bool                        m_listening_key = false; // the panel is waiting to capture a key
    // Guide colors (RGBA 0..1). Defaults: green / gray / pink.
    float                       m_color_line[4]  = { 0.220f, 0.698f, 0.298f, 0.922f };
    float                       m_color_ghost[4] = { 0.627f, 0.627f, 0.627f, 0.745f };
    float                       m_color_badge[4] = { 0.902f, 0.310f, 0.502f, 1.000f };
    // Illustrations in the panel's tooltips, loaded on first use.
    GLTexture                   m_tex_edge, m_tex_center, m_tex_contact, m_tex_row;
    bool                        m_tex_loaded = false;

    AlignmentSnap::SnapState             m_state;     // hysteresis across drag frames
    BoundingBoxf                         m_mover_start; // XY box of the selection at drag start
    std::vector<AlignmentSnap::Neighbor> m_neighbors; // neighbor boxes gathered at drag start
    AlignmentSnap::SnapResult            m_guides;    // guides of the current frame
    bool                                 m_fading = false;
    std::chrono::steady_clock::time_point m_fade_start;
    AlignmentSnap::TargetSet             m_targets;      // rails and landing spots of the idle selection
    BoundingBoxf                         m_targets_mover; // selection XY box the targets were built for
    int                                  m_hover_spot      = -1;
    bool                                 m_swallow_left_up = false;
};

} // namespace GUI
} // namespace Slic3r
