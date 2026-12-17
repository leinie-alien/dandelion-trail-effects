#pragma once

#include "../trail/motion/motion_emitter.hpp"
#include "../trail/particle/particle_trail.hpp"
#include "../trail/particle/star_circle_trail.hpp"
#include "../trail/particle/cube_particle_trail.hpp"
#include "../trail/ribbon/ribbon_trail.hpp"
#include "../utils/rendering.hpp"

enum class TrailLabPreset {
    ModuleDefaults, IntegratedShowcase, EnergyTrail, FireTrail, StarGlow, Cube, HybridTrail, Custom
};
enum class TrailParticleType { Billboard, StarGlow, Cube };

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
    TrailLabPreset preset = TrailLabPreset::IntegratedShowcase;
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

        if (choice == TrailLabPreset::StarGlow) {
            particle_type = TrailParticleType::StarGlow;
            star_circle.star_emit_rate = 12.0f;
            star_circle.circle_emit_rate = 24.0f;
            star_circle.star_lifetime = 2.0f;
            star_circle.circle_lifetime = 1.65f;
            star_circle.star_size_min = 0.26f;
            star_circle.star_size_max = 0.48f;
            star_circle.circle_size_min = 0.09f;
            star_circle.circle_size_max = 0.15f;
            star_circle.circle_alpha_min = 0.55f;
            star_circle.circle_alpha_max = 0.95f;
            star_circle.initial_speed = 0.42f;
            star_circle.speed_spread = 0.68f;
            star_circle.gravity = Eigen::Vector3f(0.0f, 0.12f, 0.0f);
            ribbon.width_start = 0.075f;
            ribbon.opacity = 0.65f;
        } else if (choice == TrailLabPreset::Cube) {
            particle_type = TrailParticleType::Cube;
            cube.emit_rate = 64.0f;
            cube.lifetime = 2.0f;
            cube.size_min = 0.10f;
            cube.size_max = 0.27f;
            cube.initial_speed = 0.25f;
            cube.speed_spread = 0.55f;
            cube.gravity = Eigen::Vector3f(0.0f, -0.65f, 0.0f);
            ribbon.width_start = 0.07f;
            ribbon.opacity = 0.58f;
        } else if (choice == TrailLabPreset::FireTrail) {
            particles.emit_rate = 105.0f;
            particles.size0 = 0.055f;
            particles.lifetime = 1.35f;
            particles.base_color = Eigen::Vector3f(1.0f, 0.44f, 0.12f);
            particles.gravity = Eigen::Vector3f(0.0f, 0.42f, 0.0f);
            particles.speed_spread = 0.14f;
            ribbon.width_start = 0.32f;
            ribbon.head_color = Eigen::Vector3f(1.0f, 0.88f, 0.28f);
            ribbon.tail_color = Eigen::Vector3f(0.85f, 0.11f, 0.015f);
        } else if (choice == TrailLabPreset::HybridTrail) {
            particles.emit_rate = 95.0f;
            particles.lifetime = 1.65f;
            particles.size0 = 0.055f;
            particles.speed_spread = 0.22f;
            ribbon.width_start = 0.24f;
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
        options.trail_show_emitter = true;
        options.trail_emitting = true;
        options.trail_hide_helpers = choice != TrailLabPreset::ModuleDefaults;
        options.trail_rendering = TrailRenderingParameters{};
        auto& render = options.trail_rendering;
        if (choice == TrailLabPreset::StarGlow) {
            options.trail_display = TrailDisplayMode::ParticleOnly;
            render.glow_near_intensity = 0.10f;
            render.glow_far_intensity = 0.025f;
        } else if (choice == TrailLabPreset::Cube) {
            options.trail_display = TrailDisplayMode::ParticleOnly;
            render.cube_light_intensity = 1.0f;
        } else if (choice == TrailLabPreset::FireTrail) {
            render.ribbon_flow_speed = 0.35f;
            render.ribbon_opacity = 0.92f;
            render.particle_opacity = 0.82f;
        } else if (choice == TrailLabPreset::HybridTrail) {
            render.ribbon_opacity = 0.78f;
            render.particle_size_scale = 1.15f;
            render.particle_opacity = 0.82f;
        } else {
            render.ribbon_flow_speed = 0.28f;
            render.ribbon_opacity = 0.94f;
        }
    }

    TrailLabSettings() { select_preset(TrailLabPreset::IntegratedShowcase); }
};
