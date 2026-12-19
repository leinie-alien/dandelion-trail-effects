#include "preview_renderer.h"

#include <algorithm>
#include <cstring>
#include <array>
#include <cmath>
#include <memory>
#include <vector>
#include <unordered_set>
#include <variant>

#include <Eigen/Core>

#include "../utils/logger.h"
#include "../utils/math.hpp"

using Eigen::Matrix4f;
using Eigen::Vector3f;
using std::array;
using std::holds_alternative;
using std::make_unique;
using std::memcpy;
using std::size_t;
using std::unique_ptr;
using std::unordered_map;
using std::unordered_set;
using std::vector;

namespace {

// 交互式数据源（Scene Object 拖拽 / Mouse Cursor）在两个固定步之间移动很远时，
// 将发射点线段切分为多个子步补采样，避免快速移动导致粒子聚成一团或条带粗糙。
constexpr float kInteractiveMaxSegment      = 0.10f;
constexpr int   kInteractiveMaxSubdivisions = 8;

Object* find_object_mutable(Scene& scene, std::size_t object_id)
{
    if (object_id == kInvalidObjectId) return nullptr;
    Object* found = nullptr;
    scene.for_each_object([&found, object_id](Object& object) -> void {
        if (object.id == object_id) found = &object;
    });
    return found;
}

void create_trail_emitter_mesh(GL::DrawableMesh& mesh)
{
    constexpr int slices = 24;
    constexpr int stacks = 12;
    constexpr float radius = 0.075f;
    constexpr float pi = 3.14159265358979323846f;

    mesh.positions.data.reserve((stacks + 1) * (slices + 1) * 3);
    mesh.normals.data.reserve((stacks + 1) * (slices + 1) * 3);
    mesh.triangles.data.reserve(stacks * slices * 6);

    for (int stack = 0; stack <= stacks; ++stack) {
        const float theta = pi * static_cast<float>(stack) / stacks;
        const float y = std::cos(theta);
        const float ring = std::sin(theta);
        for (int slice = 0; slice <= slices; ++slice) {
            const float phi = 2.0f * pi * static_cast<float>(slice) / slices;
            const float x = ring * std::cos(phi);
            const float z = ring * std::sin(phi);
            mesh.positions.data.insert(mesh.positions.data.end(), {radius * x, radius * y, radius * z});
            mesh.normals.data.insert(mesh.normals.data.end(), {x, y, z});
        }
    }
    for (int stack = 0; stack < stacks; ++stack) {
        for (int slice = 0; slice < slices; ++slice) {
            const unsigned int a = static_cast<unsigned int>(stack * (slices + 1) + slice);
            const unsigned int b = a + 1;
            const unsigned int c = a + slices + 1;
            const unsigned int d = c + 1;
            mesh.triangles.data.insert(mesh.triangles.data.end(), {a, b, c, b, d, c});
        }
    }
    mesh.to_gpu();
}

// 保存/恢复 Ribbon Geometry Debug 修改过的 OpenGL 状态，避免影响后续场景与叠加指示器绘制。
class RibbonDebugStateGuard
{
public:
    RibbonDebugStateGuard()
    {
        depth_test_ = glIsEnabled(GL_DEPTH_TEST);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask_);
        blend_ = glIsEnabled(GL_BLEND);
        glGetIntegerv(GL_BLEND_SRC_RGB, &src_rgb_);
        glGetIntegerv(GL_BLEND_DST_RGB, &dst_rgb_);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &src_alpha_);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &dst_alpha_);
        glGetFloatv(GL_LINE_WIDTH, &line_width_);
        glGetFloatv(GL_POINT_SIZE, &point_size_);
        glGetIntegerv(GL_POLYGON_MODE, polygon_mode_);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program_);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao_);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer_);
    }

    ~RibbonDebugStateGuard()
    {
        glLineWidth(line_width_);
        glPointSize(point_size_);
        glPolygonMode(GL_FRONT_AND_BACK, static_cast<GLenum>(polygon_mode_[0]));
        if (depth_test_) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        glDepthMask(depth_mask_);
        if (blend_) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        glBlendFuncSeparate(static_cast<GLenum>(src_rgb_), static_cast<GLenum>(dst_rgb_),
                            static_cast<GLenum>(src_alpha_), static_cast<GLenum>(dst_alpha_));
        glUseProgram(static_cast<GLuint>(program_));
        glBindVertexArray(static_cast<GLuint>(vao_));
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(array_buffer_));
    }

private:
    GLboolean depth_test_ = GL_FALSE;
    GLboolean depth_mask_ = GL_TRUE;
    GLboolean blend_ = GL_FALSE;
    GLint src_rgb_ = GL_ONE;
    GLint dst_rgb_ = GL_ZERO;
    GLint src_alpha_ = GL_ONE;
    GLint dst_alpha_ = GL_ZERO;
    GLfloat line_width_ = 1.0f;
    GLfloat point_size_ = 1.0f;
    GLint polygon_mode_[2] = {GL_FILL, GL_FILL};
    GLint program_ = 0;
    GLint vao_ = 0;
    GLint array_buffer_ = 0;
};

} // namespace

PreviewRenderer::PreviewRenderer()
{
    logger = get_logger("PreviewRenderer");
    apply_trail_lab_settings(TrailLabSettings{});
}

void PreviewRenderer::compile_shaders()
{
    primitive_shader = make_unique<Shader>(logger);
    primitive_shader->load_vertex_shader("resources/shaders/primitive.vert");
    primitive_shader->load_fragment_shader("resources/shaders/copy-color.frag");
    if (!primitive_shader->compile()) {
        logger->critical("Failed to compile primitive shader");
    }
    phong_shader = make_unique<Shader>(logger);
    phong_shader->load_vertex_shader("resources/shaders/phong.vert");
    phong_shader->load_fragment_shader("resources/shaders/copy-color.frag");
    if (!phong_shader->compile()) {
        logger->critical("Failed to compile Phong shader");
    }
    trail_renderer = make_unique<TrailRenderer>();
    trail_renderer->initialize();
    trail_emitter_mesh_ = make_unique<GL::DrawableMesh>();
    create_trail_emitter_mesh(*trail_emitter_mesh_);
    ribbon_debug_vao_ = make_unique<GL::VertexArrayObject>();
    ribbon_debug_positions_ = make_unique<GL::ArrayBuffer<float, 3>>(GL_DYNAMIC_DRAW, 0);
    ribbon_debug_vao_->bind();
    ribbon_debug_positions_->bind();
    ribbon_debug_positions_->specify_vertex_attribute();
    ribbon_debug_vao_->release();
}

void PreviewRenderer::delete_shaders()
{
    if (trail_renderer) {
        trail_renderer->shutdown();
        trail_renderer.reset();
    }
    primitive_shader.reset();
    phong_shader.reset();
}

void PreviewRenderer::delete_drawable_resources()
{
    ribbon_debug_positions_.reset();
    ribbon_debug_vao_.reset();
    trail_emitter_mesh_.reset();
    general_meshes.clear();
    general_linesets.clear();
    overlay_meshes.clear();
    overlay_linesets.clear();
}

void PreviewRenderer::render(Scene& scene, WorkingMode mode, const DebugOptions& debug_options)
{
    if (mode == WorkingMode::MODEL && scene.halfedge_mesh) {
        scene.halfedge_mesh->sync();
    }
    update_drawable_meshes(scene);
    update_drawable_linesets(scene);
    logger->trace("all render data has been transferred to GPU");

    const Matrix4f view_projection = scene.main_camera.projection() * scene.main_camera.view();
    // Showcase 是干净的展示视口：隐藏选中线框、编辑叠加标记、速度箭头与辅助发射球，
    // 但保留物体实体/材质/光照、全部拖尾效果以及用户主动开启的 Ribbon Geometry Debug。
    const bool showcase_clean = mode == WorkingMode::SIMULATE && debug_options.trail_viewport_showcase;

    // The Phong shader is used to render triangle meshes.
    logger->trace("rendering meshes with Phong material");
    phong_shader->use();
    phong_shader->set_uniform("view_projection", view_projection);
    phong_shader->set_uniform("camera_position", scene.main_camera.position);
    scene.for_each_object([this, &scene, mode](const Object& object) -> void {
        if (object.material->type() != MaterialType::Phong)
            return;
        const Mesh*             mesh             = &object.mesh;
        const PhongMaterial&    material         = dynamic_cast<PhongMaterial&>(*(object.material));
        const Matrix4f          model            = object.model();
        const GL::DrawableMesh* drawable_mesh    = general_meshes[mesh].get();
        const Matrix4f          normal_transform = model.inverse().transpose();
        if (mode == WorkingMode::MODEL && scene.selected_object == &object)
            phong_shader->set_uniform("model", I4f);
        else
            phong_shader->set_uniform("model", model);
        phong_shader->set_uniform("normal_transform", normal_transform);
        phong_shader->set_uniform("material.ambient", material.ambient);
        phong_shader->set_uniform("material.diffuse", material.diffuse);
        phong_shader->set_uniform("material.specular", material.specular);
        phong_shader->set_uniform("material.shininess", material.shininess);
        drawable_mesh->VAO.bind();
        drawable_mesh->triangles.bind();
        glDrawElements(
            GL_TRIANGLES, static_cast<GLsizei>(drawable_mesh->triangles.data.size()),
            GL_UNSIGNED_INT, (void*)0
        );
        drawable_mesh->triangles.release();
        drawable_mesh->VAO.release();
    });
    // Phong shader off

    // The primitive shader is used first to render primitives with a uniform color.
    primitive_shader->use();
    primitive_shader->set_uniform("view_projection", view_projection);
    primitive_shader->set_uniform("color", highlight_wireframe_color);
    // workspace_grid 仅在 Simulate Workspace 且开启 Grid 时替代完整 ground_grid 绘制；
    // Layout / Model / Render 始终沿用原有 ±1000 完整地面网格。
    unordered_set<const LineSet*> filtered_linesets = {
        &scene.camera_wireframe, &scene.workspace_grid
    };
    if (mode == WorkingMode::SIMULATE) {
        // Trail Lab 视口模式：Showcase 隐藏地面网格与世界坐标轴；Workspace 可分别开关。
        if (debug_options.trail_viewport_showcase) {
            filtered_linesets.insert(&scene.x_axis);
            filtered_linesets.insert(&scene.y_axis);
            filtered_linesets.insert(&scene.z_axis);
            filtered_linesets.insert(&scene.ground_grid);
            filtered_linesets.insert(&scene.picking_ray);
            if (scene.halfedge_mesh) {
                filtered_linesets.insert(&scene.halfedge_mesh->halfedge_arrows);
            }
        } else {
            filtered_linesets.insert(&scene.ground_grid);
            if (debug_options.trail_show_grid) filtered_linesets.erase(&scene.workspace_grid);
            if (!debug_options.trail_show_axes) {
                filtered_linesets.insert(&scene.x_axis);
                filtered_linesets.insert(&scene.y_axis);
                filtered_linesets.insert(&scene.z_axis);
            }
        }
    }
    logger->trace("rendering indicators requiring depth test");
    scene.for_each_object([this, &debug_options, &filtered_linesets, showcase_clean](const Object& object) -> void {
        const LineSet* boxes = &object.BVH_boxes;
        filtered_linesets.insert(boxes);
        if (debug_options.show_BVH && !showcase_clean) {
            const GL::DrawableLineSet* drawable_lineset = general_linesets[boxes].get();
            primitive_shader->set_uniform("model", object.model());
            drawable_lineset->VAO.bind();
            glDrawElements(
                GL_LINES, static_cast<GLsizei>(drawable_lineset->lines.data.size()),
                GL_UNSIGNED_INT, (void*)0
            );
        }
    });
    primitive_shader->set_uniform("color", scene.camera_wireframe.color);
    primitive_shader->set_uniform("model", Matrix4f(scene.camera.view().inverse()));
    const LineSet* camera = &scene.camera_wireframe;
    general_linesets[&scene.camera_wireframe]->VAO.bind();
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(camera->positions.size()));
    glDrawElements(
        GL_LINES, static_cast<GLsizei>(camera->n_lines() * 2), GL_UNSIGNED_INT, (void*)0
    );
    logger->trace("rendering general line sets");
    primitive_shader->set_uniform("model", I4f);
    // Workspace 视口使用低饱和辅助线配色；其他页面保持原有辅助元素外观。
    auto effective_line_color = [&scene, mode](const LineSet* lineset) -> Eigen::Vector3f {
        if (mode == WorkingMode::SIMULATE) {
            if (lineset == &scene.ground_grid || lineset == &scene.workspace_grid)
                return Eigen::Vector3f(RGB_COLOR(39, 46, 54));
            if (lineset == &scene.x_axis) return Eigen::Vector3f(RGB_COLOR(178, 74, 88));
            if (lineset == &scene.y_axis) return Eigen::Vector3f(RGB_COLOR(120, 158, 92));
            if (lineset == &scene.z_axis) return Eigen::Vector3f(RGB_COLOR(92, 134, 180));
        }
        return lineset->color;
    };
    GLfloat default_line_width = 1.0f;
    glGetFloatv(GL_LINE_WIDTH, &default_line_width);
    for (const auto& [lineset, drawable_lineset]: general_linesets) {
        if (filtered_linesets.contains(lineset))
            continue;
        // Workspace 地面网格使用约 1 个物理像素的细线，避免抢占拖尾主体。
        const bool thin_grid =
            mode == WorkingMode::SIMULATE && lineset == &scene.workspace_grid;
        if (thin_grid) glLineWidth(1.0f);
        primitive_shader->set_uniform("color", effective_line_color(lineset));
        drawable_lineset->VAO.bind();
        glDrawElements(
            GL_LINES, static_cast<GLsizei>(drawable_lineset->lines.data.size()), GL_UNSIGNED_INT,
            (void*)0
        );
        if (thin_grid) glLineWidth(default_line_width);
    }

    const bool highlight_selected_object = !showcase_clean &&
        (mode == WorkingMode::LAYOUT || mode == WorkingMode::SIMULATE || mode == WorkingMode::MODEL);
    if (highlight_selected_object) {
        render_selected_object(scene, mode);
    }
    render_trail_effects(scene, mode, debug_options);
    // Disable depth test to render indicators.
    logger->trace("rendering overlay indicators");
    glDisable(GL_DEPTH_TEST);
    if (mode == WorkingMode::RENDER) {
        const Mesh* light_indicator = &scene.light_indicator;
        primitive_shader->set_uniform("color", default_wireframe_color);
        for (const Light& light: scene.lights) {
            Matrix4f model          = Matrix4f::Identity();
            model.block<3, 1>(0, 3) = light.position;
            primitive_shader->set_uniform("model", model);
            overlay_meshes[light_indicator]->VAO.bind();
            glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(light_indicator->positions.size()));
        }
    }
    if (!showcase_clean) {
        primitive_shader->set_uniform("model", I4f);
        primitive_shader->set_uniform("color", highlight_face_color);
        const Mesh*             element      = &scene.highlighted_element;
        const GL::DrawableMesh* overlay_mesh = overlay_meshes[element].get();
        if (holds_alternative<const Halfedge*>(scene.selected_element)) {
            const LineSet* halfedge = &scene.highlighted_halfedge;
            overlay_linesets[halfedge]->VAO.bind();
            glDrawElements(
                GL_LINES, static_cast<GLsizei>(halfedge->n_lines() * 2), GL_UNSIGNED_INT,
                (void*)0
            );
        } else if (holds_alternative<Vertex*>(scene.selected_element)) {
            overlay_mesh->VAO.bind();
            glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(overlay_mesh->positions.count()));
        } else if (holds_alternative<Light*>(scene.selected_element)) {
            overlay_mesh->VAO.bind();
            const Light* light      = std::get<Light*>(scene.selected_element);
            Matrix4f     model      = Matrix4f::Identity();
            model.block<3, 1>(0, 3) = light->position;
            primitive_shader->set_uniform("model", model);
            overlay_mesh->VAO.bind();
            glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(overlay_mesh->positions.count()));
        } else if (holds_alternative<Edge*>(scene.selected_element)) {
            overlay_mesh->VAO.bind();
            overlay_mesh->edges.bind();
            glDrawElements(
                GL_LINES, static_cast<GLsizei>(overlay_mesh->edges.data.size()), GL_UNSIGNED_INT,
                (void*)0
            );
        } else if (holds_alternative<Face*>(scene.selected_element)) {
            overlay_mesh->VAO.bind();
            glDrawElements(
                GL_TRIANGLES, static_cast<GLsizei>(overlay_mesh->triangles.data.size()),
                GL_UNSIGNED_INT, (void*)0
            );
        }
        const LineSet* arrows = &scene.arrows;
        overlay_linesets[arrows]->VAO.bind();
        glDrawElements(
            GL_LINES, static_cast<GLsizei>(arrows->n_lines() * 2), GL_UNSIGNED_INT, (void*)0
        );
    }
    glEnable(GL_DEPTH_TEST);
    // Primitive shader off
}

void PreviewRenderer::render_trail_effects(Scene& scene, WorkingMode mode, const DebugOptions& debug_options)
{
    if (mode != WorkingMode::SIMULATE || !trail_renderer) return;
    const Eigen::Matrix4f view = scene.main_camera.view();
    const Eigen::Matrix4f view_projection = scene.main_camera.projection() * view;
    Eigen::Vector3f emitter_position = trail_motion_.current_position();
    // Mouse Cursor 数据源默认隐藏演示发射体；Scene Object 使用导入物体自身，Showcase 下同时隐藏
    // 附着点辅助球；Motion Emitter 的展示发射体属于预设效果，保持不变。
    const bool showcase_clean = mode == WorkingMode::SIMULATE && debug_options.trail_viewport_showcase;
    bool emitter_visible = debug_options.trail_show_emitter &&
                           active_source_type_ != TrailSourceType::MouseCursor;
    if (showcase_clean && active_source_type_ == TrailSourceType::SceneObject) {
        emitter_visible = false;
    }
    if (emitter_visible && active_source_type_ == TrailSourceType::SceneObject) {
        // 物体数据源：发射球显示在局部偏移经模型变换后的世界位置；目标失效时隐藏。
        Eigen::Vector3f queried_position;
        emitter_visible = object_source_.query_emitter_position(scene, queried_position);
        if (emitter_visible) emitter_position = queried_position;
    }
    const bool motion_emitter_visible =
        emitter_visible && active_source_type_ == TrailSourceType::MotionEmitter;
    // Energy / Stardust 保留球形发射体；其他展示预设使用独立发射体样式，仅作用于 Motion Emitter。
    const bool sphere_emitter_visible =
        emitter_visible && trail_emitter_mesh_ &&
        (active_source_type_ != TrailSourceType::MotionEmitter ||
         active_emitter_style_ == TrailEmitterStyle::Energy ||
         active_emitter_style_ == TrailEmitterStyle::Stardust);
    if (sphere_emitter_visible) {
        GLint previous_vao = 0;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previous_vao);
        Eigen::Matrix4f model = Eigen::Matrix4f::Identity();
        model.block<3, 1>(0, 3) = emitter_position;
        phong_shader->use();
        phong_shader->set_uniform("model", model);
        phong_shader->set_uniform("view_projection", view_projection);
        phong_shader->set_uniform("normal_transform", model);
        phong_shader->set_uniform("camera_position", scene.main_camera.position);
        Eigen::Vector3f ambient(0.35f, 0.80f, 1.0f);
        Eigen::Vector3f diffuse(0.25f, 0.60f, 0.75f);
        Eigen::Vector3f specular(0.65f, 0.90f, 1.0f);
        if (active_source_type_ == TrailSourceType::MotionEmitter) {
            if (active_emitter_style_ == TrailEmitterStyle::Stardust) {
                ambient = Eigen::Vector3f(0.74f, 0.92f, 0.93f);
                diffuse = Eigen::Vector3f(0.55f, 0.78f, 0.82f);
                specular = Eigen::Vector3f(1.0f, 0.98f, 0.90f);
            }
        } else if (active_particle_type_ == TrailParticleType::StarGlow) {
            if (debug_options.trail_rendering.stardust_blend > 0.01f) {
                ambient = Eigen::Vector3f(0.74f, 0.92f, 0.93f);
                diffuse = Eigen::Vector3f(0.55f, 0.78f, 0.82f);
                specular = Eigen::Vector3f(1.0f, 0.98f, 0.90f);
            } else {
                ambient = Eigen::Vector3f(1.0f, 0.75f, 0.24f);
                diffuse = Eigen::Vector3f(0.91f, 0.53f, 0.10f);
                specular = Eigen::Vector3f(1.0f, 0.91f, 0.60f);
            }
        } else if (active_particle_type_ == TrailParticleType::Cube) {
            if (debug_options.trail_rendering.cube_material > 0.01f) {
                ambient = Eigen::Vector3f(0.22f, 0.58f, 0.72f);
                diffuse = Eigen::Vector3f(0.12f, 0.36f, 0.58f);
                specular = Eigen::Vector3f(0.62f, 0.94f, 1.0f);
            } else {
                ambient = Eigen::Vector3f(0.59f, 0.62f, 0.67f);
                diffuse = Eigen::Vector3f(0.54f, 0.57f, 0.62f);
                specular = Eigen::Vector3f(0.90f, 0.92f, 0.96f);
            }
        } else if (debug_options.trail_visual_style == TrailVisualStyle::Natural) {
            ambient = Eigen::Vector3f(0.72f, 0.75f, 0.79f);
            diffuse = Eigen::Vector3f(0.65f, 0.68f, 0.72f);
            specular = Eigen::Vector3f(0.91f, 0.93f, 0.96f);
        } else if (debug_options.trail_visual_style == TrailVisualStyle::Fire) {
            ambient = Eigen::Vector3f(1.0f, 0.45f, 0.08f);
            diffuse = Eigen::Vector3f(0.90f, 0.25f, 0.03f);
            specular = Eigen::Vector3f(1.0f, 0.82f, 0.30f);
        }
        phong_shader->set_uniform("material.ambient", ambient);
        phong_shader->set_uniform("material.diffuse", diffuse);
        phong_shader->set_uniform("material.specular", specular);
        phong_shader->set_uniform("material.shininess", 20.0f);
        trail_emitter_mesh_->VAO.bind();
        trail_emitter_mesh_->triangles.bind();
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(trail_emitter_mesh_->triangles.data.size()),
                       GL_UNSIGNED_INT, (void*)0);
        trail_emitter_mesh_->triangles.release();
        trail_emitter_mesh_->VAO.release();
        glBindVertexArray(static_cast<GLuint>(previous_vao));
        primitive_shader->use();
    }
    const Eigen::Vector3f camera_right = view.block<1, 3>(0, 0).transpose();
    const Eigen::Vector3f camera_up = view.block<1, 3>(1, 0).transpose();
    const double simulation_time = trail_clock_.simulation_time();
    // Shader 时间始终由固定步进时钟减去当前循环起点得到，切换 Auto Replay 不跳变。
    trail_renderer->set_simulation_time(std::max(0.0, simulation_time - trail_shader_epoch_));
    trail_renderer->set_visual_style(debug_options.trail_visual_style);
    trail_renderer->set_particle_representation(debug_options.particle_representation);
    if (debug_options.trail_show_ribbon &&
        (debug_options.trail_display == TrailDisplayMode::RibbonOnly || debug_options.trail_display == TrailDisplayMode::Combined)) {
        trail_renderer->render_ribbon(trail_ribbon_.get_mesh_data(), view_projection, debug_options.trail_rendering);
    }
    if (debug_options.trail_show_particles &&
        (debug_options.trail_display == TrailDisplayMode::ParticleOnly || debug_options.trail_display == TrailDisplayMode::Combined)) {
        switch (active_particle_type_) {
        case TrailParticleType::Billboard:
            trail_renderer->render_particles(trail_particles_.get_particles(), view_projection, camera_right, camera_up, debug_options.trail_rendering);
            break;
        case TrailParticleType::StarGlow:
            trail_renderer->render_star_circle(trail_star_circle_.get_particles(), view_projection, camera_right, camera_up, debug_options.trail_rendering);
            break;
        case TrailParticleType::Cube:
            trail_renderer->render_cubes(trail_cube_.get_particles(), view_projection,
                                          scene.main_camera.position, debug_options.trail_rendering);
            break;
        }
    }
    if (motion_emitter_visible) {
        // 展示预设的演示发射体位于拖尾之后绘制，使发射体在头部保持可见并与拖尾自然衔接。
        const float sim_time = static_cast<float>(simulation_time);
        switch (active_emitter_style_) {
        case TrailEmitterStyle::Fire: {
            trail_renderer->set_visual_style(TrailVisualStyle::Fire);
            trail_renderer->set_particle_representation(ParticleRepresentation::GlowSprite);
            const float pulse = 0.92f + 0.08f * std::sin(sim_time * 6.0f);
            std::vector<ParticleInstanceData> glow;
            glow.reserve(3);
            glow.push_back({emitter_position, 0.34f * pulse,
                            Eigen::Vector4f(1.0f, 0.72f, 0.30f, 0.55f), 0.45f});
            glow.push_back({emitter_position, 0.22f * pulse,
                            Eigen::Vector4f(1.0f, 0.85f, 0.45f, 0.95f), 0.16f});
            glow.push_back({emitter_position, 0.12f,
                            Eigen::Vector4f(1.0f, 0.95f, 0.75f, 1.0f), 0.04f});
            trail_renderer->render_particles(glow, view_projection, camera_right, camera_up,
                                             debug_options.trail_rendering);
            break;
        }
        case TrailEmitterStyle::Smoke: {
            // Smoke 预设默认隐藏发射体；用户手动开启 Show Emitter 时显示柔和烟团而非实心球。
            trail_renderer->set_visual_style(TrailVisualStyle::Natural);
            trail_renderer->set_particle_representation(ParticleRepresentation::Billboard);
            std::vector<ParticleInstanceData> puffs;
            puffs.push_back({emitter_position, 0.32f,
                             Eigen::Vector4f(0.78f, 0.80f, 0.84f, 0.65f), 0.10f});
            puffs.push_back({emitter_position, 0.22f,
                             Eigen::Vector4f(0.88f, 0.90f, 0.93f, 0.80f), 0.05f});
            trail_renderer->render_particles(puffs, view_projection, camera_right, camera_up,
                                             debug_options.trail_rendering);
            break;
        }
        case TrailEmitterStyle::StarGlow: {
            // 暖金白色发光光点：复用 GlowSprite 径向衰减路径，不绘制五角星或球体轮廓。
            trail_renderer->set_visual_style(TrailVisualStyle::StarGlowEmitter);
            trail_renderer->set_particle_representation(ParticleRepresentation::GlowSprite);
            const float pulse = 0.96f + 0.04f * std::sin(sim_time * 2.4f);
            std::vector<ParticleInstanceData> glow_point;
            glow_point.push_back({emitter_position, 0.30f * pulse,
                                  Eigen::Vector4f(1.0f, 1.0f, 1.0f, 0.28f), 0.0f});
            glow_point.push_back({emitter_position, 0.17f * pulse,
                                  Eigen::Vector4f(1.0f, 1.0f, 1.0f, 1.0f), 0.0f});
            trail_renderer->render_particles(glow_point, view_projection, camera_right, camera_up,
                                             debug_options.trail_rendering);
            break;
        }
        case TrailEmitterStyle::Cube: {
            CubeParticleInstance cube_emitter;
            cube_emitter.position = emitter_position;
            cube_emitter.size = std::clamp(active_cube_size_max_ * 1.75f, 0.06f, 0.30f);
            cube_emitter.euler = Eigen::Vector3f(0.35f * sim_time, 0.85f * sim_time,
                                                 0.18f * sim_time);
            cube_emitter.color = Eigen::Vector4f(active_cube_color_.x(), active_cube_color_.y(),
                                                 active_cube_color_.z(), 1.0f);
            cube_emitter.normalized_age = 0.0f;
            std::vector<CubeParticleInstance> cube_emitter_list{cube_emitter};
            trail_renderer->render_cubes(cube_emitter_list, view_projection,
                                         scene.main_camera.position,
                                         debug_options.trail_rendering);
            break;
        }
        case TrailEmitterStyle::Helix: {
            // 螺旋拖尾：较小的青白色发光光点，复用 Energy GlowSprite 径向衰减路径。
            trail_renderer->set_visual_style(TrailVisualStyle::Energy);
            trail_renderer->set_particle_representation(ParticleRepresentation::GlowSprite);
            std::vector<ParticleInstanceData> glow_point;
            glow_point.push_back({emitter_position, 0.18f,
                                  Eigen::Vector4f(1.0f, 1.0f, 1.0f, 0.20f), 0.0f});
            glow_point.push_back({emitter_position, 0.10f,
                                  Eigen::Vector4f(1.0f, 1.0f, 1.0f, 0.95f), 0.0f});
            trail_renderer->render_particles(glow_point, view_projection, camera_right, camera_up,
                                             debug_options.trail_rendering);
            break;
        }
        case TrailEmitterStyle::Energy:
        case TrailEmitterStyle::Stardust:
        default:
            break;
        }
    }
    render_ribbon_debug(scene, debug_options, view_projection);
    primitive_shader->use(); // 恢复叠加指示器使用的着色器。
}

void PreviewRenderer::render_ribbon_debug(const Scene& scene, const DebugOptions& debug_options,
                                          const Eigen::Matrix4f& view_projection)
{
    (void)scene;
    if (!primitive_shader || !ribbon_debug_vao_ || !ribbon_debug_positions_)
        return;
    const bool show_wireframe = debug_options.trail_geometry_wireframe;
    const bool show_samples = debug_options.trail_geometry_sample_points;
    const bool show_centerline = debug_options.trail_geometry_centerline;
    if (!show_wireframe && !show_samples && !show_centerline)
        return;

    const RibbonMeshData& mesh = trail_ribbon_.get_mesh_data();
    std::vector<Vector3f> wire_points;
    if (show_wireframe && !mesh.indices.empty() && !mesh.positions.empty()) {
        wire_points.reserve(mesh.indices.size() * 2);
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const unsigned int i0 = mesh.indices[i];
            const unsigned int i1 = mesh.indices[i + 1];
            const unsigned int i2 = mesh.indices[i + 2];
            if (i0 >= mesh.positions.size() || i1 >= mesh.positions.size() ||
                i2 >= mesh.positions.size())
                continue;
            const Vector3f& a = mesh.positions[i0];
            const Vector3f& b = mesh.positions[i1];
            const Vector3f& c = mesh.positions[i2];
            wire_points.insert(wire_points.end(), {a, b, a, c, b, c});
        }
    }
    std::vector<Vector3f> sample_points;
    if (show_samples) sample_points = trail_ribbon_.debug_raw_samples();
    std::vector<Vector3f> centerline_points;
    if (show_centerline) centerline_points = trail_ribbon_.debug_centerline();

    RibbonDebugStateGuard guard;
    primitive_shader->use();
    primitive_shader->set_uniform("view_projection", view_projection);
    primitive_shader->set_uniform("model", I4f);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glLineWidth(1.0f);
    ribbon_debug_vao_->bind();

    const auto draw_positions = [this](const std::vector<Vector3f>& points, GLenum mode) {
        ribbon_debug_positions_->data.clear();
        ribbon_debug_positions_->data.reserve(points.size() * 3);
        for (const Vector3f& point: points)
            ribbon_debug_positions_->data.insert(
                ribbon_debug_positions_->data.end(), {point.x(), point.y(), point.z()});
        ribbon_debug_positions_->to_gpu();
        glDrawArrays(mode, 0, static_cast<GLsizei>(points.size()));
    };

    if (!wire_points.empty()) {
        primitive_shader->set_uniform("color", Vector3f(RGB_COLOR(96, 158, 170)));
        draw_positions(wire_points, GL_LINES);
    }
    if (!sample_points.empty()) {
        primitive_shader->set_uniform("color", Vector3f(RGB_COLOR(255, 200, 86)));
        glPointSize(5.0f);
        draw_positions(sample_points, GL_POINTS);
        glPointSize(1.0f);
    }
    if (centerline_points.size() >= 2) {
        std::vector<Vector3f> segments;
        segments.reserve((centerline_points.size() - 1) * 2);
        for (std::size_t i = 0; i + 1 < centerline_points.size(); ++i) {
            segments.push_back(centerline_points[i]);
            segments.push_back(centerline_points[i + 1]);
        }
        primitive_shader->set_uniform("color", Vector3f(0.95f, 0.95f, 0.95f));
        draw_positions(segments, GL_LINES);
    }
}

void PreviewRenderer::update_trail_effects(Scene& scene, WorkingMode mode,
                                           DebugOptions& options,
                                           const TrailLabSettings& lab,
                                           const MouseViewportInput& mouse_input,
                                           double frame_dt)
{
    if (mode != WorkingMode::SIMULATE) return;

    // 数据源类型或目标物体变化时清空旧轨迹与采样状态，避免旧物体/旧数据源残留。
    const std::size_t desired_object_id =
        lab.source_type == TrailSourceType::SceneObject
            ? lab.object_source.target_object_id
            : kInvalidObjectId;
    if (lab.source_type != active_source_type_ ||
        desired_object_id != active_source_object_id_) {
        const bool source_changed = lab.source_type != active_source_type_;
        active_source_type_      = lab.source_type;
        active_source_object_id_ = desired_object_id;
        if (source_changed) {
            // 切换数据源时仅对 Scene Object 启用 Trail Scale；恢复为其他数据源时还原基准尺寸。
            apply_trail_visual_configs(
                effective_object_trail_scale(active_source_type_, applied_trail_scale_)
            );
        }
        reset_trail_simulation();
    }
    object_source_.set_config(lab.object_source);
    mouse_source_.set_config(lab.mouse_cursor);

    const bool using_motion_emitter = active_source_type_ == TrailSourceType::MotionEmitter;
    const bool using_object_source  = active_source_type_ == TrailSourceType::SceneObject;
    const bool using_mouse_cursor   = active_source_type_ == TrailSourceType::MouseCursor;

    if (!using_object_source || !lab.object_source.orient_to_motion) {
        // 关闭 Orient to Motion 时仅停止朝向跟踪，不重置物体当前旋转。
        trail_orientation_.reset();
    }
    if (using_mouse_cursor) {
        // 每渲染帧更新光标有效性/相机变化/离开视口状态，即使本帧没有固定子步。
        mouse_source_.observe(scene.main_camera, mouse_input);
    }
    if (using_motion_emitter) {
        trail_motion_.set_emitting(options.trail_emitting);
    }
    if (!using_motion_emitter || !lab.auto_replay) trail_cycle_elapsed_ = 0.0;

    // MotionEmitter / Scene Object 使用场景模拟时钟；Mouse Cursor 无场景物体，
    // 在 Simulate 页始终推进拖尾时钟（静止时由数据源停止发射，旧拖尾继续淡出）。
    const bool clock_running = scene.check_during_simulation() || using_mouse_cursor;
    const int  substeps      = trail_clock_.advance(
        frame_dt, clock_running,
        [this, &scene, &lab, &options, &mouse_input, using_motion_emitter,
         using_object_source, using_mouse_cursor](float step) {
            if (using_motion_emitter) {
                const TrailUpdateContext context =
                    trail_motion_.build_context(step, scene.main_camera.position);
                // 同一运动源和固定步长，只推进当前粒子模式。
                update_selected_particle(active_particle_type_, context, trail_particles_,
                                         trail_star_circle_, trail_cube_);
                trail_ribbon_.update(context);
                if (lab.auto_replay) {
                    trail_cycle_elapsed_ += step;
                    if (trail_cycle_elapsed_ + 1e-9 >= lab.cycle_duration) {
                        trail_motion_.reset();
                        clear_particle_modes(trail_particles_, trail_star_circle_, trail_cube_);
                        trail_ribbon_.clear();
                        trail_cycle_elapsed_ = 0.0;
                        // advance() 在回调返回后才累加本次步长，所以下一时刻是新循环的起点。
                        trail_shader_epoch_ =
                            trail_clock_.simulation_time() + TrailFixedStepClock::fixed_dt;
                    }
                }
                return;
            }

            TrailUpdateContext context;
            bool               restart = false;
            if (using_object_source) {
                if (lab.object_source.orient_to_motion) {
                    Object* target = find_object_mutable(scene, lab.object_source.target_object_id);
                    if (target != nullptr) {
                        trail_orientation_.update(
                            target->rotation, target->center, step, target->velocity
                        );
                    }
                }
                context = object_source_.build_context(step, scene, scene.main_camera.position);
            } else {
                context = mouse_source_.build_context(step, scene.main_camera, mouse_input);
                restart = mouse_source_.consume_restart();
            }
            if (!options.trail_emitting) context.emitting = false;

            const bool sample_valid =
                using_object_source ? object_source_.target_valid()
                                    : (using_mouse_cursor && mouse_source_.position_valid());
            if (restart && sample_valid) {
                // 鼠标重入视口/相机变化后断开 Ribbon 历史，避免跨越画面的异常长条带；
                // 已有粒子继续按各自生命周期淡出。
                trail_ribbon_.clear();
                has_emitter_sample_position_ = false;
            }
            if (!sample_valid) {
                TrailUpdateContext inactive = context;
                inactive.emitting = false;
                update_selected_particle(active_particle_type_, inactive, trail_particles_,
                                         trail_star_circle_, trail_cube_);
                trail_ribbon_.update(inactive);
                has_emitter_sample_position_ = false;
                return;
            }

            if (context.emitting && has_emitter_sample_position_) {
                const Eigen::Vector3f delta =
                    context.emitter_position - last_emitter_sample_position_;
                const float distance = delta.norm();
                int         subdivisions = 1;
                if (std::isfinite(distance) && distance > 0.0f) {
                    const int needed =
                        static_cast<int>(std::ceil(distance / kInteractiveMaxSegment));
                    subdivisions = std::clamp(needed, 1, kInteractiveMaxSubdivisions);
                }
                if (subdivisions > 1) {
                    for (int i = 1; i <= subdivisions; ++i) {
                        TrailUpdateContext sub = context;
                        const float t =
                            static_cast<float>(i) / static_cast<float>(subdivisions);
                        sub.emitter_position = last_emitter_sample_position_ + delta * t;
                        sub.dt = step / static_cast<float>(subdivisions);
                        update_selected_particle(active_particle_type_, sub, trail_particles_,
                                                 trail_star_circle_, trail_cube_);
                        trail_ribbon_.update(sub);
                    }
                } else {
                    update_selected_particle(active_particle_type_, context, trail_particles_,
                                             trail_star_circle_, trail_cube_);
                    trail_ribbon_.update(context);
                }
            } else {
                update_selected_particle(active_particle_type_, context, trail_particles_,
                                         trail_star_circle_, trail_cube_);
                trail_ribbon_.update(context);
            }
            last_emitter_sample_position_ = context.emitter_position;
            has_emitter_sample_position_  = true;
        });

    if (substeps == 0) {
        // 暂停或不足一个固定步长时只刷新 camera-facing 网格，不推进任何模拟状态。
        TrailUpdateContext camera_context;
        camera_context.dt = 0.0f;
        if (using_motion_emitter) {
            camera_context.emitter_position = trail_motion_.current_position();
        } else if (using_object_source) {
            Eigen::Vector3f queried_position;
            camera_context.emitter_position =
                object_source_.query_emitter_position(scene, queried_position)
                    ? queried_position
                    : object_source_.current_position();
        } else {
            Eigen::Vector3f queried_position;
            camera_context.emitter_position =
                mouse_source_.query_position(scene.main_camera, mouse_input, queried_position)
                    ? queried_position
                    : mouse_source_.current_position();
        }
        camera_context.camera_position = scene.main_camera.position;
        camera_context.emitting = false;
        trail_ribbon_.update(camera_context);
    }

    const RibbonMeshData& ribbon_mesh = trail_ribbon_.get_mesh_data();
    options.trail_geometry_stats.raw_samples = trail_ribbon_.raw_sample_count();
    options.trail_geometry_stats.centerline_points = trail_ribbon_.centerline_point_count();
    options.trail_geometry_stats.vertices = ribbon_mesh.positions.size();
    options.trail_geometry_stats.triangles = ribbon_mesh.indices.size() / 3u;
}

void PreviewRenderer::reset_trail_simulation()
{
    trail_motion_.reset();
    trail_orientation_.reset();
    object_source_.clear_state();
    mouse_source_.clear_state();
    has_emitter_sample_position_ = false;
    last_emitter_sample_position_.setZero();
    clear_particle_modes(trail_particles_, trail_star_circle_, trail_cube_);
    trail_ribbon_.clear();
    trail_clock_.reset();
    trail_cycle_elapsed_ = 0.0;
    trail_shader_epoch_ = 0.0;
}

void PreviewRenderer::apply_trail_visual_configs(float scale)
{
    const TrailVisualSizeConfigs scaled = make_scaled_trail_visual_configs(
        base_visual_configs_.ribbon, base_visual_configs_.particles,
        base_visual_configs_.star_circle, base_visual_configs_.cube, scale
    );
    trail_ribbon_.set_config(scaled.ribbon);
    trail_particles_.set_config(scaled.particles);
    trail_star_circle_.set_config(scaled.star_circle);
    trail_cube_.set_config(scaled.cube);
}

void PreviewRenderer::apply_trail_lab_settings(const TrailLabSettings& lab)
{
    trail_motion_.set_config(lab.motion);
    object_source_.set_config(lab.object_source);
    mouse_source_.set_config(lab.mouse_cursor);
    base_visual_configs_ = TrailVisualSizeConfigs{
        lab.ribbon, lab.particles, lab.star_circle, lab.cube
    };
    applied_trail_scale_ = sanitize_object_trail_scale(lab.object_source.trail_scale);
    apply_trail_visual_configs(
        effective_object_trail_scale(lab.source_type, applied_trail_scale_)
    );
    active_particle_type_ = lab.particle_type;
    active_emitter_style_ = lab.emitter_style;
    active_cube_size_max_ = lab.cube.size_max;
    active_cube_color_ = lab.cube.color;
    reset_trail_simulation();
}

void PreviewRenderer::fill_drawable_mesh(const Mesh& mesh, GL::DrawableMesh& drawable_mesh)
{
    logger->trace("sync mesh \"{}\" to GPU", mesh.name);

    drawable_mesh.positions.data.resize(mesh.positions.size() * 3);
    memcpy(
        drawable_mesh.positions.data.data(), mesh.positions.data(),
        mesh.positions.size() * sizeof(Vector3f)
    );
    logger->trace(
        "{} float numbers copied as vertex positions", drawable_mesh.positions.data.size()
    );
    drawable_mesh.normals.data.resize(mesh.normals.size() * 3);
    memcpy(
        drawable_mesh.normals.data.data(), mesh.normals.data(),
        mesh.normals.size() * sizeof(Vector3f)
    );
    drawable_mesh.edges.data.resize(mesh.edges.size() * 2);
    memcpy(
        drawable_mesh.edges.data.data(), mesh.edges.data(),
        mesh.edges.size() * sizeof(array<unsigned int, 2>)
    );
    logger->trace(
        "{} unsigned int numbers copied as edge indices", drawable_mesh.edges.data.size()
    );
    drawable_mesh.triangles.data.resize(mesh.faces.size() * 3);
    memcpy(
        drawable_mesh.triangles.data.data(), mesh.faces.data(),
        mesh.faces.size() * sizeof(array<unsigned int, 3>)
    );
    logger->trace(
        "{} unsigned int numbers copied as triangle indices", drawable_mesh.triangles.data.size()
    );
    drawable_mesh.to_gpu();
}

void PreviewRenderer::fill_drawable_lineset(
    const LineSet& lineset, GL::DrawableLineSet& drawable_lineset
)
{
    logger->trace("sync line set \"{}\" to GPU", lineset.name);

    drawable_lineset.positions.data.resize(lineset.positions.size() * 3);
    memcpy(
        drawable_lineset.positions.data.data(), lineset.positions.data(),
        lineset.positions.size() * sizeof(Vector3f)
    );
    logger->trace(
        "{} float numbers copied as vertex positions", drawable_lineset.positions.data.size()
    );
    drawable_lineset.lines.data.resize(lineset.lines.size() * 2);
    memcpy(
        drawable_lineset.lines.data.data(), lineset.lines.data(),
        lineset.lines.size() * sizeof(array<unsigned int, 2>)
    );
    logger->trace(
        "{} unsigned int numbers copied as line indices", drawable_lineset.lines.data.size()
    );
    drawable_lineset.to_gpu();
}

void PreviewRenderer::update_drawable_meshes(Scene& scene)
{
    unordered_set<const Mesh*> updated_general_meshes;
    // Collect meshes from all objects in the scene.
    scene.for_each_object([this, &updated_general_meshes](Object& object) -> void {
        Mesh* mesh = &object.mesh;
        updated_general_meshes.insert(mesh);
        if (!mesh->modified)
            return;
        if (!general_meshes.contains(mesh)) [[unlikely]] {
            logger->info("create a drawable mesh for general mesh \"{}\"", mesh->name);
            general_meshes[mesh] = make_unique<GL::DrawableMesh>();
        }
        fill_drawable_mesh(*mesh, *general_meshes[mesh]);
        mesh->modified = false;
    });
    // Update/create drawable meshes for indicators(e.g. picking ray or speed vector).
    const vector<Mesh*> updated_overlay_meshes = {
        &scene.highlighted_element, &scene.light_indicator
    };
    for (Mesh* mesh: updated_overlay_meshes) {
        if (mesh->modified) {
            if (!overlay_meshes.contains(mesh)) [[unlikely]] {
                logger->info("create a drawable mesh for overlay mesh \"{}\"", mesh->name);
                overlay_meshes[mesh] = make_unique<GL::DrawableMesh>();
            }
            fill_drawable_mesh(*mesh, *overlay_meshes[mesh]);
            mesh->modified = false;
        }
    }

    vector<const Mesh*> general_meshes_to_delete;
    for (auto& [mesh, drawable_mesh]: general_meshes) {
        if (!updated_general_meshes.contains(mesh))
            general_meshes_to_delete.push_back(mesh);
    }
    for (const Mesh* mesh: general_meshes_to_delete) {
        general_meshes.erase(mesh);
        logger->info("drawable mesh corresponding to mesh \"{}\" is removed", mesh->name);
    }
}

void PreviewRenderer::update_drawable_linesets(Scene& scene)
{
    unordered_set<const LineSet*> updated_general_linesets;
    // Pre-defined line sets
    vector<LineSet*> linesets = {
        // Axes and the ground grids.
        &scene.x_axis, &scene.y_axis, &scene.z_axis, &scene.ground_grid, &scene.workspace_grid,
        // Global indicators (depth test enabled).
        &scene.picking_ray, &scene.camera_wireframe
    };
    // Global indicators (depth test disabled).
    const vector<LineSet*> overlay_indicators = {&scene.arrows, &scene.highlighted_halfedge};
    if (scene.halfedge_mesh) {
        linesets.push_back(&scene.halfedge_mesh->halfedge_arrows);
    }
    // Collect BVH visualization result (if exist) for debugging.
    auto update_lineset =
        [this](
            LineSet*                                                        lineset,
            unordered_map<const LineSet*, unique_ptr<GL::DrawableLineSet>>& lineset_map
        ) -> void {
        if (!lineset->modified)
            return;
        if (!lineset_map.contains(lineset)) [[unlikely]] {
            logger->info("create a drawable line set for line set \"{}\"", lineset->name);
            lineset_map[lineset] = make_unique<GL::DrawableLineSet>();
        }
        fill_drawable_lineset(*lineset, *lineset_map[lineset]);
        lineset->modified = false;
    };
    for (LineSet* lineset: overlay_indicators) update_lineset(lineset, overlay_linesets);
    scene.for_each_object(
        [this, &updated_general_linesets, &update_lineset](Object& object) -> void {
            LineSet* boxes = &object.BVH_boxes;
            updated_general_linesets.insert(boxes);
            update_lineset(boxes, general_linesets);
        }
    );
    for (LineSet* lineset: linesets) {
        updated_general_linesets.insert(lineset);
        update_lineset(lineset, general_linesets);
    }
    vector<const LineSet*> deleted_linesets;
    for (auto& [lineset, drawable_lineset]: general_linesets) {
        if (!updated_general_linesets.contains(lineset))
            deleted_linesets.push_back(lineset);
    }
    for (const LineSet* lineset: deleted_linesets) {
        general_linesets.erase(lineset);
        logger->info(
            "drawable line set corresponding to line set \"{}\" is removed", lineset->name
        );
    }
}

void PreviewRenderer::render_selected_object(const Scene& scene, WorkingMode mode)
{
    if (!scene.selected_object)
        return;

    const Mesh*             mesh          = &scene.selected_object->mesh;
    const GL::DrawableMesh& drawable_mesh = *general_meshes[mesh];
    primitive_shader->set_uniform("color", default_wireframe_color);
    if (mode == WorkingMode::MODEL)
        primitive_shader->set_uniform("model", I4f);
    else
        primitive_shader->set_uniform("model", scene.selected_object->model());
    drawable_mesh.VAO.bind();
    drawable_mesh.edges.bind();
    glDrawElements(
        GL_LINES, static_cast<GLsizei>(drawable_mesh.edges.data.size()), GL_UNSIGNED_INT, (void*)0
    );
    if (mode == WorkingMode::MODEL) {
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(drawable_mesh.positions.count()));
    }
}
