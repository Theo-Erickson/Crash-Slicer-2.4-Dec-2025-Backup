#include "AlignmentSnapTool.hpp"

#include "libslic3r/AppConfig.hpp"
#include "libslic3r/LocalesUtils.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Utils.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/CameraUtils.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/ImGuiWrapper.hpp"
#include "slic3r/GUI/Selection.hpp"
#include "slic3r/GUI/SyntheticInput.hpp"

#include <imgui/imgui.h>
#include <boost/format.hpp>
#include <wx/event.h>

#include <algorithm>
#include <cmath>

namespace Slic3r {
namespace GUI {

// The suppress key is limited to modifiers (0 = none) so it can be polled on all platforms.
static bool is_suppress_key(int kc)
{
    return kc == 0 || kc == WXK_ALT || kc == WXK_CONTROL || kc == WXK_SHIFT;
}

static BoundingBoxf xy_box(const BoundingBoxf3& bb)
{
    return BoundingBoxf(Vec2d(bb.min.x(), bb.min.y()), Vec2d(bb.max.x(), bb.max.y()));
}

// XY footprints of every instance except the selected ones; sibling instances stay targets.
static std::vector<AlignmentSnap::Neighbor> collect_neighbors(const Model& model, const Selection& selection)
{
    std::vector<AlignmentSnap::Neighbor> out;
    const Selection::ObjectIdxsToInstanceIdxsMap& sel_content = selection.get_content();
    for (int oi = 0; oi < (int)model.objects.size(); ++oi) {
        const ModelObject* mo = model.objects[oi];
        if (mo == nullptr) continue;
        const auto sel_it = sel_content.find(oi);
        for (size_t ii = 0; ii < mo->instances.size(); ++ii) {
            if (sel_it != sel_content.end() && sel_it->second.count((int)ii)) continue;
            out.push_back(AlignmentSnap::Neighbor{ xy_box(mo->instance_bounding_box(ii, false)), oi });
        }
    }
    return out;
}

static ImVec2 to_screen(const Camera& camera, double x, double y)
{
    const Slic3r::Point p = CameraUtils::project(camera, Vec3d(x, y, 0.0));
    return ImVec2((float)p.x(), (float)p.y());
}

static ImU32 color_u32(const float c[4], float alpha)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3] * alpha));
}

void AlignmentSnapTool::load_settings()
{
    auto* cfg = wxGetApp().app_config;
    auto getf = [&](const char* k, double def) {
        std::string v = cfg->get("snap_align", k);
        return v.empty() ? def : std::stod(v);
    };
    auto getb = [&](const char* k, bool def) {
        std::string v = cfg->get("snap_align", k);
        return v.empty() ? def : (v == "1" || v == "true");
    };
    m_settings.enabled             = getb("enabled", false);
    m_settings.sensitivity_px      = getf("sensitivity_px", 8.0);
    m_settings.strength_px         = getf("strength_px", 6.0);
    m_settings.edge_align          = getb("edge_align", true);
    m_settings.center_align        = getb("center_align", true);
    m_settings.contact             = getb("contact", true);
    m_settings.spacing_propagation = getb("spacing_propagation", true);
    m_settings.gap_snap            = getb("gap_snap", false);
    m_settings.gap_mm              = std::max(0.5, getf("gap_mm", 5.0));
    m_settings.show_targets        = getb("show_targets", true);
    m_advanced_mode                = getb("advanced_mode", false);
    m_suppress_key                 = (int)getf("suppress_keycode", (double)WXK_ALT);
    if (!is_suppress_key(m_suppress_key))
        m_suppress_key = WXK_ALT;
    auto hex_to_col = [&](const char* k, float c[4]) {
        std::string s = cfg->get("snap_align", k);
        if (s.size() < 8) return;
        auto h = [&](int i) { return (float)std::stoi(s.substr(i, 2), nullptr, 16) / 255.0f; };
        c[0] = h(0); c[1] = h(2); c[2] = h(4); c[3] = h(6);
    };
    hex_to_col("line_color",  m_color_line);
    hex_to_col("ghost_color", m_color_ghost);
    hex_to_col("badge_color", m_color_badge);
}

void AlignmentSnapTool::save_settings() const
{
    auto* cfg = wxGetApp().app_config;
    cfg->set("snap_align", "enabled",             m_settings.enabled ? "1" : "0");
    cfg->set("snap_align", "sensitivity_px",      float_to_string_decimal_point(m_settings.sensitivity_px));
    cfg->set("snap_align", "strength_px",         float_to_string_decimal_point(m_settings.strength_px));
    cfg->set("snap_align", "edge_align",          m_settings.edge_align ? "1" : "0");
    cfg->set("snap_align", "center_align",        m_settings.center_align ? "1" : "0");
    cfg->set("snap_align", "contact",             m_settings.contact ? "1" : "0");
    cfg->set("snap_align", "spacing_propagation", m_settings.spacing_propagation ? "1" : "0");
    cfg->set("snap_align", "gap_snap",            m_settings.gap_snap ? "1" : "0");
    cfg->set("snap_align", "gap_mm",              float_to_string_decimal_point(m_settings.gap_mm));
    cfg->set("snap_align", "show_targets",        m_settings.show_targets ? "1" : "0");
    cfg->set("snap_align", "advanced_mode",       m_advanced_mode ? "1" : "0");
    cfg->set("snap_align", "suppress_keycode",    std::to_string(m_suppress_key));
    auto col_to_hex = [](const float c[4]) {
        char buf[10];
        snprintf(buf, sizeof(buf), "%02X%02X%02X%02X",
                 (int)(c[0] * 255 + 0.5f), (int)(c[1] * 255 + 0.5f), (int)(c[2] * 255 + 0.5f), (int)(c[3] * 255 + 0.5f));
        return std::string(buf);
    };
    cfg->set("snap_align", "line_color",  col_to_hex(m_color_line));
    cfg->set("snap_align", "ghost_color", col_to_hex(m_color_ghost));
    cfg->set("snap_align", "badge_color", col_to_hex(m_color_badge));
}

bool AlignmentSnapTool::on_key(const wxKeyEvent& evt)
{
    if (!m_listening_key)
        return false;
    // Only modifiers are accepted: wxGetKeyState() can't poll other keys on every platform (wxGTK).
    if (evt.GetEventType() == wxEVT_KEY_DOWN) {
        const int kc = evt.GetKeyCode();
        if (kc == WXK_ESCAPE || is_suppress_key(kc)) {
            m_listening_key = false;
            if (kc != WXK_ESCAPE) {
                m_suppress_key = kc;
                save_settings();
            }
        }
    }
    return true;
}

void AlignmentSnapTool::begin_drag(const Model& model, const Selection& selection)
{
    m_neighbors.clear();
    m_state  = AlignmentSnap::SnapState{};
    m_guides = AlignmentSnap::SnapResult{};
    if (m_settings.enabled) {
        m_mover_start = xy_box(selection.get_bounding_box());
        m_neighbors   = collect_neighbors(model, selection);
    }
}

Vec3d AlignmentSnapTool::snap_delta(const Vec3d& raw_delta, double px_per_mm)
{
    // The suppress key held down bypasses snapping.
    const bool suppressed = m_suppress_key != 0 && get_key_state(wxKeyCode(m_suppress_key));
    if (!m_settings.enabled || suppressed || m_neighbors.empty()) {
        m_guides = AlignmentSnap::SnapResult{};
        return raw_delta;
    }
    m_guides = AlignmentSnap::compute_snap(m_mover_start, Vec2d(raw_delta.x(), raw_delta.y()), m_neighbors, m_settings, px_per_mm, m_state);
    return Vec3d(m_guides.corrected_delta.x(), m_guides.corrected_delta.y(), raw_delta.z());
}

void AlignmentSnapTool::end_drag()
{
    // Keep the guides and fade them out instead of clearing them at once.
    m_neighbors.clear();
    if (!m_guides.lines.empty() || !m_guides.ghosts.empty() || !m_guides.badges.empty()) {
        m_fading     = true;
        m_fade_start = std::chrono::steady_clock::now();
    }
    m_state = AlignmentSnap::SnapState{};
}

std::optional<Vec2d> AlignmentSnapTool::hovered_target_offset() const
{
    if (m_hover_spot < 0 || m_hover_spot >= (int)m_targets.spots.size())
        return std::nullopt;
    return Vec2d(m_targets.spots[m_hover_spot].footprint.min - m_targets_mover.min);
}

bool AlignmentSnapTool::render(const Model* model, const Selection& selection, const BoundingBoxf& bed, const Camera& camera, bool dragging, bool show_targets)
{
    if (show_targets && m_settings.enabled && m_settings.show_targets && model != nullptr)
        render_targets(*model, selection, bed, camera);
    else {
        m_targets    = AlignmentSnap::TargetSet{};
        m_hover_spot = -1;
    }

    static const float FADE_SECONDS = 0.6f; // linger + fade-out after release
    float alpha = 1.0f;
    if (dragging)
        m_fading = false;
    else if (m_fading) {
        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_fade_start).count();
        if (elapsed >= FADE_SECONDS) {
            m_fading = false;
            m_guides = AlignmentSnap::SnapResult{};
            return false;
        }
        alpha = 1.0f - elapsed / FADE_SECONDS;
    }
    else
        return false;

    render_guides(camera, alpha);
    return m_fading;
}

// The guides of the active drag, drawn as a screen-space overlay.
void AlignmentSnapTool::render_guides(const Camera& camera, float alpha)
{
    static const float LINE_WIDTH  = 2.0f;
    static const float GHOST_WIDTH = 1.5f;
    const ImU32 line_col  = color_u32(m_color_line, alpha);
    const ImU32 ghost_col = color_u32(m_color_ghost, alpha);
    const ImU32 badge_col = color_u32(m_color_badge, alpha);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    for (const auto& g : m_guides.ghosts) {
        const ImVec2 c0 = to_screen(camera, g.bbox.min.x(), g.bbox.min.y());
        const ImVec2 c1 = to_screen(camera, g.bbox.max.x(), g.bbox.min.y());
        const ImVec2 c2 = to_screen(camera, g.bbox.max.x(), g.bbox.max.y());
        const ImVec2 c3 = to_screen(camera, g.bbox.min.x(), g.bbox.max.y());
        dl->AddLine(c0, c1, ghost_col, GHOST_WIDTH);
        dl->AddLine(c1, c2, ghost_col, GHOST_WIDTH);
        dl->AddLine(c2, c3, ghost_col, GHOST_WIDTH);
        dl->AddLine(c3, c0, ghost_col, GHOST_WIDTH);
    }
    for (const auto& gl : m_guides.lines) {
        const bool x = gl.axis == AlignmentSnap::Axis::X;
        dl->AddLine(x ? to_screen(camera, gl.coord, gl.span_lo) : to_screen(camera, gl.span_lo, gl.coord),
                    x ? to_screen(camera, gl.coord, gl.span_hi) : to_screen(camera, gl.span_hi, gl.coord), line_col, LINE_WIDTH);
    }
    for (const auto& bd : m_guides.badges) {
        dl->AddLine(to_screen(camera, bd.a.x(), bd.a.y()), to_screen(camera, bd.b.x(), bd.b.y()), badge_col, GHOST_WIDTH);
        const Vec2d mid = 0.5 * (bd.a + bd.b);
        char buf[32];
        snprintf(buf, sizeof(buf), "%.2f", bd.value_mm);
        const ImVec2 mp = to_screen(camera, mid.x(), mid.y());
        dl->AddText(ImVec2(mp.x + 4.0f, mp.y - 6.0f), badge_col, buf);
    }
}

// Rails and landing spots for the idle selection; tracks the spot under the mouse.
void AlignmentSnapTool::render_targets(const Model& model, const Selection& selection, const BoundingBoxf& bed, const Camera& camera)
{
    m_targets_mover = xy_box(selection.get_bounding_box());
    m_targets       = AlignmentSnap::list_targets(m_targets_mover, collect_neighbors(model, selection), m_settings);

    // Drop landing spots that fall off the bed.
    auto& spots = m_targets.spots;
    spots.erase(std::remove_if(spots.begin(), spots.end(), [&bed](const AlignmentSnap::TargetSpot& sp) {
        return sp.footprint.min.x() < bed.min.x() - EPSILON || sp.footprint.min.y() < bed.min.y() - EPSILON
            || sp.footprint.max.x() > bed.max.x() + EPSILON || sp.footprint.max.y() > bed.max.y() + EPSILON;
    }), spots.end());

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    // ImDrawList has no dashed lines, so dash in screen space.
    auto dashed = [dl](ImVec2 a, ImVec2 b, ImU32 col, float w) {
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 1.0f) return;
        const float dash = 6.0f, gap = 4.0f;
        for (float t = 0.0f; t < len; t += dash + gap) {
            const float t1 = std::min(t + dash, len);
            dl->AddLine(ImVec2(a.x + dx * t / len, a.y + dy * t / len), ImVec2(a.x + dx * t1 / len, a.y + dy * t1 / len), col, w);
        }
    };

    for (const AlignmentSnap::GuideLine& g : m_targets.rails) {
        const bool x = g.axis == AlignmentSnap::Axis::X;
        dashed(x ? to_screen(camera, g.coord, g.span_lo) : to_screen(camera, g.span_lo, g.coord),
               x ? to_screen(camera, g.coord, g.span_hi) : to_screen(camera, g.span_hi, g.coord), color_u32(m_color_ghost, 0.6f), 1.0f);
    }

    // Hover: the spot whose projected footprint contains the mouse (projection keeps it convex).
    const ImGuiIO& io = ImGui::GetIO();
    m_hover_spot = -1;
    for (int i = 0; i < (int)spots.size(); ++i) {
        const BoundingBoxf& f = spots[i].footprint;
        const ImVec2 q[4] = { to_screen(camera, f.min.x(), f.min.y()), to_screen(camera, f.max.x(), f.min.y()),
                              to_screen(camera, f.max.x(), f.max.y()), to_screen(camera, f.min.x(), f.max.y()) };
        bool inside = !io.WantCaptureMouse;
        int  sign   = 0;
        for (int k = 0; k < 4 && inside; ++k) {
            const ImVec2& a = q[k];
            const ImVec2& b = q[(k + 1) % 4];
            const float cross = (b.x - a.x) * (io.MousePos.y - a.y) - (b.y - a.y) * (io.MousePos.x - a.x);
            const int s = cross > 0.0f ? 1 : (cross < 0.0f ? -1 : 0);
            if (s != 0) {
                if (sign != 0 && s != sign) inside = false;
                sign = s;
            }
        }
        if (inside && m_hover_spot < 0)
            m_hover_spot = i;

        if (m_hover_spot == i) {
            dl->AddQuadFilled(q[0], q[1], q[2], q[3], color_u32(m_color_line, 0.25f));
            dl->AddQuad(q[0], q[1], q[2], q[3], color_u32(m_color_line, 1.0f), 2.0f);
        } else
            for (int k = 0; k < 4; ++k)
                dashed(q[k], q[(k + 1) % 4], color_u32(m_color_line, 0.8f), 1.5f);
    }

    if (m_hover_spot >= 0) {
        const AlignmentSnap::TargetSpot& sp = spots[m_hover_spot];
        const std::string name = (sp.neighbor_id >= 0 && sp.neighbor_id < (int)model.objects.size())
            ? model.objects[sp.neighbor_id]->name : std::string();
        std::string what;
        switch (sp.kind) {
        case AlignmentSnap::SpotKind::Contact: what = (boost::format(_u8L("Touch %1%")) % name).str(); break;
        case AlignmentSnap::SpotKind::Gap:     what = (boost::format(_u8L("%1% mm from %2%")) % float_to_string_decimal_point(m_settings.gap_mm, 1) % name).str(); break;
        case AlignmentSnap::SpotKind::Row:     what = _u8L("Continue the row"); break;
        }
        ImGui::SetTooltip("%s\n%s", what.c_str(), _u8L("(click to place)").c_str());
    }
}

void AlignmentSnapTool::render_panel(float x, float y, float scale)
{
    ImGuiWrapper* imgui = wxGetApp().imgui();
    imgui->set_next_window_pos(x, y, ImGuiCond_Always, 0.0f, 0.0f);

    ImGuiWrapper::push_toolbar_style(scale);
    imgui->begin(_L("Snap options"), ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize
                 | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    // Lazy-load the illustration textures (needs a live GL context — we are in the render pass).
    if (!m_tex_loaded) {
        const std::string dir = resources_dir() + "/images/";
        m_tex_edge.load_from_svg_file(   dir + "snap_edge.svg",    false, false, false, 200);
        m_tex_center.load_from_svg_file( dir + "snap_center.svg",  false, false, false, 200);
        m_tex_contact.load_from_svg_file(dir + "snap_contact.svg", false, false, false, 200);
        m_tex_row.load_from_svg_file(    dir + "snap_row.svg",     false, false, false, 200);
        m_tex_loaded = true;
    }

    // Show a hover tooltip for the widget just submitted (works even when greyed out).
    auto tip = [](const std::string& s) {
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", s.c_str());
    };
    // Tooltip with an illustration image below the text.
    auto tip_img = [](const std::string& s, const GLTexture& tex) {
        if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) return;
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(230.0f);
        ImGui::TextUnformatted(s.c_str());
        ImGui::PopTextWrapPos();
        if (tex.get_id() != 0 && tex.get_width() > 0) {
            const float w = 160.0f;
            const float h = w * (float)tex.get_height() / (float)tex.get_width();
            ImGui::Image((ImTextureID)(intptr_t)tex.get_id(), ImVec2(w, h));
        }
        ImGui::EndTooltip();
    };
    // Human-readable name for a wx keycode (for the suppress-key control + hint).
    auto key_name = [](int kc) -> std::string {
        switch (kc) {
        case 0:           return _u8L("None");
        case WXK_ALT:     return "Alt";
        case WXK_CONTROL: return "Ctrl";
        case WXK_SHIFT:   return "Shift";
        default:          return "Key " + std::to_string(kc);
        }
    };

    bool dirty = false;
    dirty |= imgui->bbl_checkbox(_L("Enable snapping"), m_settings.enabled);
    tip(_utf8(L("Master switch for bounding-box snapping while dragging objects on the plate.\nHold the suppress key during a drag to bypass it temporarily.")));
    ImGui::Separator();

    // Sub-options only apply when snapping is enabled -> grey them out and make them inert
    // when it isn't. (This ImGui build predates BeginDisabled, so dim via alpha + commit-guard.)
    const bool en = m_settings.enabled;
    if (!en) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);

    // Preset table (both modes). Each preset is a combination of the four snap types.
    struct SnapPreset { const char* name; bool e, c, k, s; };
    static const SnapPreset PRESETS[] = {
        { L("None"),         false, false, false, false },
        { L("Edges"),        true,  false, false, false },
        { L("Centers"),      false, true,  false, false },
        { L("Alignment"),    true,  true,  false, false },
        { L("Contact"),      false, false, true,  false },
        { L("Row building"), false, true,  false, true  },
        { L("Everything"),   true,  true,  true,  true  },
    };
    auto matches = [&](const SnapPreset& p) {
        return m_settings.edge_align == p.e && m_settings.center_align == p.c
            && m_settings.contact == p.k && m_settings.spacing_propagation == p.s;
    };
    const char* cur_preset = L("Custom");
    for (const SnapPreset& p : PRESETS) if (matches(p)) { cur_preset = p.name; break; }

    ImGui::AlignTextToFramePadding();
    imgui->text(_L("Preset"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::BeginCombo("##snap_preset", _u8L(cur_preset).c_str())) {
        for (const SnapPreset& p : PRESETS) {
            const std::string label = _u8L(p.name) + "##" + p.name; // translated text, stable id
            if (ImGui::Selectable(label.c_str(), matches(p)) && en) {
                m_settings.edge_align          = p.e;
                m_settings.center_align        = p.c;
                m_settings.contact             = p.k;
                m_settings.spacing_propagation = p.s;
                dirty = true;
            }
        }
        ImGui::EndCombo();
    }
    tip(_utf8(L("Quick presets that set which snap types are active. Editing an individual type (advanced mode) shows 'Custom'.")));
    { bool v = m_settings.show_targets; if (imgui->bbl_checkbox(_L("Show alignment targets"), v) && en) { m_settings.show_targets = v; dirty = true; } }
    tip(_utf8(L("When one object is selected, show where it can go to align with its neighbors.\nClick a dotted outline to move the object there.")));

    if (m_advanced_mode) {
        ImGui::Separator();
        float sens = (float)m_settings.sensitivity_px;
        if (imgui->slider_float(_L("Sensitivity (px)"), &sens, 2.0f, 30.0f, "%.0f") && en) {
            m_settings.sensitivity_px = sens; dirty = true;
        }
        tip(_utf8(L("How close (in screen pixels) an edge or center must get before it snaps.\nHigher = snaps from farther away.")));
        float strength = (float)m_settings.strength_px;
        if (imgui->slider_float(_L("Strength (px)"), &strength, 0.0f, 30.0f, "%.0f") && en) {
            m_settings.strength_px = strength; dirty = true;
        }
        tip(_utf8(L("Extra distance you must drag to pull out of an engaged snap (stickiness).\nHigher = harder to break away.")));
        ImGui::Separator();
        { bool v = m_settings.edge_align;          if (imgui->bbl_checkbox(_L("Edge alignment"), v)          && en) { m_settings.edge_align = v; dirty = true; } }
        tip_img(_utf8(L("Snap when an edge lines up flush with a neighbor's matching edge (left/right/top/bottom).")), m_tex_edge);
        { bool v = m_settings.center_align;        if (imgui->bbl_checkbox(_L("Center alignment"), v)        && en) { m_settings.center_align = v; dirty = true; } }
        tip_img(_utf8(L("Snap when centers line up, so two objects share a common centerline.")), m_tex_center);
        { bool v = m_settings.contact;             if (imgui->bbl_checkbox(_L("Contact"), v)                 && en) { m_settings.contact = v; dirty = true; } }
        tip_img(_utf8(L("Snap objects so their edges just touch, with no gap and no overlap.")), m_tex_contact);
        { bool v = m_settings.gap_snap;            if (imgui->bbl_checkbox(_L("Fixed gap"), v)               && en) { m_settings.gap_snap = v; dirty = true; } }
        tip_img(_utf8(L("Snap facing edges so the objects sit exactly the gap below apart.")), m_tex_contact);
        if (m_settings.gap_snap) {
            float gap = (float)m_settings.gap_mm;
            if (imgui->slider_float(_L("Gap (mm)"), &gap, 0.5f, 50.0f, "%.1f") && en) {
                m_settings.gap_mm = std::max(0.5f, gap); dirty = true;
            }
            tip(_utf8(L("Distance kept between facing edges when the fixed-gap snap engages.")));
        }
        { bool v = m_settings.spacing_propagation; if (imgui->bbl_checkbox(_L("Propagate spacing (row)"), v) && en) { m_settings.spacing_propagation = v; dirty = true; } }
        tip_img(_utf8(L("Detect an evenly spaced, aligned row of objects and snap the dragged one to continue the same spacing.")), m_tex_row);

        ImGui::Separator();
        imgui->text(_L("Guide colors"));
        const ImGuiColorEditFlags col_flags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf;
        if (ImGui::ColorEdit4((_utf8(L("Alignment line")) + "##snapcolL").c_str(), m_color_line,  col_flags) && en) dirty = true;
        tip(_utf8(L("Color of the alignment guide lines.")));
        if (ImGui::ColorEdit4((_utf8(L("Ghost box")) + "##snapcolG").c_str(),      m_color_ghost, col_flags) && en) dirty = true;
        tip(_utf8(L("Color of the ghosted neighbor footprints.")));
        if (ImGui::ColorEdit4((_utf8(L("Spacing badge")) + "##snapcolB").c_str(),   m_color_badge, col_flags) && en) dirty = true;
        tip(_utf8(L("Color of the row spacing lines and distance labels.")));

        ImGui::Separator();
        ImGui::AlignTextToFramePadding();
        imgui->text(_L("Suppress key"));
        ImGui::SameLine();
        const std::string key_btn = (m_listening_key ? _u8L("Press Alt, Ctrl or Shift... (Esc cancels)") : key_name(m_suppress_key)) + "##snapsetkey";
        if (ImGui::Button(key_btn.c_str()) && en)
            m_listening_key = !m_listening_key;
        tip(_utf8(L("Click, then press Alt, Ctrl or Shift to bind it. Hold that key while dragging to bypass snapping.")));
        ImGui::SameLine();
        if (ImGui::Button((_u8L("None") + "##snapnonekey").c_str()) && en) {
            m_suppress_key = 0; m_listening_key = false; dirty = true;
        }
    }

    if (!en) ImGui::PopStyleVar();

    ImGui::Separator();
    // Simple <-> advanced view toggle (always available, like Inkscape's mode link).
    if (imgui->button(m_advanced_mode ? _L("Simple mode") : _L("Advanced mode"))) {
        m_advanced_mode = !m_advanced_mode;
        dirty = true;
    }
    if (m_suppress_key != 0)
        imgui->text(wxString::Format(_L("Hold %s while dragging to disable snapping."), wxString::FromUTF8(key_name(m_suppress_key).c_str())));
    else
        imgui->text(_L("Snapping has no suppress key."));

    if (dirty)
        save_settings();

    imgui->end();
    ImGuiWrapper::pop_toolbar_style();
}

} // namespace GUI
} // namespace Slic3r
