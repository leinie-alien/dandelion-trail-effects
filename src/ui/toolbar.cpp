#include "toolbar.h"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <limits>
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
    ImGui::SetNextWindowSize(ImVec2(px(300.0f), px(500.0f)), ImGuiCond_Once);
    ImGui::Begin("Tools");
    if (ImGui::BeginTabBar("Mode")) {
        layout_mode(scene);
        model_mode(scene);
        render_mode(scene);
        simulate_mode(scene);
        ImGui::EndTabBar(); // Mode
    }
    ImGui::End(); // End Tools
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
        ImGui::EndTabItem();
    }
}

void Toolbar::model_mode(Scene& scene)
{
    if (ImGui::BeginTabItem("Model")) {
        switch_mode(WorkingMode::MODEL, scene);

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

        ImGui::EndTabItem();
    }
}

const char* solver_names[] = {
    "Forward Euler", "4-th Runge-Kutta", "Backward Euler", "Symplectic Euler"
};

void Toolbar::render_trail_display_settings()
{
    static const char* particle_types[] = {"Billboard", "Star & Glow", "3D Cube"};
    int particle_type = static_cast<int>(trail_lab.particle_type);
    if (ImGui::Combo("Particle Type", &particle_type, particle_types, 3)) {
        trail_lab.particle_type = static_cast<TrailParticleType>(particle_type);
        trail_lab.preset = TrailLabPreset::Custom;
    }
    ImGui::TextDisabled("Active: %s. Apply & Restart to change type.",
                        particle_types[static_cast<int>(trail_lab.applied_particle_type)]);
    static const char* display_names[] = {"Ribbon Only", "Particle Only", "Combined"};
    int display = static_cast<int>(debug_options.trail_display);
    if (ImGui::Combo("Display Mode", &display, display_names, 3))
        debug_options.trail_display = static_cast<TrailDisplayMode>(display);
    static const char* style_names[] = {"Energy", "Fire", "Natural (Smoke)"};
    int style = static_cast<int>(debug_options.trail_visual_style);
    if (ImGui::Combo("Trail Visual Style", &style, style_names, 3))
        debug_options.trail_visual_style = static_cast<TrailVisualStyle>(style);
    ImGui::TextDisabled("Visual Style affects Ribbon and Billboard only.");
    if (trail_lab.particle_type == TrailParticleType::Billboard) {
        static const char* appearance_names[] = {"Billboard", "Glow Sprite"};
        int appearance = static_cast<int>(debug_options.particle_representation);
        if (ImGui::Combo("Billboard Appearance", &appearance, appearance_names, 2))
            debug_options.particle_representation = static_cast<ParticleRepresentation>(appearance);
    }
    ImGui::Checkbox("Show Ribbon", &debug_options.trail_show_ribbon);
    ImGui::Checkbox("Show Particles", &debug_options.trail_show_particles);
    ImGui::Checkbox("Show Emitter", &debug_options.trail_show_emitter);
    ImGui::Checkbox("Hide Grid & Axes", &debug_options.trail_hide_helpers);
}

void Toolbar::render_trail_source_settings(Scene& scene)
{
    static const char* source_names[] = {"Motion Emitter", "Scene Object", "Mouse Cursor"};
    const int          source_index   = static_cast<int>(trail_lab.source_type);
    if (ImGui::BeginCombo("Source Type", source_names[source_index])) {
        for (int i = 0; i < 3; ++i) {
            const bool selected = i == source_index;
            if (ImGui::Selectable(source_names[i], selected)) {
                trail_lab.source_type = static_cast<TrailSourceType>(i);
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    if (trail_lab.source_type == TrailSourceType::MouseCursor) {
        ImGui::Checkbox("Enable Trail", &trail_lab.mouse_cursor.enabled);
        ImGui::TextDisabled("Move the cursor inside the 3D viewport to draw a trail.");
        ImGui::TextDisabled("Stops on GUI hover, outside viewport, or when stationary.");
        return;
    }
    if (trail_lab.source_type != TrailSourceType::SceneObject) {
        ImGui::TextDisabled("Trail follows the Motion Settings trajectory below.");
        return;
    }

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
    if (ImGui::BeginCombo("Target Object", preview.c_str())) {
        for (int i = 0; i < static_cast<int>(objects.size()); ++i) {
            const bool selected = i == selected_index;
            if (ImGui::Selectable(objects[i].second.c_str(), selected)) {
                trail_lab.object_source.target_object_id = objects[i].first;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        if (objects.empty()) {
            ImGui::TextDisabled("Import a model from File first.");
        }
        ImGui::EndCombo();
    }
    if (target_id != kInvalidObjectId && selected_index < 0) {
        ImGui::TextDisabled("Target object is missing; select another object.");
    }
    ImGui::DragFloat3("Attach Offset (Local)", trail_lab.object_source.local_offset.data(), 0.02f,
                      -20.0f, 20.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox("Enable Trail", &trail_lab.object_source.enabled);
    ImGui::Checkbox("Mouse Drag", &trail_lab.object_source.mouse_drag);
    ImGui::TextDisabled("Local X / Y / Z is transformed by object.model().");
    ImGui::TextDisabled("Stops emitting when the object is stationary.");
    ImGui::TextDisabled("Mouse Drag: left-drag target in viewport (Alt/Ctrl/Middle keep camera).");
}

void Toolbar::render_trail_rendering_settings()
{
    auto& trail = debug_options.trail_rendering;
    ImGui::SliderFloat("Ribbon Opacity", &trail.ribbon_opacity, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Ribbon Flow Speed", &trail.ribbon_flow_speed, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    if (trail_lab.particle_type != TrailParticleType::Cube)
        ImGui::SliderFloat("Particle Opacity", &trail.particle_opacity, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Particle Size Scale", &trail.particle_size_scale, 0.1f, 3.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    if (trail_lab.particle_type == TrailParticleType::StarGlow) {
        ImGui::SliderFloat("Near Glow Intensity", &trail.glow_near_intensity, 0.0f, 1.0f);
        ImGui::SliderFloat("Far Glow Intensity", &trail.glow_far_intensity, 0.0f, 1.0f);
        if (debug_options.trail_visual_style == TrailVisualStyle::Energy)
            ImGui::SliderFloat("Stardust Blend", &trail.stardust_blend, 0.0f, 1.0f);
    }
    if (trail_lab.particle_type == TrailParticleType::Cube)
        ImGui::SliderFloat("Cube Light Intensity", &trail.cube_light_intensity, 0.0f, 2.0f);
    if (trail_lab.particle_type == TrailParticleType::Billboard &&
        debug_options.trail_visual_style == TrailVisualStyle::Natural)
        ImGui::SliderFloat("Smoke Detail (0 Basic / 1 Enhanced)", &trail.smoke_detail, 0.0f, 1.0f);
    if (trail_lab.particle_type == TrailParticleType::Cube)
        ImGui::SliderFloat("Cube Material (0 Basic / 1 Enhanced)", &trail.cube_material, 0.0f, 1.0f);
    if (ImGui::Button("Reset Rendering Parameters")) trail = TrailRenderingParameters{};
}

void Toolbar::render_trail_lab(Scene& scene)
{
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (!ImGui::CollapsingHeader("Trail Lab")) return;
    ImGui::PushItemWidth(-px(140.0f));

    bool edited = false;
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::CollapsingHeader("Showcase Presets")) {
        static const char* presets[] = {"Module Defaults", "Integrated Showcase", "Energy Trail",
                                        "Fire Trail", "Smoke Trail", "Star & Glow", "Digital Dissolve (3D Cube)", "Hybrid Trail", "Custom"};
        int preset = static_cast<int>(trail_lab.preset);
        if (ImGui::Combo("Preset", &preset, presets, 9))
            trail_lab.select_preset(static_cast<TrailLabPreset>(preset));
        ImGui::TextDisabled("Select a preset, then play the complete setup.");
        if (ImGui::Button("Play Selected Preset")) {
            if (trail_lab.preset != TrailLabPreset::Custom)
                trail_lab.select_preset(trail_lab.preset, debug_options);
            scene.main_camera.position = trail_lab.showcase_camera_position();
            scene.main_camera.target = trail_lab.showcase_camera_target();
            trail_lab.apply_requested = true;
            scene.start_simulation();
        }
        if (ImGui::Button("Restore Showcase Camera")) {
            scene.main_camera.position = trail_lab.showcase_camera_position();
            scene.main_camera.target = trail_lab.showcase_camera_target();
        }
    }
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::CollapsingHeader("Trail Source")) render_trail_source_settings(scene);
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::CollapsingHeader("Display & Style")) render_trail_display_settings();
    if (ImGui::CollapsingHeader("Motion Settings")) {
        ImGui::PushID("Trajectory");
        int mode_index = static_cast<int>(trail_lab.motion.mode);
        static const char* modes[] = {"Uniform Linear", "Projectile"};
        if (ImGui::Combo("Motion Mode", &mode_index, modes, 2)) {
            trail_lab.motion.mode = static_cast<MotionMode>(mode_index);
            edited = true;
        }
        edited |= ImGui::DragFloat3("Start Position", trail_lab.motion.start_position.data(), 0.02f,
                                    -20.0f, 20.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        edited |= ImGui::DragFloat3("Initial Velocity", trail_lab.motion.initial_velocity.data(), 0.02f,
                                    -20.0f, 20.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        edited |= ImGui::DragFloat3("Gravity", trail_lab.motion.gravity.data(), 0.02f,
                                    -30.0f, 30.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextDisabled("Gravity affects Projectile mode only.");
        ImGui::PopID();
    }

    if (ImGui::CollapsingHeader("Ribbon Settings")) {
        ImGui::PushID("Ribbon");
        auto& r = trail_lab.ribbon;
        edited |= ImGui::SliderFloat("Width Start", &r.width_start, 0.0f, 1.0f);
        edited |= ImGui::SliderFloat("Width End", &r.width_end, 0.0f, 1.0f);
        edited |= ImGui::SliderFloat("Lifetime (s)", &r.lifetime, 0.1f, 10.0f);
        edited |= ImGui::SliderFloat("Sample Distance", &r.sample_distance, 0.0001f, 0.5f, "%.4f");
        edited |= ImGui::SliderFloat("Sample Angle (rad)", &r.sample_angle, 0.01f, 3.14f);
        int max_samples = static_cast<int>(r.max_samples);
        if (ImGui::SliderInt("Max Samples", &max_samples, 2, 1024)) {
            r.max_samples = static_cast<std::size_t>(max_samples);
            edited = true;
        }
        edited |= ImGui::SliderInt("Smoothing Subdivisions", &r.smoothing_subdivisions, 0, 8);
        edited |= ImGui::Checkbox("Adaptive Sampling", &r.adaptive_sampling);
        int curve = static_cast<int>(r.width_curve);
        static const char* curves[] = {"Linear", "Sine", "Ease In", "Ease Out", "Triangle"};
        if (ImGui::Combo("Width Curve", &curve, curves, 5)) {
            r.width_curve = static_cast<RibbonWidthCurve>(curve);
            edited = true;
        }
        edited |= ImGui::SliderFloat("Width Power", &r.width_power, 0.1f, 5.0f);
        edited |= ImGui::Checkbox("Camera Facing", &r.camera_facing);
        edited |= ImGui::Checkbox("Arc Length UV", &r.arc_length_uv);
        edited |= ImGui::SliderFloat("UV Repeat Length", &r.uv_repeat_length, 0.05f, 5.0f);
        r.fade_in_time = std::min(r.fade_in_time, r.lifetime);
        r.fade_time = std::min(r.fade_time, r.lifetime);
        edited |= ImGui::SliderFloat("Fade In Time (s)", &r.fade_in_time, 0.0f, r.lifetime);
        edited |= ImGui::SliderFloat("Fade Time (s)", &r.fade_time, 0.0f, r.lifetime);
        edited |= ImGui::ColorEdit3("Head Color", r.head_color.data());
        edited |= ImGui::ColorEdit3("Tail Color", r.tail_color.data());
        edited |= ImGui::SliderFloat("Algorithm Opacity", &r.opacity, 0.0f, 1.0f);
        ImGui::PopID();
    }

    if (ImGui::CollapsingHeader("Particle Settings")) {
        ImGui::PushID("Particle");
        if (trail_lab.particle_type == TrailParticleType::Billboard) {
        auto& p = trail_lab.particles;
        edited |= ImGui::SliderFloat("Emit Rate (/s)", &p.emit_rate, 0.0f, 1000.0f);
        edited |= ImGui::SliderFloat("Lifetime (s)", &p.lifetime, 0.1f, 10.0f);
        edited |= ImGui::SliderFloat("Initial Size", &p.size0, 0.001f, 0.5f, "%.3f");
        edited |= ImGui::SliderFloat("End Scale", &p.end_scale, 0.0f, 3.0f);
        edited |= ImGui::SliderFloat("Start Alpha", &p.start_alpha, 0.0f, 1.0f);
        edited |= ImGui::ColorEdit3("Base Color", p.base_color.data());
        edited |= ImGui::SliderFloat("Initial Speed", &p.initial_speed, 0.0f, 20.0f);
        edited |= ImGui::DragFloat3("Initial Direction", p.initial_direction.data(), 0.02f,
                                    -1.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        edited |= ImGui::DragFloat3("Gravity", p.gravity.data(), 0.02f,
                                    -30.0f, 30.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        edited |= ImGui::SliderFloat("Speed Spread", &p.speed_spread, 0.0f, 5.0f);
        int max_particles = static_cast<int>(p.max_particles);
        if (ImGui::SliderInt("Max Particles", &max_particles, 1, 10000)) {
            p.max_particles = static_cast<std::size_t>(max_particles);
            edited = true;
        }
        } else if (trail_lab.particle_type == TrailParticleType::StarGlow) {
            auto& p = trail_lab.star_circle;
            edited |= ImGui::SliderFloat("Star Rate (/s)", &p.star_emit_rate, 0.0f, 200.0f);
            edited |= ImGui::SliderFloat("Circle Rate (/s)", &p.circle_emit_rate, 0.0f, 200.0f);
            edited |= ImGui::SliderFloat("Star Lifetime (s)", &p.star_lifetime, 0.1f, 10.0f);
            edited |= ImGui::SliderFloat("Circle Lifetime (s)", &p.circle_lifetime, 0.1f, 10.0f);
            edited |= ImGui::SliderFloat2("Star Size Min/Max", &p.star_size_min, 0.02f, 1.5f);
            edited |= ImGui::SliderFloat2("Circle Size Min/Max", &p.circle_size_min, 0.005f, 0.4f);
            edited |= ImGui::ColorEdit3("Star Color", p.star_color.data());
            edited |= ImGui::ColorEdit3("Circle Color", p.circle_color.data());
            edited |= ImGui::SliderFloat("Star Alpha", &p.star_alpha, 0.0f, 1.0f);
            edited |= ImGui::SliderFloat2("Circle Alpha Min/Max", &p.circle_alpha_min, 0.0f, 1.0f);
            edited |= ImGui::SliderFloat("Initial Speed", &p.initial_speed, 0.0f, 10.0f);
            edited |= ImGui::SliderFloat("Speed Spread", &p.speed_spread, 0.0f, 10.0f);
            edited |= ImGui::DragFloat3("Particle Gravity", p.gravity.data(), 0.02f, -30.0f, 30.0f);
            int max_particles = static_cast<int>(p.max_particles);
            if (ImGui::SliderInt("Max Particles", &max_particles, 1, 5000)) {
                p.max_particles = static_cast<std::size_t>(max_particles);
                edited = true;
            }
        } else {
            auto& p = trail_lab.cube;
            edited |= ImGui::SliderFloat("Emit Rate (/s)", &p.emit_rate, 0.0f, 300.0f);
            edited |= ImGui::SliderFloat("Lifetime (s)", &p.lifetime, 0.1f, 10.0f);
            edited |= ImGui::SliderFloat2("Size Min/Max", &p.size_min, 0.01f, 1.0f);
            edited |= ImGui::ColorEdit3("Cube Color", p.color.data());
            edited |= ImGui::SliderFloat("Start Alpha", &p.start_alpha, 0.0f, 1.0f);
            edited |= ImGui::SliderFloat("Fade Start", &p.fade_start, 0.0f, 1.0f);
            edited |= ImGui::SliderFloat("Initial Speed", &p.initial_speed, 0.0f, 10.0f);
            edited |= ImGui::SliderFloat("Speed Spread", &p.speed_spread, 0.0f, 10.0f);
            edited |= ImGui::DragFloat3("Particle Gravity", p.gravity.data(), 0.02f, -30.0f, 30.0f);
            int max_particles = static_cast<int>(p.max_particles);
            if (ImGui::SliderInt("Max Particles", &max_particles, 1, 5000)) {
                p.max_particles = static_cast<std::size_t>(max_particles);
                edited = true;
            }
        }
        ImGui::PopID();
    }

    if (ImGui::CollapsingHeader("Rendering Settings")) render_trail_rendering_settings();
    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::CollapsingHeader("Playback Controls")) {
        ImGui::Checkbox("Emit New Trail", &debug_options.trail_emitting);
        ImGui::Checkbox("Auto Replay", &trail_lab.auto_replay);
        if (trail_lab.auto_replay)
            ImGui::SliderFloat("Cycle Duration (s)", &trail_lab.cycle_duration, 0.1f, 30.0f,
                               "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::Button("Apply & Restart")) {
            if (trail_lab.preset != TrailLabPreset::Custom)
                trail_lab.select_preset(trail_lab.preset, debug_options);
            trail_lab.apply_requested = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Restart Trajectory")) trail_lab.restart_requested = true;
        ImGui::TextDisabled("Restart uses the last applied algorithm settings.");
    }
    if (edited) trail_lab.preset = TrailLabPreset::Custom;
    ImGui::PopItemWidth();
}

void Toolbar::simulate_mode(Scene& scene)
{
    if (ImGui::BeginTabItem("Simulate")) {
        switch_mode(WorkingMode::SIMULATE, scene);

        static int current_solver_index = 0;
        ImGui::Combo("Kinetic Solver", &current_solver_index, solver_names, 4);
        switch (current_solver_index) {
        case 0: Object::step = forward_euler_step; break;
        case 1: Object::step = runge_kutta_step; break;
        case 2: Object::step = backward_euler_step; break;
        case 3: Object::step = symplectic_euler_step; break;
        default: Object::step = forward_euler_step; break;
        }
        float fps = 1.0f / time_step;
        ImGui::SetNextItemWidth(ImGui::CalcItemWidth() * 0.8f);
        ImGui::SliderFloat(
            "Simulation FPS", &fps, 5.0f, 60.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp
        );
        time_step = 1.0f / fps;
        ImGui::Checkbox("Use BVH to accelerate collision", &Object::BVH_for_collision);
        ImGui::SeparatorText("Simulation Control");
        if (ImGui::Button("Start")) {
            scene.start_simulation();
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop")) {
            scene.stop_simulation();
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset")) {
            scene.reset_simulation();
            if (on_reset_trail) {
                on_reset_trail();
            }
        }

        render_trail_lab(scene);

        scene_hierarchies(scene);
        Object* selected_object = scene.selected_object;
        if (scene.arrows.n_arrows() > 0)
            scene.arrows.clear();
        if (!scene.check_during_simulation() && selected_object != nullptr) {
            ImGui::SeparatorText("Physical Properties");
            ImGui::Text("Mass");
            ImGui::DragFloat(
                "mass", &(selected_object->mass), PHYSICS_UNIT, -FLOAT_INF, FLOAT_INF, "%.2f kg"
            );

            ImGui::Text("Velocity");
            ImGui::PushID("Velocity##");
            Vector3f& velocity = selected_object->velocity;
            xyz_drag(&velocity.x(), &velocity.y(), &velocity.z(), PHYSICS_UNIT, "%.2f m/s");
            ImGui::PopID();

            ImGui::Text("Force");
            ImGui::PushID("Force##");
            Vector3f& force = selected_object->force;
            xyz_drag(&force.x(), &force.y(), &force.z(), PHYSICS_UNIT, "%.2f N");
            ImGui::PopID();
        }
        if (selected_object) {
            scene.arrows.add_arrow(
                selected_object->center, selected_object->center + selected_object->velocity
            );
        }
        ImGui::EndTabItem();
    }
}
