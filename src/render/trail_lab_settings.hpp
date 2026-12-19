#pragma once

#include "../trail/motion/motion_emitter.hpp"
#include "../trail/particle/particle_trail.hpp"
#include "../trail/particle/star_circle_trail.hpp"
#include "../trail/particle/cube_particle_trail.hpp"
#include "../trail/ribbon/ribbon_trail.hpp"
#include "../trail/source/object_trail_source.hpp"
#include "../trail/source/mouse_trail_source.hpp"
#include "../utils/rendering.hpp"

enum class TrailLabPreset {
    ModuleDefaults, IntegratedShowcase, EnergyTrail, FireTrail, SmokeTrail, StarGlow, Cube, HybridTrail,
    SilkRibbon, HelixTrail, Custom
};
enum class TrailParticleType { Billboard, StarGlow, Cube };
/*! \~chinese 展示预设各自的演示发射体样式（仅用于 Motion Emitter 演示模型）。 */
enum class TrailEmitterStyle { Energy, Fire, Smoke, StarGlow, Cube, Stardust, Helix };

inline void update_selected_particle(TrailParticleType type, const TrailUpdateContext& context,
                                     ParticleTrail& billboard, StarCircleTrail& star, CubeParticleTrail& cube)
{
    switch (type) {
    case TrailParticleType::Billboard: billboard.update(context); break;
    case TrailParticleType::StarGlow: star.update(context); break;
    case TrailParticleType::Cube: cube.update(context); break;
    }
}

inline void clear_particle_modes(ParticleTrail& billboard, StarCircleTrail& star, CubeParticleTrail& cube)
{
    billboard.clear();
    star.clear();
    cube.clear();
}

/*! \~chinese 需要随 Scene Object 的 Trail Scale 缩放的拖尾视觉尺寸配置。 */
struct TrailVisualSizeConfigs
{
    RibbonConfig ribbon;
    ParticleConfig particles;
    StarCircleConfig star_circle;
    CubeTrailConfig cube;
};

/*! \~chinese 仅 Scene Object 数据源应用 Trail Scale；Motion Emitter / Mouse Cursor 恒为 1.0。 */
inline float effective_object_trail_scale(TrailSourceType source, float trail_scale)
{
    return source == TrailSourceType::SceneObject ? sanitize_object_trail_scale(trail_scale) : 1.0f;
}

/*!
 * \~chinese
 * \brief 从输入基准配置生成按 Trail Scale 缩放后的副本。
 *
 * 始终基于传入的基准配置重新计算，不修改输入，避免多次 Apply & Restart 累积放大；
 * 仅缩放 Ribbon Width Start/End、Billboard size0、Star & Glow 星星/圆点尺寸与 Cube 碎片尺寸。
 */
inline TrailVisualSizeConfigs make_scaled_trail_visual_configs(
    const RibbonConfig& ribbon, const ParticleConfig& particles,
    const StarCircleConfig& star_circle, const CubeTrailConfig& cube, float scale)
{
    const float s = sanitize_object_trail_scale(scale);
    TrailVisualSizeConfigs out;
    out.ribbon = ribbon;
    out.ribbon.width_start *= s;
    out.ribbon.width_end *= s;
    out.particles = particles;
    out.particles.size0 *= s;
    out.star_circle = star_circle;
    out.star_circle.star_size_min *= s;
    out.star_circle.star_size_max *= s;
    out.star_circle.circle_size_min *= s;
    out.star_circle.circle_size_max *= s;
    out.cube = cube;
    out.cube.size_min *= s;
    out.cube.size_max *= s;
    return out;
}

// GUI draft: algorithm configuration changes only when Apply & Restart is requested.
struct TrailLabSettings
{
    MotionConfig motion;
    RibbonConfig ribbon;
    ParticleConfig particles;
    StarCircleConfig star_circle;
    CubeTrailConfig cube;
    TrailParticleType particle_type = TrailParticleType::Billboard;
    TrailParticleType applied_particle_type = TrailParticleType::Billboard;
    /*! \~chinese 拖尾数据源：默认沿用原有 MotionEmitter，可切换为任意场景物体。 */
    TrailSourceType source_type = TrailSourceType::MotionEmitter;
    ObjectTrailSourceConfig object_source;
    MouseCursorConfig mouse_cursor;
    TrailLabPreset preset = TrailLabPreset::IntegratedShowcase;
    /*! \~chinese 当前发射体样式：预设切换时更新；自定义参数变为 Custom 时保留。 */
    TrailEmitterStyle emitter_style = TrailEmitterStyle::Energy;
    bool auto_replay = false;
    float cycle_duration = 3.0f;
    bool apply_requested = false;
    bool restart_requested = false;

    void select_preset(TrailLabPreset choice)
    {
        preset = choice;
        if (choice == TrailLabPreset::Custom) return;
        motion = MotionConfig{};
        ribbon = RibbonConfig{};
        particles = ParticleConfig{};
        star_circle = StarCircleConfig{};
        cube = CubeTrailConfig{};
        particle_type = TrailParticleType::Billboard;
        switch (choice) {
        case TrailLabPreset::EnergyTrail: emitter_style = TrailEmitterStyle::Energy; break;
        case TrailLabPreset::FireTrail: emitter_style = TrailEmitterStyle::Fire; break;
        case TrailLabPreset::SmokeTrail: emitter_style = TrailEmitterStyle::Smoke; break;
        case TrailLabPreset::StarGlow: emitter_style = TrailEmitterStyle::StarGlow; break;
        case TrailLabPreset::Cube: emitter_style = TrailEmitterStyle::Cube; break;
        case TrailLabPreset::HybridTrail: emitter_style = TrailEmitterStyle::Stardust; break;
        case TrailLabPreset::SilkRibbon: emitter_style = TrailEmitterStyle::Energy; break;
        case TrailLabPreset::HelixTrail: emitter_style = TrailEmitterStyle::Helix; break;
        default: emitter_style = TrailEmitterStyle::Energy; break;
        }
        auto_replay = choice != TrailLabPreset::ModuleDefaults;
        cycle_duration = 3.2f;
        if (choice == TrailLabPreset::ModuleDefaults) return;

        motion.mode = MotionMode::Projectile;
        motion.start_position = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
        motion.initial_velocity = Eigen::Vector3f(1.55f, 2.0f, 0.0f);
        motion.gravity = Eigen::Vector3f(0.0f, -2.5f, 0.0f);

        particles.emit_rate = 115.0f;
        particles.lifetime = 1.8f;
        particles.size0 = 0.042f;
        particles.end_scale = 0.35f;
        particles.start_alpha = 0.9f;
        particles.base_color = Eigen::Vector3f(0.35f, 0.80f, 1.0f);
        particles.initial_speed = 0.0f;
        particles.gravity = Eigen::Vector3f(0.0f, -0.35f, 0.0f);
        particles.speed_spread = 0.08f;
        particles.max_particles = 1500;

        ribbon.lifetime = 2.1f;
        ribbon.max_samples = 256;
        ribbon.sample_distance = 0.02f;
        ribbon.sample_angle = 0.12f;
        ribbon.adaptive_sampling = true;
        ribbon.width_start = 0.28f;
        ribbon.width_end = 0.0f;
        ribbon.width_curve = RibbonWidthCurve::Sine;
        ribbon.width_power = 1.0f;
        ribbon.camera_facing = true;
        ribbon.smoothing_subdivisions = 3;
        ribbon.arc_length_uv = true;
        ribbon.uv_repeat_length = 0.4f;
        ribbon.fade_time = 0.7f;
        ribbon.fade_in_time = 0.05f;
        ribbon.head_color = Eigen::Vector3f(0.35f, 0.80f, 1.0f);
        ribbon.tail_color = Eigen::Vector3f(0.15f, 0.25f, 0.95f);
        ribbon.opacity = 0.9f;

        if (choice == TrailLabPreset::SmokeTrail) {
            // 复用 B 的 ParticleTrail：近景尺寸和重力按 Dandelion 相机尺度调整。
            motion.start_position = Eigen::Vector3f(-0.55f, -0.18f, 0.0f);
            motion.initial_velocity = Eigen::Vector3f(1.22f, 1.30f, 0.0f);
            motion.gravity = Eigen::Vector3f(0.0f, -1.45f, 0.0f);
            cycle_duration = 3.3f;
            particles.emit_rate = 400.0f;
            particles.lifetime = 2.0f;
            particles.size0 = 0.17f;
            particles.end_scale = 1.55f;
            particles.start_alpha = 0.70f;
            particles.base_color = Eigen::Vector3f(0.94f, 0.95f, 0.97f);
            particles.initial_speed = 0.0f;
            particles.gravity = Eigen::Vector3f(0.0f, -0.95f, 0.0f);
            particles.speed_spread = 0.26f;
            particles.max_particles = 4000;
        } else if (choice == TrailLabPreset::StarGlow) {
            particle_type = TrailParticleType::StarGlow;
            motion.start_position = Eigen::Vector3f(-0.75f, -0.30f, 0.0f);
            motion.initial_velocity = Eigen::Vector3f(1.0f, 1.45f, 0.15f);
            motion.gravity = Eigen::Vector3f(0.0f, -1.35f, 0.0f);
            cycle_duration = 3.1f;
            star_circle.star_emit_rate = 20.0f;
            star_circle.circle_emit_rate = 36.0f;
            star_circle.star_lifetime = 2.0f;
            star_circle.circle_lifetime = 1.65f;
            star_circle.star_size_min = 0.09f;
            star_circle.star_size_max = 0.18f;
            star_circle.circle_size_min = 0.025f;
            star_circle.circle_size_max = 0.06f;
            star_circle.circle_alpha_min = 0.55f;
            star_circle.circle_alpha_max = 0.95f;
            star_circle.initial_speed = 0.42f;
            star_circle.speed_spread = 0.68f;
            star_circle.gravity = Eigen::Vector3f(0.0f, 0.12f, 0.0f);
            ribbon.width_start = 0.075f;
            ribbon.opacity = 0.65f;
        } else if (choice == TrailLabPreset::Cube) {
            particle_type = TrailParticleType::Cube;
            motion.start_position = Eigen::Vector3f(-0.75f, -0.12f, 0.15f);
            motion.initial_velocity = Eigen::Vector3f(1.20f, 1.15f, -0.48f);
            motion.gravity = Eigen::Vector3f(0.0f, -1.15f, 0.0f);
            cycle_duration = 2.8f;
            cube.emit_rate = 90.0f;
            cube.lifetime = 1.4f;
            cube.size_min = 0.035f;
            cube.size_max = 0.10f;
            cube.initial_speed = 0.10f;
            cube.speed_spread = 0.22f;
            cube.gravity = Eigen::Vector3f(0.0f, -0.20f, 0.0f);
            cube.fade_start = 0.40f;
            ribbon.width_start = 0.07f;
            ribbon.opacity = 0.58f;
        } else if (choice == TrailLabPreset::FireTrail) {
            motion.start_position = Eigen::Vector3f(-0.30f, -0.50f, 0.0f);
            motion.initial_velocity = Eigen::Vector3f(0.62f, 2.35f, 0.0f);
            motion.gravity = Eigen::Vector3f(0.0f, -1.35f, 0.0f);
            cycle_duration = 3.3f;
            particles.emit_rate = 78.0f;
            particles.size0 = 0.047f;
            particles.lifetime = 1.45f;
            particles.base_color = Eigen::Vector3f(1.0f, 0.44f, 0.12f);
            particles.initial_speed = 0.18f;
            particles.gravity = Eigen::Vector3f(0.0f, 0.60f, 0.0f);
            particles.speed_spread = 0.38f;
            ribbon.width_start = 0.24f;
            ribbon.head_color = Eigen::Vector3f(1.0f, 0.88f, 0.28f);
            ribbon.tail_color = Eigen::Vector3f(0.85f, 0.11f, 0.015f);
        } else if (choice == TrailLabPreset::HybridTrail) {
            particle_type = TrailParticleType::StarGlow;
            motion.mode = MotionMode::UniformLinear;
            motion.start_position = Eigen::Vector3f(-1.12f, -0.34f, 0.0f);
            motion.initial_velocity = Eigen::Vector3f(1.08f, 0.36f, -0.16f);
            motion.gravity = Eigen::Vector3f::Zero();
            cycle_duration = 3.4f;
            ribbon.lifetime = 2.65f;
            ribbon.width_start = 0.20f;
            ribbon.head_color = Eigen::Vector3f(0.30f, 0.82f, 1.0f);
            ribbon.tail_color = Eigen::Vector3f(0.08f, 0.42f, 0.92f);
            star_circle.star_emit_rate = 16.0f;
            star_circle.circle_emit_rate = 32.0f;
            star_circle.star_lifetime = 1.5f;
            star_circle.circle_lifetime = 1.1f;
            star_circle.star_size_min = 0.10f;
            star_circle.star_size_max = 0.15f;
            star_circle.star_color = Eigen::Vector3f(1.0f, 0.95f, 0.80f);
            star_circle.circle_size_min = 0.016f;
            star_circle.circle_size_max = 0.0245f;
            star_circle.circle_alpha_min = 0.45f;
            star_circle.circle_alpha_max = 0.95f;
            star_circle.circle_color = Eigen::Vector3f(0.84f, 0.97f, 1.0f);
            star_circle.initial_speed = 0.06f;
            star_circle.speed_spread = 0.20f;
            star_circle.gravity = Eigen::Vector3f(0.0f, 0.03f, 0.0f);
        } else if (choice == TrailLabPreset::SilkRibbon) {
            // 纯 Ribbon 展示：三维固定 Up 的波浪丝带，不叠加粒子与发光特效。
            particle_type = TrailParticleType::Billboard;
            motion.mode = MotionMode::Wave;
            motion.start_position = Eigen::Vector3f(0.0f, 0.25f, 0.0f);
            motion.wave_span = 1.25f;
            motion.wave_amplitude = 0.55f;
            motion.wave_depth = 0.35f;
            motion.wave_frequency = 1.5f;
            cycle_duration = 4.2f;
            ribbon.lifetime = 3.9f;
            ribbon.max_samples = 512;
            ribbon.sample_distance = 0.035f;
            ribbon.sample_angle = 0.10f;
            ribbon.adaptive_sampling = true;
            ribbon.width_start = 0.30f;
            ribbon.width_end = 0.04f;
            ribbon.width_curve = RibbonWidthCurve::Linear;
            ribbon.width_power = 1.0f;
            ribbon.camera_facing = false;
            ribbon.up = Eigen::Vector3f(0.0f, 1.0f, 0.0f);
            ribbon.smoothing_subdivisions = 3;
            ribbon.arc_length_uv = true;
            ribbon.uv_repeat_length = 0.9f;
            ribbon.fade_time = 0.9f;
            ribbon.fade_in_time = 0.05f;
            ribbon.head_color = Eigen::Vector3f(0.76f, 0.66f, 0.93f);
            ribbon.tail_color = Eigen::Vector3f(0.40f, 0.72f, 0.90f);
            ribbon.opacity = 0.88f;
        } else if (choice == TrailLabPreset::HelixTrail) {
            // 纯 Ribbon 展示：持续移动发射点的三维螺旋能量条带。
            particle_type = TrailParticleType::Billboard;
            motion.mode = MotionMode::Helix;
            motion.start_position = Eigen::Vector3f(-0.10f, -1.05f, 0.0f);
            motion.helix_radius = 0.62f;
            motion.helix_angular_speed = 3.5f;
            motion.helix_axial_speed = 0.42f;
            cycle_duration = 4.4f;
            ribbon.lifetime = 4.1f;
            ribbon.max_samples = 640;
            ribbon.sample_distance = 0.025f;
            ribbon.sample_angle = 0.10f;
            ribbon.adaptive_sampling = true;
            ribbon.width_start = 0.13f;
            ribbon.width_end = 0.0f;
            ribbon.width_curve = RibbonWidthCurve::Sine;
            ribbon.width_power = 1.0f;
            ribbon.camera_facing = true;
            ribbon.up = Eigen::Vector3f(0.0f, 1.0f, 0.0f);
            ribbon.smoothing_subdivisions = 3;
            ribbon.arc_length_uv = true;
            ribbon.uv_repeat_length = 0.6f;
            ribbon.fade_time = 0.8f;
            ribbon.fade_in_time = 0.0f;
            ribbon.head_color = Eigen::Vector3f(0.32f, 0.86f, 1.0f);
            ribbon.tail_color = Eigen::Vector3f(0.40f, 0.30f, 0.92f);
            ribbon.opacity = 0.92f;
        } else if (choice == TrailLabPreset::EnergyTrail) {
            // 基础宽度 0.28 仍供 Smoke / Integrated Showcase 等路径沿用，仅 Energy 收细。
            ribbon.width_start = 0.16f;
        }
    }

    // 一套预设同时写入算法草稿和实时渲染状态；算法由 Apply & Restart 提交。
    void select_preset(TrailLabPreset choice, DebugOptions& options)
    {
        select_preset(choice);
        if (choice == TrailLabPreset::Custom) return;
        options.trail_display = TrailDisplayMode::Combined;
        options.trail_visual_style = choice == TrailLabPreset::FireTrail ? TrailVisualStyle::Fire : TrailVisualStyle::Energy;
        options.particle_representation = ParticleRepresentation::Billboard;
        options.trail_show_ribbon = true;
        options.trail_show_particles = true;
        options.trail_show_emitter =
            choice != TrailLabPreset::SmokeTrail && choice != TrailLabPreset::SilkRibbon;
        options.trail_emitting = true;
        // 视口 Workspace / Showcase、网格与坐标轴开关独立于展示预设，预设切换不覆盖。
        options.trail_rendering = TrailRenderingParameters{};
        auto& render = options.trail_rendering;
        if (choice == TrailLabPreset::SmokeTrail) {
            options.trail_display = TrailDisplayMode::ParticleOnly;
            options.trail_visual_style = TrailVisualStyle::Natural;
            render.particle_opacity = 0.66f;
            render.smoke_detail = 1.0f;
        } else if (choice == TrailLabPreset::StarGlow) {
            options.trail_display = TrailDisplayMode::ParticleOnly;
            render.glow_near_intensity = 0.12f;
            render.glow_far_intensity = 0.025f;
        } else if (choice == TrailLabPreset::Cube) {
            options.trail_display = TrailDisplayMode::ParticleOnly;
            render.cube_light_intensity = 1.0f;
            render.cube_material = 1.0f;
        } else if (choice == TrailLabPreset::FireTrail) {
            render.ribbon_flow_speed = 0.42f;
            render.ribbon_opacity = 0.92f;
            render.particle_opacity = 0.90f;
        } else if (choice == TrailLabPreset::HybridTrail) {
            render.ribbon_opacity = 0.96f;
            render.ribbon_flow_speed = 0.24f;
            render.particle_opacity = 0.88f;
            render.glow_near_intensity = 0.15f;
            render.glow_far_intensity = 0.028f;
            render.stardust_blend = 1.0f;
        } else if (choice == TrailLabPreset::SilkRibbon) {
            options.trail_display = TrailDisplayMode::RibbonOnly;
            options.trail_visual_style = TrailVisualStyle::Silk;
            options.trail_show_particles = false;
            render.ribbon_opacity = 0.96f;
            render.ribbon_flow_speed = 0.08f;
        } else if (choice == TrailLabPreset::HelixTrail) {
            options.trail_display = TrailDisplayMode::RibbonOnly;
            options.trail_visual_style = TrailVisualStyle::Energy;
            render.ribbon_opacity = 0.94f;
            render.ribbon_flow_speed = 0.20f;
        } else {
            render.ribbon_flow_speed = 0.28f;
            render.ribbon_opacity = 0.94f;
        }
    }

    Eigen::Vector3f showcase_camera_position() const
    {
        if (preset == TrailLabPreset::SmokeTrail) return Eigen::Vector3f(0.0f, 1.45f, 7.8f);
        if (preset == TrailLabPreset::Cube) return Eigen::Vector3f(1.25f, 1.75f, 7.6f);
        if (preset == TrailLabPreset::HybridTrail) return Eigen::Vector3f(-0.45f, 1.55f, 6.4f);
        if (preset == TrailLabPreset::SilkRibbon) return Eigen::Vector3f(-1.30f, 4.0f, 5.8f);
        if (preset == TrailLabPreset::HelixTrail) return Eigen::Vector3f(0.75f, 0.75f, 5.12f);
        return Eigen::Vector3f(0.0f, 1.35f, 7.8f);
    }

    Eigen::Vector3f showcase_camera_target() const
    {
        if (preset == TrailLabPreset::SmokeTrail) return Eigen::Vector3f(0.0f, 0.15f, 0.0f);
        if (preset == TrailLabPreset::Cube) return Eigen::Vector3f(-0.15f, 0.25f, 0.0f);
        if (preset == TrailLabPreset::HybridTrail) return Eigen::Vector3f(-0.95f, 0.20f, 0.0f);
        if (preset == TrailLabPreset::SilkRibbon) return Eigen::Vector3f(-1.30f, 0.15f, -0.35f);
        if (preset == TrailLabPreset::HelixTrail) return Eigen::Vector3f(-0.95f, -0.12f, 0.32f);
        return Eigen::Vector3f(0.0f, 0.5f, 0.0f);
    }

    TrailLabSettings() { select_preset(TrailLabPreset::IntegratedShowcase); }
};
