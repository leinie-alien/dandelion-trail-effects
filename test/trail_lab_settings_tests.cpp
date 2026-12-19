#include <catch2/catch_amalgamated.hpp>
#include <cmath>
#include <limits>

#include "../src/render/trail_lab_settings.hpp"
#include "../src/trail/source/object_motion_orientation.hpp"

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
    CHECK(lab.emitter_style == TrailEmitterStyle::Fire);
    CHECK(lab.ribbon.width_start == Catch::Approx(0.24f));
    CHECK(visual.trail_visual_style == TrailVisualStyle::Fire);
    CHECK(visual.trail_display == TrailDisplayMode::Combined);
    CHECK(lab.particles.base_color.x() == Catch::Approx(1.0f));
    CHECK(lab.auto_replay);
    CHECK(visual.trail_show_emitter);
    CHECK(visual.trail_viewport_showcase);
    CHECK_FALSE(visual.trail_show_grid);
    CHECK_FALSE(visual.trail_show_axes);
    CHECK(lab.motion.initial_velocity.y() > lab.motion.initial_velocity.x());

    lab.select_preset(TrailLabPreset::SmokeTrail, visual);
    CHECK(lab.particle_type == TrailParticleType::Billboard);
    CHECK(lab.emitter_style == TrailEmitterStyle::Smoke);
    CHECK(lab.ribbon.width_start == Catch::Approx(0.28f));
    CHECK(visual.trail_display == TrailDisplayMode::ParticleOnly);
    CHECK(visual.trail_visual_style == TrailVisualStyle::Natural);
    CHECK_FALSE(visual.trail_show_emitter);
    CHECK(lab.particles.end_scale > 1.0f);
    CHECK(lab.particles.emit_rate >= 200.0f);
    CHECK(lab.particles.base_color.minCoeff() > 0.9f);

    lab.select_preset(TrailLabPreset::StarGlow, visual);
    CHECK(lab.particle_type == TrailParticleType::StarGlow);
    CHECK(lab.emitter_style == TrailEmitterStyle::StarGlow);
    CHECK(lab.ribbon.width_start == Catch::Approx(0.075f));
    CHECK(visual.trail_display == TrailDisplayMode::ParticleOnly);
    CHECK(visual.trail_show_emitter);
    CHECK(lab.star_circle.star_emit_rate == Catch::Approx(20.0f));
    CHECK(lab.star_circle.circle_emit_rate == Catch::Approx(36.0f));
    CHECK(lab.star_circle.star_size_min == Catch::Approx(0.09f));
    CHECK(lab.star_circle.star_size_max == Catch::Approx(0.18f));
    CHECK(lab.star_circle.circle_size_min == Catch::Approx(0.025f));
    CHECK(lab.star_circle.circle_size_max == Catch::Approx(0.06f));
    {
        const StarCircleTrail star(lab.star_circle);
        CHECK(star.get_config().circle_size_min == Catch::Approx(0.025f));
        CHECK(star.get_config().circle_size_max == Catch::Approx(0.06f));
    }
    CHECK(visual.trail_rendering.glow_near_intensity > visual.trail_rendering.glow_far_intensity);
    CHECK(visual.trail_rendering.glow_near_intensity == Catch::Approx(0.12f));
    CHECK(visual.trail_rendering.glow_far_intensity == Catch::Approx(0.025f));

    lab.select_preset(TrailLabPreset::Cube, visual);
    CHECK(lab.particle_type == TrailParticleType::Cube);
    CHECK(lab.emitter_style == TrailEmitterStyle::Cube);
    CHECK(lab.ribbon.width_start == Catch::Approx(0.07f));
    CHECK(visual.trail_display == TrailDisplayMode::ParticleOnly);
    CHECK(lab.cube.emit_rate == Catch::Approx(90.0f));
    CHECK(lab.cube.lifetime == Catch::Approx(1.4f));
    CHECK(lab.cube.size_min == Catch::Approx(0.035f));
    CHECK(lab.cube.size_max == Catch::Approx(0.10f));
    CHECK(lab.cube.initial_speed == Catch::Approx(0.10f));
    CHECK(lab.cube.speed_spread == Catch::Approx(0.22f));
    CHECK(lab.cube.gravity.y() == Catch::Approx(-0.20f));
    CHECK(lab.cube.fade_start == Catch::Approx(0.40f));
    CHECK(visual.trail_rendering.cube_light_intensity == Catch::Approx(1.0f));
    CHECK(visual.trail_rendering.cube_material == Catch::Approx(1.0f));
    CHECK(lab.showcase_camera_position().x() > 0.0f);

    lab.select_preset(TrailLabPreset::HybridTrail, visual);
    CHECK(lab.particle_type == TrailParticleType::StarGlow);
    CHECK(lab.emitter_style == TrailEmitterStyle::Stardust);
    CHECK(lab.motion.mode == MotionMode::UniformLinear);
    CHECK(lab.ribbon.width_start == Catch::Approx(0.20f));
    CHECK(visual.trail_display == TrailDisplayMode::Combined);
    CHECK(visual.trail_show_emitter);
    CHECK(lab.ribbon.width_start > lab.star_circle.star_size_max);
    CHECK(lab.star_circle.star_size_max <= 0.16f);
    CHECK(lab.star_circle.circle_size_max <= lab.star_circle.star_size_min * 0.25f);
    CHECK(visual.trail_rendering.stardust_blend == Catch::Approx(1.0f));
    CHECK(visual.trail_rendering.glow_near_intensity > visual.trail_rendering.glow_far_intensity);
    CHECK(lab.cycle_duration > lab.ribbon.lifetime);

    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    CHECK(lab.emitter_style == TrailEmitterStyle::Energy);
    CHECK(lab.ribbon.width_start == Catch::Approx(0.16f));
    CHECK(visual.trail_show_emitter);
    CHECK(visual.trail_rendering.stardust_blend == Catch::Approx(0.0f));
    lab.select_preset(TrailLabPreset::StarGlow, visual);
    CHECK(visual.trail_rendering.stardust_blend == Catch::Approx(0.0f));

    // 自定义参数保持当前发射体样式，不突然恢复为默认小球。
    lab.select_preset(TrailLabPreset::Custom, visual);
    CHECK(lab.preset == TrailLabPreset::Custom);
    CHECK(lab.emitter_style == TrailEmitterStyle::StarGlow);

    lab.select_preset(TrailLabPreset::ModuleDefaults, visual);
    CHECK_FALSE(lab.auto_replay);
    CHECK(lab.emitter_style == TrailEmitterStyle::Energy);
    CHECK(lab.ribbon.width_start == Catch::Approx(RibbonConfig{}.width_start));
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
    CHECK(lab.object_source.trail_scale == Catch::Approx(kObjectTrailScaleDefault));
    CHECK(lab.object_source.trail_scale == Catch::Approx(2.0f));
    CHECK_FALSE(lab.object_source.orient_to_motion);
    CHECK(lab.mouse_cursor.enabled);

    lab.source_type                    = TrailSourceType::SceneObject;
    lab.object_source.target_object_id = 42;
    lab.object_source.local_offset     = Eigen::Vector3f(0.0f, 0.0f, -2.0f);
    lab.object_source.enabled          = false;
    lab.object_source.mouse_drag       = true;
    lab.object_source.orient_to_motion = true;
    lab.object_source.trail_scale      = 3.0f;
    lab.mouse_cursor.enabled           = false;

    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    CHECK(lab.source_type == TrailSourceType::SceneObject);
    CHECK(lab.object_source.target_object_id == 42);
    CHECK(lab.object_source.local_offset.isApprox(Eigen::Vector3f(0.0f, 0.0f, -2.0f)));
    CHECK_FALSE(lab.object_source.enabled);
    CHECK(lab.object_source.mouse_drag);
    CHECK(lab.object_source.orient_to_motion);
    CHECK(lab.object_source.trail_scale == Catch::Approx(3.0f));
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


TEST_CASE("Ribbon showcase presets configure Silk Ribbon and Helix Trail", "[trail-lab]")
{
    TrailLabSettings lab;
    DebugOptions visual;

    lab.select_preset(TrailLabPreset::SilkRibbon, visual);
    CHECK(lab.preset == TrailLabPreset::SilkRibbon);
    CHECK(lab.emitter_style == TrailEmitterStyle::Energy);
    CHECK(lab.motion.mode == MotionMode::Wave);
    CHECK(lab.ribbon.width_start >= 0.30f);
    CHECK(lab.ribbon.width_start <= 0.40f);
    CHECK_FALSE(lab.ribbon.camera_facing);
    CHECK(lab.ribbon.adaptive_sampling);
    CHECK(lab.ribbon.arc_length_uv);
    CHECK(lab.ribbon.smoothing_subdivisions > 0);
    CHECK(lab.ribbon.lifetime >= 3.0f);
    CHECK(lab.ribbon.lifetime <= 4.0f);
    CHECK(lab.ribbon.width_end == Catch::Approx(0.04f));
    CHECK(lab.ribbon.width_curve == RibbonWidthCurve::Linear);
    CHECK(visual.trail_display == TrailDisplayMode::RibbonOnly);
    CHECK(visual.trail_visual_style == TrailVisualStyle::Silk);
    CHECK_FALSE(visual.trail_show_emitter);
    CHECK_FALSE(visual.trail_show_particles);

    lab.select_preset(TrailLabPreset::HelixTrail, visual);
    CHECK(lab.preset == TrailLabPreset::HelixTrail);
    CHECK(lab.emitter_style == TrailEmitterStyle::Helix);
    CHECK(lab.motion.mode == MotionMode::Helix);
    CHECK(lab.ribbon.width_start >= 0.10f);
    CHECK(lab.ribbon.width_start <= 0.16f);
    CHECK(lab.ribbon.camera_facing);
    CHECK(lab.ribbon.adaptive_sampling);
    CHECK(lab.ribbon.arc_length_uv);
    CHECK(lab.ribbon.smoothing_subdivisions > 0);
    CHECK(lab.ribbon.width_curve == RibbonWidthCurve::Sine);
    CHECK(visual.trail_display == TrailDisplayMode::RibbonOnly);
    CHECK(visual.trail_visual_style == TrailVisualStyle::Energy);
    CHECK(visual.trail_show_emitter);
    const float turns = lab.ribbon.lifetime * lab.motion.helix_angular_speed /
                        (2.0f * 3.14159265358979323846f);
    CHECK(turns >= 2.0f);
    CHECK(turns <= 3.0f);

    // 预设切换不改变数据源配置，Scene Object / Mouse Cursor 仍可使用纯 Ribbon 预设。
    lab.source_type = TrailSourceType::SceneObject;
    lab.object_source.target_object_id = 7;
    lab.select_preset(TrailLabPreset::SilkRibbon, visual);
    CHECK(lab.source_type == TrailSourceType::SceneObject);
    CHECK(lab.object_source.target_object_id == 7);
    lab.source_type = TrailSourceType::MouseCursor;
    lab.select_preset(TrailLabPreset::HelixTrail, visual);
    CHECK(lab.source_type == TrailSourceType::MouseCursor);

    // 进入 Custom 后保留当前发射体样式。
    lab.select_preset(TrailLabPreset::HelixTrail, visual);
    lab.select_preset(TrailLabPreset::Custom, visual);
    CHECK(lab.emitter_style == TrailEmitterStyle::Helix);
}

TEST_CASE("Scene Object Trail Scale is clamped and scales visual sizes without accumulation", "[trail-lab]")
{
    // 默认 2.0，范围 0.25–5.0；非 Scene Object 数据源恒为 1.0，不改变现有视觉尺寸。
    CHECK(kObjectTrailScaleDefault == Catch::Approx(2.0f));
    CHECK(kObjectTrailScaleMin == Catch::Approx(0.25f));
    CHECK(kObjectTrailScaleMax == Catch::Approx(5.0f));
    CHECK(effective_object_trail_scale(TrailSourceType::SceneObject, 3.0f) == Catch::Approx(3.0f));
    CHECK(effective_object_trail_scale(TrailSourceType::MotionEmitter, 3.0f) == Catch::Approx(1.0f));
    CHECK(effective_object_trail_scale(TrailSourceType::MouseCursor, 3.0f) == Catch::Approx(1.0f));
    CHECK(effective_object_trail_scale(TrailSourceType::SceneObject, 0.01f) == Catch::Approx(kObjectTrailScaleMin));
    CHECK(effective_object_trail_scale(TrailSourceType::SceneObject, 99.0f) == Catch::Approx(kObjectTrailScaleMax));
    CHECK(
        effective_object_trail_scale(
            TrailSourceType::SceneObject, std::numeric_limits<float>::quiet_NaN()
        ) == Catch::Approx(kObjectTrailScaleDefault)
    );

    // ObjectTrailSource 配置本身也会夹取非法 Trail Scale。
    ObjectTrailSourceConfig source_config;
    source_config.trail_scale = 99.0f;
    ObjectTrailSource source_high(source_config);
    CHECK(source_high.get_config().trail_scale == Catch::Approx(kObjectTrailScaleMax));
    source_config.trail_scale = -1.0f;
    ObjectTrailSource source_low(source_config);
    CHECK(source_low.get_config().trail_scale == Catch::Approx(kObjectTrailScaleMin));

    // 切换预设保留 Trail Scale，且基础预设参数本身保持原值。
    TrailLabSettings lab;
    DebugOptions visual;
    lab.select_preset(TrailLabPreset::HybridTrail, visual);
    lab.source_type = TrailSourceType::SceneObject;
    lab.object_source.trail_scale = 3.5f;
    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    CHECK(lab.object_source.trail_scale == Catch::Approx(3.5f));
    lab.select_preset(TrailLabPreset::HybridTrail, visual);
    CHECK(lab.object_source.trail_scale == Catch::Approx(3.5f));

    const RibbonConfig base_ribbon = lab.ribbon;
    const ParticleConfig base_particles = lab.particles;
    const StarCircleConfig base_star_circle = lab.star_circle;
    const CubeTrailConfig base_cube = lab.cube;
    const TrailVisualSizeConfigs scaled = make_scaled_trail_visual_configs(
        base_ribbon, base_particles, base_star_circle, base_cube, 2.0f
    );

    // 仅尺寸相关字段按倍率缩放，其他参数保持不变。
    CHECK(scaled.ribbon.width_start == Catch::Approx(base_ribbon.width_start * 2.0f));
    CHECK(scaled.ribbon.width_end == Catch::Approx(base_ribbon.width_end * 2.0f));
    CHECK(scaled.ribbon.lifetime == Catch::Approx(base_ribbon.lifetime));
    CHECK(scaled.ribbon.opacity == Catch::Approx(base_ribbon.opacity));
    CHECK(scaled.particles.size0 == Catch::Approx(base_particles.size0 * 2.0f));
    CHECK(scaled.particles.emit_rate == Catch::Approx(base_particles.emit_rate));
    CHECK(scaled.star_circle.star_size_min == Catch::Approx(base_star_circle.star_size_min * 2.0f));
    CHECK(scaled.star_circle.star_size_max == Catch::Approx(base_star_circle.star_size_max * 2.0f));
    CHECK(scaled.star_circle.circle_size_min == Catch::Approx(base_star_circle.circle_size_min * 2.0f));
    CHECK(scaled.star_circle.circle_size_max == Catch::Approx(base_star_circle.circle_size_max * 2.0f));
    CHECK(scaled.star_circle.star_lifetime == Catch::Approx(base_star_circle.star_lifetime));
    CHECK(scaled.cube.size_min == Catch::Approx(base_cube.size_min * 2.0f));
    CHECK(scaled.cube.size_max == Catch::Approx(base_cube.size_max * 2.0f));
    CHECK(scaled.cube.emit_rate == Catch::Approx(base_cube.emit_rate));

    // 缩放总是基于传入基准配置；反复调用（模拟多次 Apply & Restart）不会累积倍率。
    const TrailVisualSizeConfigs scaled_again = make_scaled_trail_visual_configs(
        base_ribbon, base_particles, base_star_circle, base_cube, 2.0f
    );
    CHECK(scaled_again.ribbon.width_start == Catch::Approx(scaled.ribbon.width_start));
    CHECK(scaled_again.particles.size0 == Catch::Approx(scaled.particles.size0));
    CHECK(scaled_again.star_circle.star_size_max == Catch::Approx(scaled.star_circle.star_size_max));
    CHECK(scaled_again.cube.size_max == Catch::Approx(scaled.cube.size_max));
    const TrailVisualSizeConfigs unit = make_scaled_trail_visual_configs(
        base_ribbon, base_particles, base_star_circle, base_cube, 1.0f
    );
    CHECK(unit.ribbon.width_start == Catch::Approx(base_ribbon.width_start));
    CHECK(unit.particles.size0 == Catch::Approx(base_particles.size0));
    CHECK(unit.star_circle.star_size_max == Catch::Approx(base_star_circle.star_size_max));
    CHECK(unit.cube.size_max == Catch::Approx(base_cube.size_max));
    CHECK(lab.ribbon.width_start == Catch::Approx(base_ribbon.width_start));
    CHECK(lab.particles.size0 == Catch::Approx(base_particles.size0));
}

TEST_CASE("Scene Object Orient to Motion follows actual displacement around world Y", "[trail-lab]")
{
    using namespace object_motion_orientation;

    ObjectTrailSourceConfig default_config;
    CHECK_FALSE(default_config.orient_to_motion);

    TrailLabSettings lab;
    DebugOptions visual;
    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    lab.source_type = TrailSourceType::SceneObject;
    lab.object_source.orient_to_motion = true;
    lab.select_preset(TrailLabPreset::HybridTrail, visual);
    CHECK(lab.object_source.orient_to_motion);
    lab.select_preset(TrailLabPreset::EnergyTrail, visual);
    CHECK(lab.object_source.orient_to_motion);

    const float dt = 1.0f / 60.0f;

    // 第一固定步只记录中心；沿 +X 运动保持 yaw=0；反向运动平滑转向 -X，且始终保持直立。
    YawFollowState state;
    Eigen::Quaternionf rotation = Eigen::Quaternionf::Identity();
    Eigen::Vector3f center(0.0f, 0.0f, 0.0f);
    CHECK_FALSE(state.update(rotation, center, dt));
    center.x() += 0.01f;
    (void)state.update(rotation, center, dt);
    CHECK((rotation * Eigen::Vector3f::UnitX()).isApprox(Eigen::Vector3f::UnitX(), 1e-4f));

    float previous_yaw = yaw_from_forward(rotation * Eigen::Vector3f::UnitX());
    for (int i = 0; i < 120; ++i) {
        center.x() -= 0.01f;
        const bool updated = state.update(rotation, center, dt);
        const Eigen::Vector3f forward = rotation.normalized() * Eigen::Vector3f::UnitX();
        const Eigen::Vector3f up = rotation.normalized() * Eigen::Vector3f::UnitY();
        CHECK(up.y() > 0.999f);
        if (updated) {
            const float yaw = yaw_from_forward(forward);
            CHECK(std::abs(wrap_angle(yaw - previous_yaw)) <= kMaxAngularSpeed * dt + 1e-3f);
            previous_yaw = yaw;
        }
    }
    const Eigen::Vector3f forward_after = rotation * Eigen::Vector3f::UnitX();
    CHECK(forward_after.x() < -0.99f);
    CHECK(std::abs(forward_after.z()) < 0.05f);

    // 静止时保持最后朝向，不持续旋转。
    const Eigen::Quaternionf held = rotation;
    for (int i = 0; i < 30; ++i) CHECK_FALSE(state.update(rotation, center, dt));
    CHECK(rotation.coeffs().isApprox(held.coeffs(), 1e-6f));

    // 仅竖直运动 / 低于静止阈值的位移不转向。
    YawFollowState still_state;
    Eigen::Quaternionf still_rotation = Eigen::Quaternionf::Identity();
    Eigen::Vector3f still_center(0.0f, 0.0f, 0.0f);
    (void)still_state.update(still_rotation, still_center, dt);
    for (int i = 0; i < 10; ++i) {
        still_center.y() += 0.02f;
        CHECK_FALSE(still_state.update(still_rotation, still_center, dt));
    }
    still_center.x() -= 0.0001f;
    CHECK_FALSE(still_state.update(still_rotation, still_center, dt));
    CHECK(still_rotation.coeffs().isApprox(Eigen::Quaternionf::Identity().coeffs(), 1e-6f));

    // 沿 +Z 运动时局部 +X 前向平滑转到 +Z。
    YawFollowState z_state;
    Eigen::Quaternionf z_rotation = Eigen::Quaternionf::Identity();
    Eigen::Vector3f z_center(0.0f, 0.0f, 0.0f);
    (void)z_state.update(z_rotation, z_center, dt);
    for (int i = 0; i < 120; ++i) {
        z_center.z() += 0.01f;
        (void)z_state.update(z_rotation, z_center, dt);
    }
    const Eigen::Vector3f z_forward = z_rotation * Eigen::Vector3f::UnitX();
    CHECK(z_forward.z() > 0.99f);
    CHECK(std::abs(z_forward.x()) < 0.05f);

    // 粗物理步长下相邻拖尾步可能中心不变：使用物体实际速度方向补充。
    YawFollowState velocity_state;
    Eigen::Quaternionf velocity_rotation = Eigen::Quaternionf::Identity();
    Eigen::Vector3f velocity_center(0.0f, 0.0f, 0.0f);
    (void)velocity_state.update(velocity_rotation, velocity_center, dt);
    for (int i = 0; i < 120; ++i) {
        (void)velocity_state.update(
            velocity_rotation, velocity_center, dt, Eigen::Vector3f(-1.0f, 0.0f, 0.0f)
        );
    }
    CHECK((velocity_rotation * Eigen::Vector3f::UnitX()).x() < -0.99f);

    // reset 后第一固定步只重新记录中心，不因旧中心产生角度跳变。
    YawFollowState reset_state;
    Eigen::Quaternionf reset_rotation = Eigen::Quaternionf::Identity();
    Eigen::Vector3f reset_center(0.0f, 0.0f, 0.0f);
    (void)reset_state.update(reset_rotation, reset_center, dt);
    reset_center = Eigen::Vector3f(5.0f, 0.0f, 0.0f);
    CHECK_FALSE(reset_state.update(reset_rotation, reset_center, dt));
    reset_state.reset();
    reset_center = Eigen::Vector3f(9.0f, 0.0f, -5.0f);
    CHECK_FALSE(reset_state.update(reset_rotation, reset_center, dt));
    CHECK(reset_rotation.coeffs().isApprox(Eigen::Quaternionf::Identity().coeffs(), 1e-6f));
}
