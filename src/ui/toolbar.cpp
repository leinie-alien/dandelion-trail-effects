#include "toolbar.h"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <limits>
#include <cfloat>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include <variant>
#include <optional>
#include <filesystem>
#include <format>
#include <memory>

#include <imgui/imgui.h>
#include <glad/glad.h>
#include <Eigen/Core>
#include <Eigen/Geometry>
#include "../utils/formatter.hpp" // IWYU pragma: keep
#include <spdlog/spdlog.h>
#include <portable-file-dialogs.h>
#include <stb/stb_image_write.h>

#include "settings.h"
#include "../scene/camera.h"
#include "../scene/object.h"
#include "../utils/math.hpp"
#include "../utils/rendering.hpp"
#include "../utils/kinetic_state.h"
#include "../render/render_engine.h"
#include "../simulation/solver.h"

namespace fs = std::filesystem;
using namespace UI;
using Eigen::AngleAxisf;
using Eigen::Matrix4f;
using Eigen::Quaternionf;
using Eigen::Vector3f;
using std::format;
using std::get_if;
using std::holds_alternative;
using std::make_unique;
using std::optional;
using std::size_t;
using std::string;

constexpr float FLOAT_INF                  = std::numeric_limits<float>::max();
constexpr float POSITION_UNIT              = 0.02f;
constexpr float POSITION_CHANGED_THRESHOLD = squ(POSITION_UNIT) - 1e-6f;
constexpr float ANGLE_UNIT                 = 0.2f;
constexpr float SCALING_UNIT               = 0.1f;
constexpr float PHYSICS_UNIT               = 0.01f;

namespace
{
// 调色板（与 Controller 全局主题保持一致）。
ImVec4 ui_hex(int r, int g, int b, float a = 1.0f)
{
    return ImVec4(static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
                  static_cast<float>(b) / 255.0f, a);
}
const ImVec4 kUiPanel         = ui_hex(32, 37, 45);    // #20252D
const ImVec4 kUiControl       = ui_hex(43, 50, 60);    // #2B323C
const ImVec4 kUiHover         = ui_hex(57, 67, 79);    // #39434F
const ImVec4 kUiBorder        = ui_hex(52, 60, 71);    // #343C47
const ImVec4 kUiText          = ui_hex(224, 229, 235); // #E0E5EB
const ImVec4 kUiTextDim       = ui_hex(146, 158, 172); // #929EAC
const ImVec4 kUiAccent        = ui_hex(88, 188, 208);  // #58BCD0
const ImVec4 kUiAccentHi      = ui_hex(112, 204, 222);
const ImVec4 kUiAccentLo      = ui_hex(62, 146, 164);
const ImVec4 kUiSelectedBg    = ui_hex(47, 68, 79);
const ImVec4 kUiSelectedHover = ui_hex(54, 80, 92);

ImU32 ui_u32(const ImVec4& c)
{
    return ImGui::ColorConvertFloat4ToU32(c);
}

// 属性表排版状态：记录当前属性表的标签/数值列宽（物理像素）。
float g_prop_label_width = 120.0f;
float g_prop_value_width = 180.0f;

void draw_section_title(const char* title)
{
    const ImVec2 p      = ImGui::GetCursorScreenPos();
    const float  line_h = ImGui::GetTextLineHeight();
    ImDrawList*  dl     = ImGui::GetWindowDrawList();
    dl->AddRectFilled(
        ImVec2(p.x, p.y + px(2.0f)), ImVec2(p.x + px(3.0f), p.y + line_h - px(1.0f)),
        ui_u32(kUiAccent), px(1.5f)
    );
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + px(8.0f));
    ImGui::TextUnformatted(title);
    ImGui::Separator();
}

bool toggle_button(const char* id, const char* label, bool selected, const ImVec2& size,
                   bool disabled = false)
{
    const ImVec2 text_size = ImGui::CalcTextSize(label);
    const ImVec2 actual(size.x > 0.0f ? size.x : text_size.x + px(16.0f),
                        size.y > 0.0f ? size.y : ImGui::GetFrameHeight());
    ImGui::PushID(id);
    const bool clicked = ImGui::InvisibleButton("##toggle", actual);
    const bool hovered = ImGui::IsItemHovered();
    const bool held    = ImGui::IsItemActive();
    const ImVec2 p0    = ImGui::GetItemRectMin();
    const ImVec2 p1    = ImGui::GetItemRectMax();
    ImGui::PopID();

    ImU32 bg = selected ? ui_u32(kUiSelectedBg) : ui_u32(kUiControl);
    if (!disabled && hovered) bg = ui_u32(selected ? kUiSelectedHover : kUiHover);
    if (!disabled && held) bg = ui_u32(kUiSelectedBg);
    if (disabled) bg = ui_u32(ui_hex(36, 42, 51));
    const float rounding = px(3.0f);
    ImDrawList* dl       = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, p1, bg, rounding);
    dl->AddRect(
        p0, p1, ui_u32(disabled ? kUiBorder : (selected ? kUiAccent : kUiBorder)), rounding, 0,
        px(selected && !disabled ? 1.4f : 1.0f)
    );
    const ImVec2 tp(p0.x + (p1.x - p0.x - text_size.x) * 0.5f,
                    p0.y + (p1.y - p0.y - text_size.y) * 0.5f);
    dl->AddText(tp, ui_u32(disabled ? kUiTextDim : kUiText), label);
    return !disabled && clicked;
}

bool accent_button(const char* label, const ImVec2& size)
{
    const ImVec2 actual(size.x, size.y > 0.0f ? size.y : ImGui::GetFrameHeight());
    ImGui::PushID(label);
    const bool clicked = ImGui::InvisibleButton("##accent", actual);
    const bool hovered = ImGui::IsItemHovered();
    const bool held    = ImGui::IsItemActive();
    const ImVec2 p0    = ImGui::GetItemRectMin();
    const ImVec2 p1    = ImGui::GetItemRectMax();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 bg = ui_u32(held ? kUiAccentLo : hovered ? kUiAccentHi : kUiAccent);
    dl->AddRectFilled(p0, p1, bg, px(3.0f));
    dl->AddRect(p0, p1, ui_u32(kUiAccent), px(3.0f), 0, px(1.0f));
    const ImVec2 ts = ImGui::CalcTextSize(label);
    const ImVec2 tp(p0.x + (p1.x - p0.x - ts.x) * 0.5f, p0.y + (p1.y - p0.y - ts.y) * 0.5f);
    dl->AddText(tp, ui_u32(ui_hex(14, 18, 24)), label);
    return clicked;
}

bool preset_button(const char* label, const ImVec4& swatch, bool selected, const ImVec2& size)
{
    ImGui::PushID(label);
    const bool clicked = ImGui::InvisibleButton("##preset", size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held    = ImGui::IsItemActive();
    const ImVec2 p0    = ImGui::GetItemRectMin();
    const ImVec2 p1    = ImGui::GetItemRectMax();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 bg = selected ? ui_u32(kUiSelectedBg) : ui_u32(kUiControl);
    if (hovered) bg = ui_u32(selected ? kUiSelectedHover : kUiHover);
    if (held) bg = ui_u32(kUiSelectedBg);
    const float rounding = px(3.0f);
    dl->AddRectFilled(p0, p1, bg, rounding);
    dl->AddRect(
        p0, p1, ui_u32(selected ? kUiAccent : kUiBorder), rounding, 0,
        px(selected ? 1.4f : 1.0f)
    );
    const float  bar_w = px(3.0f);
    const float  bar_h = std::min(size.y * 0.55f, px(15.0f));
    const ImVec2 b0(p0.x + px(6.0f), p0.y + (p1.y - p0.y - bar_h) * 0.5f);
    dl->AddRectFilled(b0, ImVec2(b0.x + bar_w, b0.y + bar_h), ui_u32(swatch), px(1.5f));
    const ImVec2 ts = ImGui::CalcTextSize(label);
    const float  tx = p0.x + px(14.0f);
    const float  ty = p0.y + (p1.y - p0.y - ts.y) * 0.5f;
    dl->PushClipRect(
        ImVec2(p0.x + px(10.0f), p0.y), ImVec2(p1.x - px(2.0f), p1.y), true
    );
    dl->AddText(ImVec2(tx, ty), ui_u32(kUiText), label);
    dl->PopClipRect();
    return clicked;
}

void toolbar_divider(float height)
{
    ImGui::SameLine(0.0f, px(5.0f));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(px(1.0f), height));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddLine(
        ImVec2(p.x, p.y + px(2.0f)), ImVec2(p.x, p.y + height - px(2.0f)), ui_u32(kUiBorder),
        px(1.0f)
    );
    ImGui::SameLine(0.0f, px(5.0f));
}

// ---------- 统一属性排版（左标签 / 右控件，标签可换行、Tooltip 说明） ----------
bool begin_properties(const char* id)
{
    const float avail  = std::max(ImGui::GetContentRegionAvail().x, px(120.0f));
    g_prop_label_width = std::max(px(58.0f), avail * 0.40f - px(5.0f));
    g_prop_value_width = std::max(px(78.0f), avail * 0.60f - px(8.0f));
    const bool ok = ImGui::BeginTable(
        id, 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings
    );
    if (ok) {
        ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthStretch, 0.40f);
        ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch, 0.60f);
    }
    return ok;
}

void end_properties()
{
    ImGui::EndTable();
}

void prop_row_begin(const char* label, const char* tooltip = nullptr)
{
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::AlignTextToFramePadding();
    const float wrap_w = std::max(g_prop_label_width, px(30.0f));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap_w);
    ImGui::TextUnformatted(label);
    ImGui::PopTextWrapPos();
    if (tooltip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("%s", tooltip);
    ImGui::TableSetColumnIndex(1);
    ImGui::PushID(label);
    ImGui::SetNextItemWidth(-FLT_MIN);
}

void prop_row_end()
{
    ImGui::PopID();
}

bool prop_slider_float(const char* label, const char* tip, float* v, float minv, float maxv,
                       const char* fmt = "%.2f",
                       ImGuiSliderFlags flags = ImGuiSliderFlags_AlwaysClamp)
{
    prop_row_begin(label, tip);
    const bool changed = ImGui::SliderFloat("##v", v, minv, maxv, fmt, flags);
    prop_row_end();
    return changed;
}

bool prop_slider_float2(const char* label, const char* tip, float* v, float minv, float maxv,
                        const char* fmt = "%.2f")
{
    prop_row_begin(label, tip);
    const bool changed =
        ImGui::SliderFloat2("##v", v, minv, maxv, fmt, ImGuiSliderFlags_AlwaysClamp);
    prop_row_end();
    return changed;
}

bool prop_slider_int(const char* label, const char* tip, int* v, int minv, int maxv)
{
    prop_row_begin(label, tip);
    const bool changed = ImGui::SliderInt("##v", v, minv, maxv);
    prop_row_end();
    return changed;
}

bool prop_drag_float(const char* label, const char* tip, float* v, float speed, float minv,
                     float maxv, const char* fmt = "%.2f", ImGuiSliderFlags flags = 0)
{
    prop_row_begin(label, tip);
    const bool changed = ImGui::DragFloat("##v", v, speed, minv, maxv, fmt, flags);
    prop_row_end();
    return changed;
}

bool prop_combo(const char* label, const char* tip, int* index, const char* const items[],
                int count)
{
    prop_row_begin(label, tip);
    const bool changed = ImGui::Combo("##v", index, items, count);
    prop_row_end();
    return changed;
}

bool prop_checkbox(const char* label, const char* tip, bool* value)
{
    prop_row_begin(label, tip);
    const bool changed = ImGui::Checkbox("##v", value);
    if (tip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("%s", tip);
    prop_row_end();
    return changed;
}

bool prop_color3(const char* label, const char* tip, float* rgb)
{
    prop_row_begin(label, tip);
    const bool changed = ImGui::ColorEdit3("##v", rgb, ImGuiColorEditFlags_NoInputs);
    if (tip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("%s", tip);
    prop_row_end();
    return changed;
}

bool prop_vec3(const char* label, const char* tip, float* v, float speed, float minv, float maxv,
               const char* fmt = "%.2f", ImGuiSliderFlags flags = 0)
{
    prop_row_begin(label, tip);
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TableSetColumnIndex(1);
    const float gap   = px(4.0f);
    const float avail = std::max(g_prop_value_width, px(84.0f));
    const float w     = std::max(px(32.0f), (avail - gap * 2.0f) / 3.0f);
    static const char axes[3] = {'X', 'Y', 'Z'};
    char box_fmt[40];
    bool changed = false;
    for (int i = 0; i < 3; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, gap);
        std::snprintf(box_fmt, sizeof(box_fmt), "%c %s", axes[i], fmt);
        ImGui::SetNextItemWidth(w);
        ImGui::PushID(i);
        changed |= ImGui::DragFloat("##axis", &v[i], speed, minv, maxv, box_fmt, flags);
        ImGui::PopID();
    }
    if (tip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("%s", tip);
    prop_row_end();
    return changed;
}
} // namespace

Toolbar::Toolbar(
    WorkingMode& mode, const SelectableType& selected_element, DebugOptions& debug_options,
    TrailLabSettings& trail_lab
) :
    mode(mode), selected_element(selected_element), debug_options(debug_options), trail_lab(trail_lab)
{
    mode = WorkingMode::LAYOUT;
    glGenTextures(1, &gl_rendered_texture);
    glBindTexture(GL_TEXTURE_2D, gl_rendered_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

Toolbar::~Toolbar()
{
    glDeleteTextures(1, &(gl_rendered_texture));
}

void Toolbar::render(Scene& scene)
{
    const ImVec2 display    = ImGui::GetIO().DisplaySize;
    const float  margin     = px(8.0f);
    const float  top        = ImGui::GetFrameHeight() + px(4.0f);
    const float  default_w  = px(270.0f); // ~405 physical px at 150% DPI; keeps ~70% viewport width.
    const float  min_w      = px(240.0f);
    const float  min_h      = px(360.0f);
    const float  avail_h    = std::max(min_h, display.y - top - margin);
    const float  max_w      = std::max(min_w, display.x * 0.55f);
    const float  default_h  = avail_h;
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(min_w, min_h), ImVec2(max_w, std::max(min_h, display.y))
    );
    if (last_display_w_ > 0.0f &&
        (display.x != last_display_w_ || display.y != last_display_h_)) {
        // OS 窗口尺寸变化：保持宽度/高度在可视区域内，避免底部控件被截断。
        const float w = std::clamp(last_tools_w_, min_w, max_w);
        const float h = std::clamp(last_tools_h_, min_h, avail_h);
        const float x = std::clamp(last_tools_x_, margin, std::max(margin, display.x - w - margin));
        const float y = std::clamp(last_tools_y_, top, std::max(top, display.y - h - margin));
        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    } else {
        ImGui::SetNextWindowPos(ImVec2(margin, top), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(default_w, default_h), ImGuiCond_FirstUseEver);
    }
    ImGui::Begin("Tools", nullptr, ImGuiWindowFlags_NoCollapse);
    if (ImGui::BeginTabBar("Mode")) {
        layout_mode(scene);
        model_mode(scene);
        render_mode(scene);
        simulate_mode(scene);
        ImGui::EndTabBar(); // Mode
    }
    const ImVec2 tools_size = ImGui::GetWindowSize();
    const ImVec2 tools_pos  = ImGui::GetWindowPos();
    ImGui::End(); // End Tools
    last_display_w_ = display.x;
    last_display_h_ = display.y;
    last_tools_w_   = tools_size.x;
    last_tools_h_   = tools_size.y;
    last_tools_x_   = tools_pos.x;
    last_tools_y_   = tools_pos.y;
    render_viewport_toolbar(scene);
}

void Toolbar::switch_mode(WorkingMode target_mode, Scene& scene)
{
    if (target_mode == mode) [[likely]]
        return;
    switch (mode) {
    case WorkingMode::MODEL:
    {
        if (scene.halfedge_mesh)
            scene.halfedge_mesh.reset();
        break;
    }
    case WorkingMode::RENDER:
    {
        scene.camera_wireframe.clear();
        break;
    }
    case WorkingMode::SIMULATE:
    {
        if (scene.arrows.n_arrows() > 0)
            scene.arrows.clear();
        break;
    }
    default: break;
    }
    switch (target_mode) {
    case WorkingMode::MODEL:
    {
        if (scene.selected_object) {
            scene.halfedge_mesh = make_unique<HalfedgeMesh>(*scene.selected_object);
        }
        break;
    }
    default: break;
    }
    mode = target_mode;
    on_selection_canceled();
}

void Toolbar::scene_hierarchies(Scene& scene)
{
    ImGui::SeparatorText("Scene");
    Object*            clicked_object = nullptr;
    ImGuiTreeNodeFlags group_node_flags =
        ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;
    ImGuiTreeNodeFlags object_node_flags = ImGuiTreeNodeFlags_SpanAvailWidth
                                         | ImGuiTreeNodeFlags_Leaf
                                         | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    for (size_t i = 0; i < scene.groups.size(); ++i) {
        const auto&  group       = scene.groups[i];
        const string group_label = std::format("{} (ID: {})", group->name, group->id);
        if (ImGui::TreeNodeEx(group_label.c_str(), group_node_flags)) {
            for (const auto& object: group->objects) {
                ImGuiTreeNodeFlags flags = object_node_flags;
                if (object.get() == scene.selected_object) {
                    flags |= ImGuiTreeNodeFlags_Selected;
                }
                ImGui::TreeNodeEx(object->name.c_str(), flags);
                if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                    clicked_object = object.get();
                }
            }
            ImGui::TreePop();
        }
    }
    // Only call on_object_selected with clicked_object when there is an
    // object is selected, because the tree list is not designed to support
    // un-selection.
    if (clicked_object != nullptr) {
        on_element_selected(clicked_object);
    }
}

void Toolbar::xyz_drag(float* x, float* y, float* z, float v_speed, const char* format)
{
    float min_val = -FLOAT_INF;
    float max_val = FLOAT_INF;
    if (v_speed == SCALING_UNIT) {
        min_val = 0.1f;
        max_val = 1000.0f;
    }
    ImGui::PushItemWidth(0.33f * ImGui::CalcItemWidth());
    ImGui::DragFloat("x", x, v_speed, min_val, max_val, format);
    ImGui::SameLine();
    ImGui::DragFloat("y", y, v_speed, min_val, max_val, format);
    ImGui::SameLine();
    ImGui::DragFloat("z", z, v_speed, min_val, max_val, format);
    ImGui::PopItemWidth();
}

void Toolbar::material_editor(Material& material)
{
    static constexpr ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoInputs;
    if (material.type() != MaterialType::Phong) {
        return;
    }
    PhongMaterial& phong_material = dynamic_cast<PhongMaterial&>(material);
    ImGui::SeparatorText("Material");
    ImGui::ColorEdit3("Ambient", phong_material.ambient.data(), flags);
    ImGui::SameLine();
    ImGui::ColorEdit3("Diffuse", phong_material.diffuse.data(), flags);
    ImGui::SameLine();
    ImGui::ColorEdit3("Specular", phong_material.specular.data(), flags);
    ImGui::SliderFloat(
        "Shininess", &phong_material.shininess, 0.0f, 1e6f, "%.1f",
        ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic
    );
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            "Objects whose shininess > %.1f will be treated as mirrors by the "
            "Whitted-Style Ray-Tracer",
            WhittedRenderer::mirror_threshold
        );
    }
}

void Toolbar::layout_mode(Scene& scene)
{
    if (ImGui::BeginTabItem("Layout")) {
        switch_mode(WorkingMode::LAYOUT, scene);
        ImGui::BeginChild("LayoutScroll", ImVec2(0.0f, 0.0f), false);

        scene_hierarchies(scene);

        Object* selected_object = scene.selected_object;
        if (selected_object != nullptr) {
            material_editor(*selected_object->material);
            ImGui::SeparatorText("Transform");
            ImGui::Text("Translation");
            ImGui::PushID("Translation##");
            Vector3f& center = selected_object->center;
            xyz_drag(&center.x(), &center.y(), &center.z(), POSITION_UNIT);
            ImGui::PopID();

            ImGui::Text("Scaling");
            ImGui::PushID("Scaling##");
            Vector3f& scaling = selected_object->scaling;
            xyz_drag(&scaling.x(), &scaling.y(), &scaling.z(), SCALING_UNIT);
            ImGui::PopID();

            const Quaternionf& r             = selected_object->rotation;
            auto [x_angle, y_angle, z_angle] = quaternion_to_ZYX_euler(r.w(), r.x(), r.y(), r.z());
            ImGui::Text("Rotation (ZYX Euler)");
            ImGui::PushID("Rotation##");
            ImGui::PushItemWidth(0.3f * ImGui::CalcItemWidth());
            ImGui::DragFloat(
                "pitch", &x_angle, ANGLE_UNIT, -180.0f, 180.0f, "%.1f deg",
                ImGuiSliderFlags_AlwaysClamp
            );
            ImGui::SameLine();
            ImGui::DragFloat(
                "yaw", &y_angle, ANGLE_UNIT, -90.0f, 90.0f, "%.1f deg", ImGuiSliderFlags_AlwaysClamp
            );
            ImGui::SameLine();
            ImGui::DragFloat(
                "roll", &z_angle, ANGLE_UNIT, -180.0f, 180.0f, "%.1f deg",
                ImGuiSliderFlags_AlwaysClamp
            );
            ImGui::PopItemWidth();
            ImGui::PopID();
            selected_object->rotation = AngleAxisf(radians(x_angle), Vector3f::UnitX())
                                      * AngleAxisf(radians(y_angle), Vector3f::UnitY())
                                      * AngleAxisf(radians(z_angle), Vector3f::UnitZ());
        }
        ImGui::EndChild();
        ImGui::EndTabItem();
    }
}

void Toolbar::model_mode(Scene& scene)
{
    if (ImGui::BeginTabItem("Model")) {
        switch_mode(WorkingMode::MODEL, scene);
        ImGui::BeginChild("ModelScroll", ImVec2(0.0f, 0.0f), false);

        bool no_halfedge_mesh = !scene.halfedge_mesh;
        bool halfedge_mesh_failed =
            scene.halfedge_mesh && scene.halfedge_mesh->error_info.has_value();
        if (no_halfedge_mesh || halfedge_mesh_failed) {
            if (no_halfedge_mesh) {
                ImGui::TextWrapped("No halfedge mesh has been built yet");
            }
            if (halfedge_mesh_failed) {
                ImGui::TextWrapped(
                    "Failed to build a halfedge mesh for the current"
                    "object, or the halfedge mesh was broken by some invalid operation"
                );
            }
            ImGui::Text("No operation available");
            ImGui::EndChild();
            ImGui::EndTabItem();
            return;
        }

        ImGui::SeparatorText("Local Operations");
        if (holds_alternative<const Halfedge*>(selected_element)) {
            const Halfedge* h = std::get<const Halfedge*>(selected_element);
            ImGui::Text("Halfedge (ID: %zu)", h->id);
            if (ImGui::Button("Inverse")) {
                const Halfedge* t = h->inv;
                if (!(t->is_boundary())) {
                    on_element_selected(t);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Next")) {
                on_element_selected(h->next);
            }
            ImGui::SameLine();
            if (ImGui::Button("Previous")) {
                on_element_selected(h->prev);
            }
            if (ImGui::Button("From")) {
                on_element_selected(h->from);
            }
            ImGui::SameLine();
            if (ImGui::Button("Edge")) {
                on_element_selected(h->edge);
            }
            ImGui::SameLine();
            if (ImGui::Button("Face")) {
                on_element_selected(h->face);
            }
        } else if (holds_alternative<Vertex*>(selected_element)) {
            Vertex* v = std::get<Vertex*>(selected_element);
            ImGui::Text("Vertex (ID: %zu)", v->id);
            Vector3f& position = v->pos;
            if (ImGui::Button("Halfedge")) {
                on_element_selected(v->halfedge);
            }
            ImGui::Text("Position");
            ImGui::PushID("Selected Vertex##");
            const Vector3f position_snapshot = position;
            xyz_drag(&position.x(), &position.y(), &position.z(), POSITION_UNIT);
            if ((position - position_snapshot).squaredNorm() > POSITION_CHANGED_THRESHOLD) {
                scene.highlighted_element.clear();
                scene.highlighted_element.positions.push_back(position);
                scene.halfedge_mesh->modified = true;
            }
            ImGui::PopID();
        } else if (holds_alternative<Edge*>(selected_element)) {
            Edge* e = std::get<Edge*>(selected_element);
            ImGui::Text("Edge (ID: %zu)", e->id);
            Vector3f center = e->center();
            if (ImGui::Button("Halfedge")) {
                on_element_selected(e->halfedge);
            }
            if (ImGui::Button("Flip")) {
                optional<Edge*> result = scene.halfedge_mesh->flip_edge(e);
                if (result.has_value()) {
                    scene.halfedge_mesh->modified = true;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Split")) {
                on_selection_canceled();
                optional<Vertex*> result = scene.halfedge_mesh->split_edge(e);
                if (result.has_value()) {
                    scene.halfedge_mesh->modified = true;
                    on_element_selected(result.value());
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Collapse")) {
                on_selection_canceled();
                optional<Vertex*> result = scene.halfedge_mesh->collapse_edge(e);
                if (result.has_value()) {
                    scene.halfedge_mesh->modified = true;
                    on_element_selected(result.value());
                }
            }
            ImGui::Text("Position");
            ImGui::PushID("Selected Edge##");
            const Vector3f center_snapshot = center;
            xyz_drag(&center.x(), &center.y(), &center.z(), POSITION_UNIT);
            ImGui::PopID();
            // Only sync the positions of endpoints if no local operation has been performed.
            // Because an local operation makes the halfedge mesh and the mesh inconsistent,
            // and no modification should take place at the inconsistent state.
            if (!scene.halfedge_mesh->modified
                && (center - center_snapshot).squaredNorm() > POSITION_CHANGED_THRESHOLD) {
                Vector3f delta = center - e->center();
                Vertex*  v1    = e->halfedge->from;
                Vertex*  v2    = e->halfedge->inv->from;
                v1->pos += delta;
                v2->pos += delta;
                for (Vector3f& p: scene.highlighted_element.positions) p += delta;
                scene.highlighted_element.modified = true;
                scene.halfedge_mesh->modified      = true;
            }
        } else if (holds_alternative<Face*>(selected_element)) {
            Face* f = std::get<Face*>(selected_element);
            ImGui::Text("Face (ID: %zu)", f->id);
            Vector3f center = f->center();
            if (ImGui::Button("Halfedge")) {
                on_element_selected(f->halfedge);
            }
            ImGui::Text("Position");
            ImGui::PushID("Selected Face##");
            xyz_drag(&center.x(), &center.y(), &center.z(), POSITION_UNIT);
            ImGui::PopID();
            Vector3f delta = center - f->center();
            if (delta.squaredNorm() > POSITION_CHANGED_THRESHOLD) {
                Halfedge* h = f->halfedge;
                do {
                    h->from->pos += delta;
                    h = h->next;
                } while (h != f->halfedge);
                for (Vector3f& p: scene.highlighted_element.positions) p += delta;
                scene.highlighted_element.modified = true;
                scene.halfedge_mesh->modified      = true;
            }
        }

        ImGui::SeparatorText("Global Operations");
        if (ImGui::Button("Loop Subdivide")) {
            scene.halfedge_mesh->loop_subdivide();
        }
        ImGui::SameLine();
        if (ImGui::Button("Simplify")) {
            scene.halfedge_mesh->simplify();
        }
        ImGui::SameLine();
        if (ImGui::Button("Isotropic Remesh")) {
            scene.halfedge_mesh->isotropic_remesh();
        }

        ImGui::EndChild();
        ImGui::EndTabItem();
    }
}

const char* renderer_names[] = {"Rasterizer Renderer", "Whitted-Style Ray-Tracer"};

void update_camera_wireframe(Scene& scene)
{
    const Camera& camera          = scene.camera;
    LineSet&      wireframe       = scene.camera_wireframe;
    const float   far_plane       = camera.far_plane;
    const float   tan_half_fov_y  = std::tan(0.5f * radians(camera.fov_y_degrees));
    const float   half_height     = camera.far_plane * tan_half_fov_y;
    const float   half_width      = half_height * camera.aspect_ratio;
    const float   target_distance = (camera.target - camera.position).norm();
    wireframe.clear();
    wireframe.positions.emplace_back(0.0f, 0.0f, 0.0f);
    wireframe.positions.emplace_back(-half_width, half_height, -far_plane);
    wireframe.positions.emplace_back(half_width, half_height, -far_plane);
    wireframe.positions.emplace_back(half_width, -half_height, -far_plane);
    wireframe.positions.emplace_back(-half_width, -half_height, -far_plane);
    wireframe.positions.emplace_back(0.0f, 0.0f, -target_distance);
    wireframe.lines.push_back({0u, 1u});
    wireframe.lines.push_back({0u, 2u});
    wireframe.lines.push_back({0u, 3u});
    wireframe.lines.push_back({0u, 4u});
    wireframe.lines.push_back({0u, 5u});
    wireframe.lines.push_back({1u, 2u});
    wireframe.lines.push_back({2u, 3u});
    wireframe.lines.push_back({3u, 4u});
    wireframe.lines.push_back({4u, 1u});
    wireframe.modified = true;
}

void Toolbar::render_mode(Scene& scene)
{
    if (ImGui::BeginTabItem("Render")) {
        switch_mode(WorkingMode::RENDER, scene);
        ImGui::BeginChild("RenderScroll", ImVec2(0.0f, 0.0f), false);
        bool open_rendered_image = false;
        bool always_true         = true;

        static RenderEngine render_engine;
        static bool         rendering_ready  = false;
        static int          renderer_index   = 0;
        static RendererType current_renderer = RendererType::RASTERIZER;

        ImGui::Combo("Renderer", &renderer_index, renderer_names, 2);
        switch (renderer_index) {
        case 0: current_renderer = RendererType::RASTERIZER; break;
        case 1: current_renderer = RendererType::WHITTED_STYLE; break;
        default: break;
        }
        if (current_renderer == RendererType::RASTERIZER) {
            ImGui::SetNextItemWidth(0.5f * ImGui::CalcItemWidth());
            ImGui::InputInt("Number of Threads", &render_engine.n_threads);
        }
        if (current_renderer == RendererType::WHITTED_STYLE) {
            ImGui::Checkbox("Use BVH for Acceleration", &render_engine.whitted_render->use_bvh);
        }
        ImGui::ColorEdit3(
            "Background Color", RenderEngine::background_color.data(), ImGuiColorEditFlags_NoInputs
        );
        ImGui::SameLine();
        if (ImGui::Button("Render to Image")) {
            open_rendered_image = true;
            rendering_ready     = false;
        }

        if (ImGui::CollapsingHeader("Trail Effects")) {
            render_trail_display_settings();
            ImGui::SeparatorText("Rendering Settings");
            render_trail_rendering_settings();
        }

        ImGui::SeparatorText("Lights");
        Light* const* result         = get_if<Light*>(&selected_element);
        Light*        selected_light = result != nullptr ? *result : nullptr;
        size_t        index          = 1;
        for (auto& light: scene.lights) {
            const string light_name = format("Light {}", index);
            bool         selected   = &light == selected_light;
            if (ImGui::Selectable(light_name.c_str(), selected)) {
                selected_light = &light;
                on_element_selected(selected_light);
            }
            ++index;
        }
        if (ImGui::Button("Add a Light")) {
            scene.lights.emplace_back(Vector3f(0.0f, 5.0f, 0.0f), 10.0f);
        }
        if (selected_light != nullptr) {
            ImGui::PushID("Selected Light##");
            Vector3f& position = selected_light->position;
            xyz_drag(&position.x(), &position.y(), &position.z(), POSITION_UNIT);
            ImGui::DragFloat(
                "intensity", &(selected_light->intensity), 0.2f, 1.0f, FLOAT_INF, "%.1f",
                ImGuiSliderFlags_AlwaysClamp
            );
            ImGui::PopID();
        }

        ImGui::SeparatorText("Camera");
        ImGui::Text("Position");
        ImGui::PushID("Position##");
        Vector3f& position = scene.camera.position;
        xyz_drag(&position.x(), &position.y(), &position.z(), POSITION_UNIT);
        ImGui::PopID();

        ImGui::Text("Look At");
        ImGui::PushID("Look At##");
        Vector3f& target = scene.camera.target;
        xyz_drag(&target.x(), &target.y(), &target.z(), POSITION_UNIT);
        ImGui::PopID();

        ImGui::PushItemWidth(0.5f * ImGui::CalcItemWidth());
        ImGui::AlignTextToFramePadding();
        ImGui::BeginGroup();
        ImGui::Text("Aspect Ratio (W/H)");
        ImGui::SliderFloat(
            "ratio", &(scene.camera.aspect_ratio), 1.0f, 3.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp
        );
        ImGui::EndGroup();
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::Text("FOV Y");
        ImGui::SliderFloat(
            "fov", &(scene.camera.fov_y_degrees), 30.0f, 60.0f, "%.1f deg",
            ImGuiSliderFlags_AlwaysClamp
        );
        ImGui::EndGroup();
        ImGui::AlignTextToFramePadding();
        ImGui::BeginGroup();
        ImGui::Text("Near Plane");
        ImGui::SliderFloat(
            "near", &(scene.camera.near_plane), 0.0001f, scene.camera.far_plane, "%.4f",
            ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic
        );
        ImGui::EndGroup();
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::Text("Far Plane");
        ImGui::SliderFloat(
            "far", &(scene.camera.far_plane), scene.camera.near_plane, 1000.0f, "%.1f",
            ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic
        );
        ImGui::EndGroup();
        ImGui::PopItemWidth();
        update_camera_wireframe(scene);

        if (open_rendered_image) {
            ImGui::OpenPopup("Rendered Image");
        }
        constexpr ImGuiWindowFlags image_window_flags =
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar;
        if (ImGui::BeginPopupModal("Rendered Image", &always_true, image_window_flags)) {
            constexpr float image_width = 480.0f;
            const ImVec2    image_size(image_width, image_width / scene.camera.aspect_ratio);
            render_engine.width  = std::floor(image_size.x);
            render_engine.height = std::floor(image_size.y);
            if (!rendering_ready) {
                render_engine.render(scene, current_renderer);
                glBindTexture(GL_TEXTURE_2D, gl_rendered_texture);
                glTexImage2D(
                    GL_TEXTURE_2D, 0, GL_RGB, GLsizei(image_size.x), GLsizei(image_size.y), 0,
                    GL_RGB, GL_UNSIGNED_BYTE, render_engine.rendering_res.data()
                );
                glBindTexture(GL_TEXTURE_2D, 0);
                rendering_ready = true;
            }

            // The "Rendered Image" window has a default size, but it can also be resized.
            const float  margin_x = ImGui::GetWindowContentRegionMin().x;
            const ImVec2 default_window_size(
                px(image_size.x) + 2.0f * margin_x, px(image_size.y) + px(70.0f)
            );
            ImGui::SetWindowSize(default_window_size, ImGuiCond_Once);
            // The displayed image will be resized together.
            const ImVec2 current_window_size = ImGui::GetWindowSize();
            ImVec2       displayed_size(current_window_size.x - 2.0f * margin_x, 0.0f);
            displayed_size.y = displayed_size.x / scene.camera.aspect_ratio;
            ImGui::Image((void*)(intptr_t)gl_rendered_texture, displayed_size);
            if (ImGui::Button("Save Image")) {
                string target_file =
                    pfd::save_file("Save Rendered Image", ".", {"PNG Image", "*.png"}).result();
                fs::path   target_file_path(target_file);
                const bool folder_exists = fs::exists(target_file_path.parent_path());
                if (folder_exists) {
                    stbi_write_png(
                        target_file.c_str(), static_cast<int>(render_engine.width),
                        static_cast<int>(render_engine.height), 3,
                        render_engine.rendering_res.data(),
                        static_cast<int>(render_engine.width) * 3
                    );
                    spdlog::info("rendered image saved to {}", target_file);
                }
            }
            ImGui::EndPopup();
        }

        ImGui::EndChild();
        ImGui::EndTabItem();
    }
}

const char* const solver_names[] = {
    "Forward Euler", "4-th Runge-Kutta", "Backward Euler", "Symplectic Euler"
};

void Toolbar::render_viewport_toolbar(Scene& scene)
{
    if (mode != WorkingMode::SIMULATE) return;
    ImGuiIO&    io     = ImGui::GetIO();
    const float margin = px(8.0f);
    const float top    = ImGui::GetFrameHeight() + px(6.0f);
    ImGui::SetNextWindowPos(
        ImVec2(io.DisplaySize.x - margin, top), ImGuiCond_Always, ImVec2(1.0f, 0.0f)
    );
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(6.0f), px(5.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(4.0f), px(4.0f)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ui_hex(32, 37, 45, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Border, kUiBorder);
    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::Begin("##ViewportToolbar", nullptr, flags);
    const float bh        = ImGui::GetFrameHeight();
    const bool  showcase  = debug_options.trail_viewport_showcase;
    auto        button_w  = [](const char* label) {
        return ImGui::CalcTextSize(label).x + px(18.0f);
    };
    auto seg_button = [&](const char* label, bool selected, const char* tip,
                          bool disabled = false) -> bool {
        const bool clicked =
            toggle_button(label, label, selected, ImVec2(button_w(label), bh), disabled);
        if (tip != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            ImGui::SetTooltip("%s", tip);
        return clicked;
    };
    if (seg_button("Workspace", !showcase,
                   "Workspace view: dark graphite background with ground grid and muted world axes.")) {
        debug_options.trail_viewport_showcase = false;
    }
    ImGui::SameLine(0.0f, px(3.0f));
    if (seg_button("Showcase", showcase,
                   "Showcase view: clean dark background, ground grid and world axes hidden. Does not reset trails.")) {
        debug_options.trail_viewport_showcase = true;
    }
    toolbar_divider(bh);
    if (seg_button("Grid", !showcase && debug_options.trail_show_grid,
                   "Toggle the ground grid in Workspace view.", showcase)) {
        debug_options.trail_show_grid = !debug_options.trail_show_grid;
    }
    ImGui::SameLine(0.0f, px(3.0f));
    if (seg_button("Axes", !showcase && debug_options.trail_show_axes,
                   "Toggle the world X/Y/Z axes in Workspace view.", showcase)) {
        debug_options.trail_show_axes = !debug_options.trail_show_axes;
    }
    toolbar_divider(bh);
    if (ImGui::Button("Restore Camera", ImVec2(button_w("Restore Camera"), bh))) {
        scene.main_camera.position = trail_lab.showcase_camera_position();
        scene.main_camera.target   = trail_lab.showcase_camera_target();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Restore the showcase camera position and target.");
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
}

float Toolbar::playback_footer_height() const
{
    const ImGuiStyle& st     = ImGui::GetStyle();
    const float       row_h  = ImGui::GetFrameHeight();
    const float       height = st.WindowPadding.y * 2.0f + row_h * 2.0f + st.ItemSpacing.y;
    return height + px(2.0f);
}

void Toolbar::render_playback_footer(Scene& scene)
{
    (void)scene;
    const float gap      = ImGui::GetStyle().ItemSpacing.x;
    const float full_w   = ImGui::GetContentRegionAvail().x;
    const float apply_w  = full_w * 0.56f;
    const float restart_w = std::max(px(70.0f), full_w - apply_w - gap);
    if (accent_button("Apply & Restart", ImVec2(apply_w, 0.0f))) {
        if (trail_lab.preset != TrailLabPreset::Custom)
            trail_lab.select_preset(trail_lab.preset, debug_options);
        trail_lab.apply_requested = true;
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Apply the current draft parameters and rendering settings, then restart the trail using the active source.");
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("Restart Trajectory", ImVec2(restart_w, ImGui::GetFrameHeight())))
        trail_lab.restart_requested = true;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Restart using the last applied algorithm settings.");

    ImGui::Checkbox("Emit New Trail", &debug_options.trail_emitting);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Global trail emission gate. Independent from physics Start / Stop.");
    const bool motion_source = trail_lab.source_type == TrailSourceType::MotionEmitter;
    if (motion_source) {
        ImGui::SameLine(0.0f, px(10.0f));
        ImGui::Checkbox("Auto Replay", &trail_lab.auto_replay);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            ImGui::SetTooltip("Automatically replay the Motion Emitter cycle.");
    }
}

void Toolbar::render_presets_section(Scene& scene)
{
    draw_section_title("Effect Presets");
    struct PresetEntry
    {
        TrailLabPreset preset;
        const char*    label;
        ImVec4         swatch;
    };
    const PresetEntry entries[8] = {
        {TrailLabPreset::EnergyTrail, "Energy", ui_hex(79, 195, 224)},
        {TrailLabPreset::FireTrail, "Fire", ui_hex(242, 147, 78)},
        {TrailLabPreset::SmokeTrail, "Smoke", ui_hex(184, 194, 204)},
        {TrailLabPreset::StarGlow, "Star & Glow", ui_hex(242, 217, 138)},
        {TrailLabPreset::Cube, "Digital Dissolve", ui_hex(141, 182, 217)},
        {TrailLabPreset::HybridTrail, "Stardust", ui_hex(158, 230, 242)},
        {TrailLabPreset::SilkRibbon, "Silk Ribbon", ui_hex(172, 164, 232)},
        {TrailLabPreset::HelixTrail, "Helix Trail", ui_hex(104, 196, 236)},
    };
    const float gap    = px(5.0f);
    const float full_w = ImGui::GetContentRegionAvail().x;
    const float bw     = (full_w - gap) * 0.5f;
    const float bh     = px(26.0f);
    for (int i = 0; i < 8; ++i) {
        if (i % 2 != 0) ImGui::SameLine(0.0f, gap);
        if (preset_button(
                entries[i].label, entries[i].swatch, trail_lab.preset == entries[i].preset,
                ImVec2(bw, bh)
            )) {
            trail_lab.select_preset(entries[i].preset);
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
            const char* tip = "Select preset and update draft parameters. Use Apply & Restart to commit, or Play Preset to apply and replay.";
            if (entries[i].preset == TrailLabPreset::HybridTrail)
                tip = "Stardust (Hybrid Trail): select preset and update draft parameters. Use Apply & Restart to commit, or Play Preset to apply and replay.";
            else if (entries[i].preset == TrailLabPreset::SilkRibbon)
                tip = "Silk Ribbon: fixed-up 3D ribbon-only showcase using the Wave trajectory. Use Apply & Restart or Play Preset to preview.";
            else if (entries[i].preset == TrailLabPreset::HelixTrail)
                tip = "Helix Trail: ribbon-only 3D helix showcase using the Helix trajectory. Use Apply & Restart or Play Preset to preview.";
            ImGui::SetTooltip("%s", tip);
        }
    }

    const char* const extra_items[3] = {"Module Defaults", "Integrated Showcase", "Custom"};
    const TrailLabPreset extra_values[3] = {
        TrailLabPreset::ModuleDefaults, TrailLabPreset::IntegratedShowcase, TrailLabPreset::Custom
    };
    int extra_idx = -1;
    for (int i = 0; i < 3; ++i) {
        if (trail_lab.preset == extra_values[i]) extra_idx = i;
    }
    const char* preview = extra_idx >= 0 ? extra_items[extra_idx] : "More Presets...";
    const float row_gap = px(5.0f);
    const float play_w  = px(86.0f);
    const float combo_w = std::max(px(88.0f), full_w - play_w - row_gap);
    ImGui::SetNextItemWidth(combo_w);
    if (ImGui::BeginCombo("##more_presets", preview)) {
        for (int i = 0; i < 3; ++i) {
            const bool selected = i == extra_idx;
            if (ImGui::Selectable(extra_items[i], selected))
                trail_lab.select_preset(extra_values[i]);
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Additional preset states: Module Defaults, Integrated Showcase, Custom.");
    ImGui::SameLine(0.0f, row_gap);
    if (ImGui::Button("Play Preset", ImVec2(play_w, ImGui::GetFrameHeight()))) {
        if (trail_lab.preset != TrailLabPreset::Custom)
            trail_lab.select_preset(trail_lab.preset, debug_options);
        if (trail_lab.source_type == TrailSourceType::MotionEmitter) {
            scene.main_camera.position = trail_lab.showcase_camera_position();
            scene.main_camera.target   = trail_lab.showcase_camera_target();
        }
        trail_lab.apply_requested = true;
        scene.start_simulation();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Apply the selected preset, start simulation and replay. Motion Emitter also restores the showcase camera; Scene Object and Mouse Cursor keep the current camera.");
}

void Toolbar::render_trail_source_section(Scene& scene)
{
    draw_section_title("Trail Source");
    if (!begin_properties("##trail_source_props")) return;
    static const char* const source_names[] = {"Motion Emitter", "Scene Object", "Mouse Cursor"};
    int source_index = static_cast<int>(trail_lab.source_type);
    if (prop_combo(
            "Source Type", "Choose the trail emitter source.", &source_index, source_names, 3
        )) {
        trail_lab.source_type = static_cast<TrailSourceType>(source_index);
    }
    if (trail_lab.source_type == TrailSourceType::MotionEmitter) {
        static const char* const motion_modes[] = {
            "Uniform Linear", "Projectile", "Wave", "Helix"
        };
        int mode_index = static_cast<int>(trail_lab.motion.mode);
        if (prop_combo(
                "Motion Mode", "Trajectory mode of the Motion Emitter.", &mode_index,
                motion_modes, 4
            )) {
            trail_lab.motion.mode = static_cast<MotionMode>(mode_index);
            trail_lab.preset      = TrailLabPreset::Custom;
        }
        prop_row_begin("Motion Parameters", "Open the Motion group under Advanced Parameters.");
        if (ImGui::Button("Edit Motion", ImVec2(-FLT_MIN, 0.0f))) {
            open_motion_section_ = true;
            scroll_to_motion_    = true;
        }
        prop_row_end();
    } else if (trail_lab.source_type == TrailSourceType::SceneObject) {
        std::vector<std::pair<std::size_t, std::string>> objects;
        scene.for_each_object([&objects](const Object& object) -> void {
            objects.emplace_back(object.id, std::format("{} (ID: {})", object.name, object.id));
        });
        const std::size_t target_id = trail_lab.object_source.target_object_id;
        int selected_index = -1;
        for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
            if (objects[i].first == target_id) {
                selected_index = i;
                break;
            }
        }
        std::string preview;
        if (selected_index >= 0) {
            preview = objects[selected_index].second;
        } else if (target_id != kInvalidObjectId) {
            preview = std::format("Missing object (ID: {})", target_id);
        } else if (objects.empty()) {
            preview = "No objects in scene";
        } else {
            preview = "Select target object";
        }
        prop_row_begin("Target Object", "Scene object whose transform drives the trail emitter.");
        if (ImGui::BeginCombo("##v", preview.c_str())) {
            for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
                const bool selected = i == selected_index;
                if (ImGui::Selectable(objects[i].second.c_str(), selected))
                    trail_lab.object_source.target_object_id = objects[i].first;
                if (selected) ImGui::SetItemDefaultFocus();
            }
            if (objects.empty()) ImGui::TextDisabled("Import a model from File first.");
            ImGui::EndCombo();
        }
        prop_row_end();
        if (target_id != kInvalidObjectId && selected_index < 0) {
            prop_row_begin("", nullptr);
            ImGui::TextWrapped("Target missing");
            prop_row_end();
        }
        prop_vec3(
            "Attach Offset", "Local X/Y/Z offset transformed by object.model().",
            trail_lab.object_source.local_offset.data(), 0.02f, -20.0f, 20.0f, "%.2f"
        );
        prop_checkbox(
            "Enable Trail", "Emit trail while the target object moves.",
            &trail_lab.object_source.enabled
        );
        prop_checkbox(
            "Mouse Drag",
            "Left-drag the target object in the viewport. Alt/Ctrl/Middle keep camera controls.",
            &trail_lab.object_source.mouse_drag
        );
        prop_checkbox(
            "Orient to Motion",
            "Smoothly turn around world Y so the object's local +X forward axis follows its actual motion direction (Velocity/Force or Mouse Drag); keeps it upright. Default off.",
            &trail_lab.object_source.orient_to_motion
        );
        prop_slider_float(
            "Trail Scale",
            "Scene Object trail visual size multiplier (Ribbon widths and particle sizes only). Press Apply & Restart to apply.",
            &trail_lab.object_source.trail_scale, kObjectTrailScaleMin, kObjectTrailScaleMax, "%.2f"
        );
    } else {
        prop_checkbox(
            "Enable Trail",
            "Move the cursor inside the 3D viewport to draw. Stops on GUI hover, outside viewport, or when stationary.",
            &trail_lab.mouse_cursor.enabled
        );
    }
    end_properties();
}

void Toolbar::render_trail_display_settings()
{
    if (!begin_properties("##trail_display_props")) return;
    prop_row_begin(
        "Display Mode", "Ribbon: ribbon only. Particle: particles only. Both: ribbon and particles."
    );
    {
        static const char* const mode_labels[3] = {"Ribbon", "Particle", "Both"};
        const float gap   = px(4.0f);
        const float avail = std::max(g_prop_value_width, px(120.0f));
        const float bw    = std::max(px(34.0f), (avail - gap * 2.0f) / 3.0f);
        const int   current = static_cast<int>(debug_options.trail_display);
        for (int i = 0; i < 3; ++i) {
            if (i > 0) ImGui::SameLine(0.0f, gap);
            ImGui::PushID(i);
            if (toggle_button(
                    mode_labels[i], mode_labels[i], i == current,
                    ImVec2(bw, ImGui::GetFrameHeight())
                )) {
                debug_options.trail_display = static_cast<TrailDisplayMode>(i);
            }
            ImGui::PopID();
        }
    }
    prop_row_end();

    static const char* const particle_types[] = {"Billboard", "Star & Glow", "3D Cube"};
    int particle_type = static_cast<int>(trail_lab.particle_type);
    prop_row_begin(
        "Particle Type", "Particle renderer. Press Apply & Restart to apply a type change."
    );
    if (ImGui::Combo("##v", &particle_type, particle_types, 3)) {
        trail_lab.particle_type = static_cast<TrailParticleType>(particle_type);
        trail_lab.preset        = TrailLabPreset::Custom;
    }
    prop_row_end();

    static const char* const style_names[] = {"Energy", "Fire", "Natural (Smoke)", "Silk"};
    int style = static_cast<int>(debug_options.trail_visual_style);
    if (prop_combo(
            "Visual Style", "Visual style for ribbons and Billboards.", &style, style_names, 4
        )) {
        debug_options.trail_visual_style = static_cast<TrailVisualStyle>(style);
    }
    if (trail_lab.particle_type == TrailParticleType::Billboard) {
        static const char* const appearance_names[] = {"Billboard", "Glow Sprite"};
        int appearance = static_cast<int>(debug_options.particle_representation);
        if (prop_combo(
                "Billboard Appearance", "Billboard sprite appearance.", &appearance,
                appearance_names, 2
            )) {
            debug_options.particle_representation = static_cast<ParticleRepresentation>(appearance);
        }
    }
    prop_checkbox(
        "Show Emitter",
        "Show or hide the demonstration emitter (and the Scene Object attach helper).",
        &debug_options.trail_show_emitter
    );
    end_properties();
}

void Toolbar::render_display_section()
{
    draw_section_title("Display");
    render_trail_display_settings();
}

void Toolbar::render_trail_rendering_settings()
{
    auto& trail = debug_options.trail_rendering;
    if (begin_properties("##trail_render_props")) {
        prop_checkbox(
            "Show Ribbon",
            "Layer mask: ribbon is drawn only when Display Mode includes Ribbon (Ribbon / Both) and this checkbox is enabled.",
            &debug_options.trail_show_ribbon
        );
        prop_checkbox(
            "Show Particles",
            "Layer mask: particles are drawn only when Display Mode includes Particle (Particle / Both) and this checkbox is enabled.",
            &debug_options.trail_show_particles
        );
        prop_slider_float(
            "Ribbon Opacity", "Overall opacity multiplier of the ribbon layer.",
            &trail.ribbon_opacity, 0.0f, 1.0f, "%.2f"
        );
        prop_slider_float(
            "Ribbon Flow Speed", "Speed of the animated ribbon texture flow.",
            &trail.ribbon_flow_speed, 0.0f, 1.0f, "%.2f"
        );
        if (trail_lab.particle_type != TrailParticleType::Cube) {
            prop_slider_float(
                "Particle Opacity", "Overall opacity multiplier of the particle layer.",
                &trail.particle_opacity, 0.0f, 1.0f, "%.2f"
            );
        }
        prop_slider_float(
            "Particle Size Scale", "Uniform size multiplier for particles.",
            &trail.particle_size_scale, 0.1f, 3.0f, "%.2f"
        );
        if (trail_lab.particle_type == TrailParticleType::StarGlow) {
            prop_slider_float(
                "Near Glow Intensity", "Near-field glow intensity for Star & Glow particles.",
                &trail.glow_near_intensity, 0.0f, 1.0f, "%.2f"
            );
            prop_slider_float(
                "Far Glow Intensity", "Far-field glow intensity for Star & Glow particles.",
                &trail.glow_far_intensity, 0.0f, 1.0f, "%.2f"
            );
            if (debug_options.trail_visual_style == TrailVisualStyle::Energy) {
                prop_slider_float(
                    "Stardust Blend", "Blend toward the pale energy core and young star tint.",
                    &trail.stardust_blend, 0.0f, 1.0f, "%.2f"
                );
            }
        }
        if (trail_lab.particle_type == TrailParticleType::Cube) {
            prop_slider_float(
                "Cube Light Intensity", "Lighting intensity of 3D Cube particles.",
                &trail.cube_light_intensity, 0.0f, 2.0f, "%.2f"
            );
        }
        if (trail_lab.particle_type == TrailParticleType::Billboard &&
            debug_options.trail_visual_style == TrailVisualStyle::Natural) {
            prop_slider_float(
                "Smoke Detail", "0 = Basic soft disc, 1 = Enhanced layered smoke.",
                &trail.smoke_detail, 0.0f, 1.0f, "%.2f"
            );
        }
        if (trail_lab.particle_type == TrailParticleType::Cube) {
            prop_slider_float(
                "Cube Material", "0 = Basic Lambert, 1 = Enhanced silver-blue material.",
                &trail.cube_material, 0.0f, 1.0f, "%.2f"
            );
        }
        end_properties();
    }
    if (ImGui::Button("Reset Rendering Parameters", ImVec2(-FLT_MIN, 0.0f)))
        trail = TrailRenderingParameters{};
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Reset rendering parameters for the active particle type/style to defaults.");
}

void Toolbar::render_advanced_section(Scene& scene)
{
    (void)scene;
    draw_section_title("Advanced Parameters");
    bool edited = false;

    if (trail_lab.source_type == TrailSourceType::MotionEmitter) {
        if (open_motion_section_) {
            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
            open_motion_section_ = false;
        }
        if (ImGui::CollapsingHeader("Motion")) {
            if (scroll_to_motion_) {
                ImGui::SetScrollHereY(0.0f);
                scroll_to_motion_ = false;
            }
            if (begin_properties("##adv_motion")) {
                const MotionMode motion_mode = trail_lab.motion.mode;
                const bool analytic_motion = motion_mode == MotionMode::Wave ||
                                             motion_mode == MotionMode::Helix;
                edited |= prop_vec3(
                    analytic_motion ? "Center Position" : "Start Position",
                    analytic_motion ? "World-space center/base position of the analytic trajectory."
                                    : "World-space emitter start position.",
                    trail_lab.motion.start_position.data(), 0.02f, -20.0f, 20.0f, "%.2f"
                );
                if (motion_mode == MotionMode::UniformLinear ||
                    motion_mode == MotionMode::Projectile) {
                    edited |= prop_vec3(
                        "Initial Velocity", "Initial emitter velocity (world units/s).",
                        trail_lab.motion.initial_velocity.data(), 0.02f, -20.0f, 20.0f, "%.2f"
                    );
                }
                if (motion_mode == MotionMode::Projectile) {
                    edited |= prop_vec3(
                        "Gravity",
                        "Gravity acceleration (world units/s^2). Affects Projectile mode only.",
                        trail_lab.motion.gravity.data(), 0.02f, -30.0f, 30.0f, "%.2f"
                    );
                } else if (motion_mode == MotionMode::Wave) {
                    edited |= prop_slider_float(
                        "Wave Span", "Half-span of the 3D wave along X.",
                        &trail_lab.motion.wave_span, 0.10f, 3.0f
                    );
                    edited |= prop_slider_float(
                        "Wave Amplitude", "Vertical wave amplitude along Y.",
                        &trail_lab.motion.wave_amplitude, 0.0f, 1.5f
                    );
                    edited |= prop_slider_float(
                        "Wave Depth", "Spatial depth amplitude along Z.",
                        &trail_lab.motion.wave_depth, 0.0f, 1.5f
                    );
                    edited |= prop_slider_float(
                        "Wave Frequency", "Wave angular frequency (rad/s).",
                        &trail_lab.motion.wave_frequency, 0.2f, 4.0f
                    );
                } else if (motion_mode == MotionMode::Helix) {
                    edited |= prop_slider_float(
                        "Helix Radius", "Radius of the 3D helix around its Y axis.",
                        &trail_lab.motion.helix_radius, 0.05f, 1.5f
                    );
                    edited |= prop_slider_float(
                        "Angular Speed", "Angular speed around the helix axis (rad/s).",
                        &trail_lab.motion.helix_angular_speed, 0.2f, 8.0f
                    );
                    edited |= prop_slider_float(
                        "Axial Speed", "Travel speed along the helix axis (units/s).",
                        &trail_lab.motion.helix_axial_speed, -2.0f, 2.0f
                    );
                }
                if (trail_lab.auto_replay) {
                    (void)prop_slider_float(
                        "Cycle Duration", "Replay period of the Motion Emitter cycle.",
                        &trail_lab.cycle_duration, 0.1f, 30.0f, "%.2f s"
                    );
                }
                end_properties();
            }
        }
    }

    if (ImGui::CollapsingHeader("Ribbon")) {
        auto& r = trail_lab.ribbon;
        if (begin_properties("##adv_ribbon")) {
            edited |= prop_slider_float(
                "Width Start", "Ribbon width at the head.", &r.width_start, 0.0f, 1.0f
            );
            edited |= prop_slider_float(
                "Width End", "Ribbon width at the tail.", &r.width_end, 0.0f, 1.0f
            );
            edited |= prop_slider_float(
                "Lifetime", "Ribbon sample lifetime in seconds.", &r.lifetime, 0.1f, 10.0f
            );
            edited |= prop_slider_float(
                "Sample Distance", "Minimum world distance between ribbon samples.",
                &r.sample_distance, 0.0001f, 0.5f, "%.4f"
            );
            edited |= prop_slider_float(
                "Sample Angle", "Minimum turning angle between ribbon samples (rad).",
                &r.sample_angle, 0.01f, 3.14f
            );
            int max_samples = static_cast<int>(r.max_samples);
            if (prop_slider_int(
                    "Max Samples", "Maximum number of stored ribbon samples.", &max_samples, 2, 1024
                )) {
                r.max_samples = static_cast<std::size_t>(max_samples);
                edited        = true;
            }
            edited |= prop_slider_int(
                "Smoothing Subdivisions", "Smoothing subdivisions between ribbon samples.",
                &r.smoothing_subdivisions, 0, 8
            );
            edited |= prop_checkbox(
                "Adaptive Sampling", "Increase sampling density around tight turns.",
                &r.adaptive_sampling
            );
            static const char* const curves[] = {
                "Linear", "Sine", "Ease In", "Ease Out", "Triangle"
            };
            int curve = static_cast<int>(r.width_curve);
            if (prop_combo(
                    "Width Curve", "Width falloff curve from head to tail.", &curve, curves, 5
                )) {
                r.width_curve = static_cast<RibbonWidthCurve>(curve);
                edited        = true;
            }
            edited |= prop_slider_float(
                "Width Power", "Exponent applied to the width curve.", &r.width_power, 0.1f, 5.0f
            );
            edited |= prop_checkbox(
                "Camera Facing", "Orient ribbon cross-section toward the camera.",
                &r.camera_facing
            );
            edited |= prop_checkbox(
                "Arc Length UV", "Use arc length for the texture U coordinate.", &r.arc_length_uv
            );
            edited |= prop_slider_float(
                "UV Repeat Length", "World length of one ribbon texture repeat.",
                &r.uv_repeat_length, 0.05f, 5.0f
            );
            r.fade_in_time = std::min(r.fade_in_time, r.lifetime);
            r.fade_time    = std::min(r.fade_time, r.lifetime);
            edited |= prop_slider_float(
                "Fade In Time", "Fade-in duration at the ribbon head (s).", &r.fade_in_time, 0.0f,
                r.lifetime
            );
            edited |= prop_slider_float(
                "Fade Time", "Fade-out duration toward the ribbon tail (s).", &r.fade_time, 0.0f,
                r.lifetime
            );
            edited |= prop_color3("Head Color", "Ribbon color at the head.", r.head_color.data());
            edited |= prop_color3("Tail Color", "Ribbon color at the tail.", r.tail_color.data());
            edited |= prop_slider_float(
                "Algorithm Opacity", "Opacity computed inside the ribbon algorithm.", &r.opacity,
                0.0f, 1.0f
            );
            end_properties();
        }
        if (ImGui::CollapsingHeader("Geometry Debug")) {
            if (begin_properties("##ribbon_debug_props")) {
                prop_checkbox(
                    "Show Wireframe",
                    "Draw the actual ribbon triangle mesh wireframe in low-saturation cyan.",
                    &debug_options.trail_geometry_wireframe
                );
                prop_checkbox(
                    "Show Sample Points",
                    "Draw the raw RibbonTrail history sample points in warm yellow.",
                    &debug_options.trail_geometry_sample_points
                );
                prop_checkbox(
                    "Show Centerline",
                    "Draw the smoothed centerline used for mesh generation in thin white.",
                    &debug_options.trail_geometry_centerline
                );
                end_properties();
            }
            const TrailGeometryStats& stats = debug_options.trail_geometry_stats;
            if (begin_properties("##ribbon_debug_stats")) {
                prop_row_begin("Raw Samples", "Number of raw trajectory samples currently stored.");
                ImGui::Text("%zu", stats.raw_samples);
                prop_row_end();
                prop_row_begin("Centerline Points",
                               "Number of centerline points after Catmull-Rom smoothing.");
                ImGui::Text("%zu", stats.centerline_points);
                prop_row_end();
                prop_row_begin("Vertices", "Actual vertex count of the generated ribbon mesh.");
                ImGui::Text("%zu", stats.vertices);
                prop_row_end();
                prop_row_begin("Triangles", "Actual triangle count of the generated ribbon mesh.");
                ImGui::Text("%zu", stats.triangles);
                prop_row_end();
                end_properties();
            }
        }
    }

    if (ImGui::CollapsingHeader("Particles")) {
        if (trail_lab.particle_type == TrailParticleType::Billboard) {
            auto& p = trail_lab.particles;
            if (begin_properties("##adv_particles_billboard")) {
                edited |= prop_slider_float(
                    "Emit Rate", "Particles emitted per second.", &p.emit_rate, 0.0f, 1000.0f
                );
                edited |= prop_slider_float(
                    "Lifetime", "Particle lifetime in seconds.", &p.lifetime, 0.1f, 10.0f
                );
                edited |= prop_slider_float(
                    "Initial Size", "Initial particle size.", &p.size0, 0.001f, 0.5f, "%.3f"
                );
                edited |= prop_slider_float(
                    "End Scale", "Size multiplier at the end of particle lifetime.", &p.end_scale,
                    0.0f, 3.0f
                );
                edited |= prop_slider_float(
                    "Start Alpha", "Initial particle opacity.", &p.start_alpha, 0.0f, 1.0f
                );
                edited |= prop_color3("Base Color", "Base particle color.", p.base_color.data());
                edited |= prop_slider_float(
                    "Initial Speed", "Initial particle speed from the emitter.", &p.initial_speed,
                    0.0f, 20.0f
                );
                edited |= prop_vec3(
                    "Initial Direction", "Initial particle emission direction.",
                    p.initial_direction.data(), 0.02f, -1.0f, 1.0f, "%.2f",
                    ImGuiSliderFlags_AlwaysClamp
                );
                edited |= prop_vec3(
                    "Gravity", "Particle gravity acceleration.", p.gravity.data(), 0.02f, -30.0f,
                    30.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp
                );
                edited |= prop_slider_float(
                    "Speed Spread", "Random speed variation.", &p.speed_spread, 0.0f, 5.0f
                );
                int max_particles = static_cast<int>(p.max_particles);
                if (prop_slider_int(
                        "Max Particles", "Maximum number of live particles.", &max_particles, 1,
                        10000
                    )) {
                    p.max_particles = static_cast<std::size_t>(max_particles);
                    edited          = true;
                }
                end_properties();
            }
        } else if (trail_lab.particle_type == TrailParticleType::StarGlow) {
            auto& p = trail_lab.star_circle;
            if (begin_properties("##adv_particles_star")) {
                edited |= prop_slider_float(
                    "Star Rate", "Star particles emitted per second.", &p.star_emit_rate, 0.0f,
                    200.0f
                );
                edited |= prop_slider_float(
                    "Circle Rate", "Circle particles emitted per second.", &p.circle_emit_rate,
                    0.0f, 200.0f
                );
                edited |= prop_slider_float(
                    "Star Lifetime", "Star particle lifetime (s).", &p.star_lifetime, 0.1f, 10.0f
                );
                edited |= prop_slider_float(
                    "Circle Lifetime", "Circle particle lifetime (s).", &p.circle_lifetime, 0.1f,
                    10.0f
                );
                edited |= prop_slider_float2(
                    "Star Size Min/Max", "Minimum and maximum star size.", &p.star_size_min, 0.02f,
                    1.5f
                );
                edited |= prop_slider_float2(
                    "Circle Size Min/Max", "Minimum and maximum circle size.", &p.circle_size_min,
                    0.005f, 0.4f
                );
                edited |= prop_color3("Star Color", "Star particle color.", p.star_color.data());
                edited |= prop_color3(
                    "Circle Color", "Circle particle color.", p.circle_color.data()
                );
                edited |= prop_slider_float(
                    "Star Alpha", "Star particle opacity.", &p.star_alpha, 0.0f, 1.0f
                );
                edited |= prop_slider_float2(
                    "Circle Alpha Min/Max", "Minimum and maximum circle opacity.",
                    &p.circle_alpha_min, 0.0f, 1.0f
                );
                edited |= prop_slider_float(
                    "Initial Speed", "Initial particle speed.", &p.initial_speed, 0.0f, 10.0f
                );
                edited |= prop_slider_float(
                    "Speed Spread", "Random speed variation.", &p.speed_spread, 0.0f, 10.0f
                );
                edited |= prop_vec3(
                    "Particle Gravity", "Particle gravity acceleration.", p.gravity.data(), 0.02f,
                    -30.0f, 30.0f, "%.2f"
                );
                int max_particles = static_cast<int>(p.max_particles);
                if (prop_slider_int(
                        "Max Particles", "Maximum number of live particles.", &max_particles, 1,
                        5000
                    )) {
                    p.max_particles = static_cast<std::size_t>(max_particles);
                    edited          = true;
                }
                end_properties();
            }
        } else {
            auto& p = trail_lab.cube;
            if (begin_properties("##adv_particles_cube")) {
                edited |= prop_slider_float(
                    "Emit Rate", "Cube particles emitted per second.", &p.emit_rate, 0.0f, 300.0f
                );
                edited |= prop_slider_float(
                    "Lifetime", "Cube particle lifetime in seconds.", &p.lifetime, 0.1f, 10.0f
                );
                edited |= prop_slider_float2(
                    "Size Min/Max", "Minimum and maximum cube size.", &p.size_min, 0.01f, 1.0f
                );
                edited |= prop_color3("Cube Color", "Cube particle color.", p.color.data());
                edited |= prop_slider_float(
                    "Start Alpha", "Initial cube opacity.", &p.start_alpha, 0.0f, 1.0f
                );
                edited |= prop_slider_float(
                    "Fade Start", "Normalized lifetime where cube fade-out begins.", &p.fade_start,
                    0.0f, 1.0f
                );
                edited |= prop_slider_float(
                    "Initial Speed", "Initial cube speed.", &p.initial_speed, 0.0f, 10.0f
                );
                edited |= prop_slider_float(
                    "Speed Spread", "Random speed variation.", &p.speed_spread, 0.0f, 10.0f
                );
                edited |= prop_vec3(
                    "Particle Gravity", "Particle gravity acceleration.", p.gravity.data(), 0.02f,
                    -30.0f, 30.0f, "%.2f"
                );
                int max_particles = static_cast<int>(p.max_particles);
                if (prop_slider_int(
                        "Max Particles", "Maximum number of live particles.", &max_particles, 1,
                        5000
                    )) {
                    p.max_particles = static_cast<std::size_t>(max_particles);
                    edited          = true;
                }
                end_properties();
            }
        }
    }

    if (ImGui::CollapsingHeader("Rendering")) render_trail_rendering_settings();
    if (edited) trail_lab.preset = TrailLabPreset::Custom;
}

void Toolbar::render_trail_page(Scene& scene)
{
    const float footer_h = playback_footer_height();
    const float sep_h    = ImGui::GetStyle().ItemSpacing.y * 2.0f + px(1.0f);
    const float avail_y  = ImGui::GetContentRegionAvail().y;
    const float scroll_h = std::max(px(80.0f), avail_y - footer_h - sep_h);
    ImGui::BeginChild("TrailPageScroll", ImVec2(0.0f, scroll_h), false);
    render_presets_section(scene);
    render_trail_source_section(scene);
    render_display_section();
    render_advanced_section(scene);
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::BeginChild(
        "TrailPageFooter", ImVec2(0.0f, footer_h), false,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse
    );
    render_playback_footer(scene);
    ImGui::EndChild();
}

void Toolbar::render_scene_page(Scene& scene)
{
    ImGui::BeginChild("ScenePageScroll", ImVec2(0.0f, 0.0f), false);
    static int current_solver_index = 0;
    if (begin_properties("##scene_sim_props")) {
        int solver = current_solver_index;
        if (prop_combo(
                "Kinetic Solver", "Fixed-step integration method for physics simulation.", &solver,
                solver_names, 4
            )) {
            current_solver_index = solver;
            switch (current_solver_index) {
            case 0: Object::step = forward_euler_step; break;
            case 1: Object::step = runge_kutta_step; break;
            case 2: Object::step = backward_euler_step; break;
            case 3: Object::step = symplectic_euler_step; break;
            default: Object::step = forward_euler_step; break;
            }
        }
        float fps = 1.0f / time_step;
        if (prop_slider_float(
                "Simulation FPS", "Physics fixed-step frequency.", &fps, 5.0f, 60.0f, "%.1f"
            )) {
            time_step = 1.0f / fps;
        }
        prop_checkbox(
            "Use BVH", "Use BVH to accelerate collision (when available).",
            &Object::BVH_for_collision
        );
        end_properties();
    }
    draw_section_title("Simulation Control");
    const float gap    = ImGui::GetStyle().ItemSpacing.x;
    const float full_w = ImGui::GetContentRegionAvail().x;
    const float bw     = std::max(px(48.0f), (full_w - gap * 2.0f) / 3.0f);
    if (ImGui::Button("Start", ImVec2(bw, 0.0f))) scene.start_simulation();
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("Stop", ImVec2(bw, 0.0f))) scene.stop_simulation();
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("Reset", ImVec2(bw, 0.0f))) {
        scene.reset_simulation();
        if (on_reset_trail) on_reset_trail();
    }

    scene_hierarchies(scene);
    Object* selected_object = scene.selected_object;
    if (scene.arrows.n_arrows() > 0) scene.arrows.clear();
    const bool simulation_running = scene.check_during_simulation();
    if (selected_object != nullptr) {
        draw_section_title("Physical Properties");
        if (simulation_running) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted("Stop simulation to edit properties.");
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
        if (begin_properties("##physical_props")) {
            ImGui::BeginDisabled(simulation_running);
            prop_drag_float(
                "Mass", "Object mass in kilograms.", &selected_object->mass, PHYSICS_UNIT,
                -FLOAT_INF, FLOAT_INF, "%.2f kg"
            );
            prop_vec3(
                "Velocity (m/s)", "Object velocity in m/s (X / Y / Z).",
                selected_object->velocity.data(), PHYSICS_UNIT, -FLOAT_INF, FLOAT_INF, "%.2f"
            );
            prop_vec3(
                "Force (N)", "Object constant force in N (X / Y / Z).",
                selected_object->force.data(), PHYSICS_UNIT, -FLOAT_INF, FLOAT_INF, "%.2f"
            );
            ImGui::EndDisabled();
            end_properties();
        }
    }
    if (selected_object) {
        scene.arrows.add_arrow(
            selected_object->center, selected_object->center + selected_object->velocity
        );
    }
    ImGui::EndChild();
}

void Toolbar::simulate_mode(Scene& scene)
{
    if (ImGui::BeginTabItem("Simulate")) {
        switch_mode(WorkingMode::SIMULATE, scene);
        if (ImGui::BeginTabBar("SimulatePages")) {
            if (ImGui::BeginTabItem("Trail")) {
                render_trail_page(scene);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Scene")) {
                render_scene_page(scene);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::EndTabItem();
    }
}
