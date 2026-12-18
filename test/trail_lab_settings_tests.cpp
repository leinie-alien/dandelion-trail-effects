#include <catch2/catch_amalgamated.hpp>

#include "../src/render/trail_lab_settings.hpp"

TEST_CASE("Trail Lab presets restore module defaults after custom edits", "[trail-lab]")
{
    TrailLabSettings lab;
    REQUIRE(lab.preset == TrailLabPreset::IntegratedShowcase);
    CHECK(lab.motion.initial_velocity.x() == Catch::Approx(1.55f));
    CHECK(lab.ribbon.smoothing_subdivisions == 3);
    CHECK(lab.particles.gravity.y() == Catch::Approx(-0.35f));

    lab.motion.initial_velocity.x() = 7.0f;
    lab.ribbon.width_start = 0.4f;
    lab.particles.emit_rate = 5.0f;
    lab.select_preset(TrailLabPreset::ModuleDefaults);

    const MotionConfig motion_default;
    const RibbonConfig ribbon_default;
    const ParticleConfig particle_default;
    CHECK(lab.motion.initial_velocity.isApprox(motion_default.initial_velocity));
    CHECK(lab.motion.gravity.isApprox(motion_default.gravity));
    CHECK(lab.ribbon.width_start == Catch::Approx(ribbon_default.width_start));
    CHECK(lab.ribbon.smoothing_subdivisions == ribbon_default.smoothing_subdivisions);
    CHECK(lab.particles.emit_rate == Catch::Approx(particle_default.emit_rate));
    CHECK(lab.particles.gravity.isApprox(particle_default.gravity));

    lab.select_preset(TrailLabPreset::IntegratedShowcase);
    CHECK(lab.motion.initial_velocity.x() == Catch::Approx(1.55f));
    CHECK(lab.ribbon.smoothing_subdivisions == 3);
    CHECK(lab.particles.gravity.y() == Catch::Approx(-0.35f));
}

TEST_CASE("Showcase presets configure algorithm and visual state together", "[trail-lab]")
{
    TrailLabSettings lab;
    DebugOptions visual;
    CHECK_FALSE(visual.trail_viewport_showcase);
    CHECK(visual.trail_show_grid);
    CHECK(visual.trail_show_axes);
    // 视口模式（Workspace / Showcase 与 Grid / Axes 开关）独立于展示预设。
    visual.trail_viewport_showcase = true;
    visual.trail_show_grid = false;
    visual.trail_show_axes = false;
    lab.select_preset(TrailLabPreset::FireTrail, visual);
    CHECK(lab.particle_type == TrailParticleType::Billboard);
    CHECK(visual.trail_visual_style == TrailVisualStyle::Fire);
    CHECK(visual.trail_display == TrailDisplayMode::Combined);
    CHECK(lab.particles.base_color.x() == Catch::Approx(1.0f));
    CHECK(lab.auto_replay);
    CHECK(visual.trail_viewport_showcase);
    CHECK_FALSE(visual.trail_show_grid);
    CHECK_FALSE(visual.trail_show_axes);
    CHECK(lab.motion.initial_velocity.y() > lab.motion.initial_velocity.x());

    lab.select_preset(TrailLabPreset::SmokeTrail, visual);
    CHECK(lab.particle_type == TrailParticleType::Billboard);
    CHECK(visual.trail_display == TrailDisplayMode::ParticleOnly);
    CHECK(visual.trail_visual_style == TrailVisualStyle::Natural);
    CHECK(lab.particles.end_scale > 1.0f);
    CHECK(lab.particles.emit_rate >= 200.0f);
    CHECK(lab.particles.base_color.minCoeff() > 0.9f);

    lab.select_preset(TrailLabPreset::StarGlow, visual);
    CHECK(lab.particle_type == TrailParticleType::StarGlow);
    CHECK(visual.trail_display == TrailDisplayMode::ParticleOnly);
    CHECK(lab.star_circle.star_emit_rate > 0.0f);
    CHECK(visual.trail_rendering.glow_near_intensity > visual.trail_rendering.glow_far_intensity);
    CHECK(visual.trail_rendering.glow_near_intensity == Catch::Approx(0.22f));

    lab.select_preset(TrailLabPreset::Cube, visual);
    CHECK(lab.particle_type == TrailParticleType::Cube);
    CHECK(visual.trail_display == TrailDisplayMode::ParticleOnly);
    CHECK(lab.cube.size_max > lab.cube.size_min);
    CHECK(lab.cube.fade_start == Catch::Approx(0.55f));
    CHECK(visual.trail_rendering.cube_light_intensity == Catch::Approx(1.0f));
    CHECK(visual.trail_rendering.cube_material == Catch::Approx(1.0f));
    CHECK(lab.showcase_camera_position().x() > 0.0f);

    lab.select_preset(TrailLabPreset::HybridTrail, visual);
    CHECK(lab.particle_type == TrailParticleType::StarGlow);
    CHECK(lab.motion.mode == MotionMode::UniformLinear);
    CHECK(visual.trail_display == TrailDisplayMode::Combined);
    CHECK(lab.ribbon.width_start > lab.star_circle.star_size_max);
    CHECK(lab.star_circle.star_size_max <= 0.16f);
    CHECK(lab.star_circle.circle_size_max <= lab.star_circle.star_size_min * 0.25f);
    CHECK(visual.trail_rendering.stardust_blend == Catch::Approx(1.0f));
    CHECK(visual.trail_rendering.glow_near_intensity > visual.trail_rendering.glow_far_intensity);
    CHECK(lab.cycle_duration > lab.ribbon.lifetime);

    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    CHECK(visual.trail_rendering.stardust_blend == Catch::Approx(0.0f));
    lab.select_preset(TrailLabPreset::StarGlow, visual);
    CHECK(visual.trail_rendering.stardust_blend == Catch::Approx(0.0f));

    lab.select_preset(TrailLabPreset::ModuleDefaults, visual);
    CHECK_FALSE(lab.auto_replay);
    CHECK(visual.trail_viewport_showcase);
    CHECK_FALSE(visual.trail_show_grid);
    CHECK_FALSE(visual.trail_show_axes);
}

TEST_CASE("Trail source defaults to MotionEmitter and is independent of visual presets", "[trail-lab]")
{
    TrailLabSettings lab;
    DebugOptions     visual;
    CHECK(lab.source_type == TrailSourceType::MotionEmitter);
    CHECK(lab.object_source.target_object_id == kInvalidObjectId);
    CHECK(lab.object_source.local_offset.isApprox(Eigen::Vector3f::Zero()));
    CHECK(lab.object_source.enabled);
    CHECK_FALSE(lab.object_source.mouse_drag);
    CHECK(lab.mouse_cursor.enabled);

    lab.source_type                    = TrailSourceType::SceneObject;
    lab.object_source.target_object_id = 42;
    lab.object_source.local_offset     = Eigen::Vector3f(0.0f, 0.0f, -2.0f);
    lab.object_source.enabled          = false;
    lab.object_source.mouse_drag       = true;
    lab.mouse_cursor.enabled           = false;

    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    CHECK(lab.source_type == TrailSourceType::SceneObject);
    CHECK(lab.object_source.target_object_id == 42);
    CHECK(lab.object_source.local_offset.isApprox(Eigen::Vector3f(0.0f, 0.0f, -2.0f)));
    CHECK_FALSE(lab.object_source.enabled);
    CHECK(lab.object_source.mouse_drag);
    CHECK_FALSE(lab.mouse_cursor.enabled);

    lab.source_type = TrailSourceType::MouseCursor;
    lab.select_preset(TrailLabPreset::HybridTrail, visual);
    CHECK(lab.source_type == TrailSourceType::MouseCursor);
    CHECK_FALSE(lab.mouse_cursor.enabled);

    // Mouse Cursor 模式可独立切换显示模式与渲染预设，不覆盖鼠标数据源配置。
    visual.trail_display = TrailDisplayMode::RibbonOnly;
    CHECK(lab.source_type == TrailSourceType::MouseCursor);
    CHECK_FALSE(lab.mouse_cursor.enabled);
    visual.trail_display = TrailDisplayMode::ParticleOnly;
    CHECK(lab.source_type == TrailSourceType::MouseCursor);
    visual.trail_display = TrailDisplayMode::Combined;
    CHECK(lab.source_type == TrailSourceType::MouseCursor);
    CHECK_FALSE(lab.mouse_cursor.enabled);
}
