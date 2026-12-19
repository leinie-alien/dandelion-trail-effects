#pragma once

#include <cstddef>
#include <unordered_map>
#include <memory>

#include <spdlog/spdlog.h>

#include "../utils/rendering.hpp"
#include "../geometry/mesh.hpp"
#include "../scene/scene.h"
#include "../platform/gl.hpp"
#include "../platform/shader.hpp"
#include "../trail/effects/trail_renderer.hpp"
#include "../trail/effects/trail_fixed_step_clock.hpp"
#include "trail_lab_settings.hpp"
#include "../trail/motion/motion_emitter.hpp"
#include "../trail/particle/particle_trail.hpp"
#include "../trail/ribbon/ribbon_trail.hpp"
#include "../trail/source/object_trail_source.hpp"
#include "../trail/source/object_motion_orientation.hpp"
#include "../trail/source/mouse_trail_source.hpp"

/*!
 * \file render/preview_renderer.h
 * \ingroup rendering
 * \~chinese
 * \brief 用于实时预览的渲染器。
 */

/*!
 * \~chinese
 * \brief 用于实时预览的渲染器。
 *
 * `PreviewRenderer` 在形式上与离线渲染器相似，但并不受 `RenderEngine` 的管理。
 */
class PreviewRenderer
{
public:

    /*!
     * \~chinese
     * 构造渲染器。因为 OpenGL shader 需要在 context 初始化之后再编译，
     * 所以 shader 相关的初始化操作需要单独调用 `compile_shaders` 方法。
     */
    PreviewRenderer();
    /*! \~chinese 加载并编译编译 OpenGL shader 。 */
    void compile_shaders();
    /*! \~chinese 删除 OpenGL shader 。 */
    void delete_shaders();
    /*! \~chinese 释放所有使用了 OpenGL VAO/VBO/EBO 的可渲染对象。 */
    void delete_drawable_resources();
    /*!
     * \~chinese
     * \brief 渲染一帧的画面。
     *
     * 该方法会按需更新 GPU 数据、发起所有的 draw call ，但不会交换 back buffer 与
     * front buffer ，因此不会直接引发画面更新。
     * \param scene 渲染的场景
     * \param mode 当前的工作模式，这决定了场景的渲染方式。
     * \param debug_options 当前的调试选项，这决定了用于调试的特殊图元是否被渲染。
     */
    void render(Scene& scene, WorkingMode mode, const DebugOptions& debug_options);
    /*! \~chinese 将拖尾的模拟时间归零，对应模拟 Reset。 */
    void reset_trail_simulation();
    void update_trail_effects(Scene& scene, WorkingMode mode, DebugOptions& options,
                              const TrailLabSettings& lab, const MouseViewportInput& mouse_input,
                              double frame_dt);
    void apply_trail_lab_settings(const TrailLabSettings& lab);

private:

    /*! \~chinese 以给定倍率把当前基准视觉配置应用到 Ribbon 与各粒子拖尾（仅缩放尺寸相关字段）。 */
    void apply_trail_visual_configs(float scale);
    /*!
     * \~chinese
     * 将 `Mesh` 对象中的几何数据同步到 `GL::DrawableMesh` 中，并将数据传输到显存。
     * 该方法不会重置 `mesh` 的 `modified` 脏标记。
     * \param mesh 数据源 Mesh
     * \param drawable_mesh 要填充并传输到显存的渲染 Mesh
     */
    void fill_drawable_mesh(const Mesh& mesh, GL::DrawableMesh& drawable_mesh);
    /*!
     * \~chinese
     * 将 `LineSet` 对象中的几何数据同步到 `GL::DrawableLineSet` 中，并将数据传输到显存。
     * 该方法不会重置 `lineset` 的 `modified` 脏标记。
     * \param lineset 数据源线条集
     * \param drawable_lineset 要填充并传输到显存的渲染线条集
     */
    void fill_drawable_lineset(const LineSet& lineset, GL::DrawableLineSet& drawable_lineset);
    /*! \~chinese 将场景中所有的 `Mesh` 几何数据同步到 `GL::DrawableMesh` 。 */
    void update_drawable_meshes(Scene& scene);
    /*! \~chinese 将场景中所有的 `LineSet` 几何数据同步到 `GL::DrawableLineSet` 。 */
    void update_drawable_linesets(Scene& scene);
    /*!
     * \~chinese
     * 有物体被选中时，渲染这个物体的线框作为标记。
     */
    void render_selected_object(const Scene& scene, WorkingMode mode);
    void render_trail_effects(Scene& scene, WorkingMode mode, const DebugOptions& debug_options);
    void render_ribbon_debug(const Scene& scene, const DebugOptions& debug_options,
                             const Eigen::Matrix4f& view_projection);

    std::unique_ptr<TrailRenderer> trail_renderer;
    std::unique_ptr<GL::DrawableMesh> trail_emitter_mesh_;
    std::unique_ptr<GL::VertexArrayObject> ribbon_debug_vao_;
    std::unique_ptr<GL::ArrayBuffer<float, 3>> ribbon_debug_positions_;
    MotionEmitter trail_motion_;
    ObjectTrailSource object_source_;
    MouseTrailSource mouse_source_;
    object_motion_orientation::YawFollowState trail_orientation_;
    bool has_emitter_sample_position_ = false;
    Eigen::Vector3f last_emitter_sample_position_ = Eigen::Vector3f::Zero();
    TrailSourceType active_source_type_ = TrailSourceType::MotionEmitter;
    std::size_t active_source_object_id_ = kInvalidObjectId;
    ParticleTrail trail_particles_;
    StarCircleTrail trail_star_circle_;
    CubeParticleTrail trail_cube_;
    TrailParticleType active_particle_type_ = TrailParticleType::Billboard;
    TrailEmitterStyle active_emitter_style_ = TrailEmitterStyle::Energy;
    float active_cube_size_max_ = 0.10f;
    Eigen::Vector3f active_cube_color_ = Eigen::Vector3f(0.92f, 0.92f, 0.95f);
    TrailVisualSizeConfigs base_visual_configs_;
    float applied_trail_scale_ = kObjectTrailScaleDefault;
    RibbonTrail trail_ribbon_;
    TrailFixedStepClock trail_clock_;
    double trail_cycle_elapsed_ = 0.0;
    double trail_shader_epoch_ = 0.0;

    std::unique_ptr<Shader>                                                  primitive_shader;
    std::unique_ptr<Shader>                                                  phong_shader;
    std::unordered_map<const Mesh*, std::unique_ptr<GL::DrawableMesh>>       general_meshes;
    std::unordered_map<const LineSet*, std::unique_ptr<GL::DrawableLineSet>> general_linesets;
    std::unordered_map<const Mesh*, std::unique_ptr<GL::DrawableMesh>>       overlay_meshes;
    std::unordered_map<const LineSet*, std::unique_ptr<GL::DrawableLineSet>> overlay_linesets;
    std::shared_ptr<spdlog::logger>                                          logger;
};
