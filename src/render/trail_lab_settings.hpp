#pragma once

#include "../trail/motion/motion_emitter.hpp"
#include "../trail/particle/particle_trail.hpp"
#include "../trail/particle/star_circle_trail.hpp"
#include "../trail/particle/cube_particle_trail.hpp"
#include "../trail/ribbon/ribbon_trail.hpp"

enum class TrailLabPreset { ModuleDefaults, IntegratedShowcase, Custom };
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
        if (choice == TrailLabPreset::ModuleDefaults) return;

        motion.mode = MotionMode::Projectile;
        motion.start_position = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
        motion.initial_velocity = Eigen::Vector3f(2.0f, 2.4f, 0.0f);
        motion.gravity = Eigen::Vector3f(0.0f, -3.2f, 0.0f);

        particles.emit_rate = 180.0f;
        particles.lifetime = 1.3f;
        particles.size0 = 0.035f;
        particles.end_scale = 0.35f;
        particles.start_alpha = 0.9f;
        particles.base_color = Eigen::Vector3f(0.35f, 0.80f, 1.0f);
        particles.initial_speed = 0.0f;
        particles.gravity = Eigen::Vector3f(0.0f, -0.35f, 0.0f);
        particles.speed_spread = 0.08f;
        particles.max_particles = 1500;

        ribbon.lifetime = 1.5f;
        ribbon.max_samples = 256;
        ribbon.sample_distance = 0.02f;
        ribbon.sample_angle = 0.12f;
        ribbon.adaptive_sampling = true;
        ribbon.width_start = 0.11f;
        ribbon.width_end = 0.0f;
        ribbon.width_curve = RibbonWidthCurve::Sine;
        ribbon.width_power = 1.0f;
        ribbon.camera_facing = true;
        ribbon.smoothing_subdivisions = 3;
        ribbon.arc_length_uv = true;
        ribbon.uv_repeat_length = 0.4f;
        ribbon.fade_time = 0.45f;
        ribbon.fade_in_time = 0.05f;
        ribbon.head_color = Eigen::Vector3f(0.35f, 0.80f, 1.0f);
        ribbon.tail_color = Eigen::Vector3f(0.15f, 0.25f, 0.95f);
        ribbon.opacity = 0.9f;
    }

    TrailLabSettings() { select_preset(TrailLabPreset::IntegratedShowcase); }
};
