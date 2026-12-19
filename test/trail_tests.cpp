#include <catch2/catch_amalgamated.hpp>

#include <cmath>
#include <limits>

#include <Eigen/Core>

#include "../src/trail/particle/particle_trail.hpp"
#include "../src/trail/motion/motion_emitter.hpp"

/*!
 * \file test/trail_tests.cpp
 * \~chinese
 * \brief 粒子拖尾（成员 B）的单元测试。
 *
 * 说明：所有用例都使用“显式配置”，不依赖 ParticleConfig/MotionConfig 的默认值，
 * 以免日后调整默认值时用例变得脆弱。每个 TEST_CASE 前都标注它在验证 spec 的哪条需求。
 */

using Eigen::Vector3f;

// 构造一个能稳定驱动测试的上下文（相机位置给定一个无关值即可，粒子物理不依赖相机）。
static TrailUpdateContext make_context(float dt, const Vector3f& emitter, bool emitting)
{
    TrailUpdateContext ctx;
    ctx.dt = dt;
    ctx.emitter_position = emitter;
    ctx.camera_position = Vector3f(0.0f, 2.0f, 5.0f);
    ctx.emitting = emitting;
    return ctx;
}

// 验证 REQ-NFR-005 / REQ-NFR-007：初始为空；clear 幂等且清空后仍为空。
TEST_CASE("ParticleTrail empty and clear idempotent", "[trail]")
{
    ParticleTrail trail;
    CHECK(trail.get_particles().empty());
    trail.clear();
    trail.clear();
    trail.clear();
    CHECK(trail.get_particles().empty());
}

TEST_CASE("ParticleTrail keeps birth size and alpha after config changes", "[trail]")
{
    ParticleConfig config;
    config.emit_rate = 1000.0f;
    config.lifetime = 1.0f;
    config.size0 = 0.05f;
    config.start_alpha = 1.0f;
    config.gravity = Vector3f::Zero();
    ParticleTrail trail(config);
    trail.update(make_context(0.001f, Vector3f::Zero(), true));
    REQUIRE(trail.get_particles().size() == 1u);

    config.size0 = 0.3f;
    config.start_alpha = 0.1f;
    config.base_color = Vector3f(1.0f, 0.0f, 0.0f);
    trail.set_config(config);
    trail.update(make_context(0.5f, Vector3f::Zero(), false));
    REQUIRE(trail.get_particles().size() == 1u);
    const auto& particle = trail.get_particles().front();
    CHECK(particle.size == Catch::Approx(0.05f));
    CHECK(particle.color.w() == Catch::Approx(0.5f));
    CHECK(particle.color.y() == Catch::Approx(1.0f));
}

// 验证 REQ-NFR-006：dt<=0 时既不推进年龄也不改变集合（引用内容保持一致）。
TEST_CASE("ParticleTrail dt guard", "[trail]")
{
    ParticleConfig config;
    config.emit_rate = 1000.0f;
    config.lifetime = 100.0f;

    ParticleTrail trail(config);
    trail.update(make_context(0.01f, Vector3f::Zero(), true)); // 先发射一批粒子
    REQUIRE_FALSE(trail.get_particles().empty());

    const std::size_t count_before = trail.get_particles().size();
    const float       age_before   = trail.get_particles().front().normalized_age;

    trail.update(make_context(0.0f, Vector3f::Zero(), true));    // dt=0 应直接返回
    trail.update(make_context(-0.016f, Vector3f::Zero(), true)); // dt<0 应直接返回

    CHECK(trail.get_particles().size() == count_before);
    CHECK(trail.get_particles().front().normalized_age == Catch::Approx(age_before));
}

// 验证 REQ-NFR-008：非法配置被夹取为安全值，且仍可稳定运行不崩溃。
TEST_CASE("ParticleTrail sanitizes illegal config", "[trail]")
{
    ParticleConfig config;
    config.lifetime = 0.0f;
    config.emit_rate = -5.0f;
    config.max_particles = 0;
    config.max_spawn_per_frame = 0;
    config.start_alpha = 2.0f; // 越界透明度
    config.initial_direction = Vector3f(0.0f, 0.0f, 0.0f); // 零向量方向

    ParticleTrail trail(config);
    const ParticleConfig& safe = trail.get_config();
    CHECK(safe.lifetime > 0.0f);
    CHECK(safe.emit_rate >= 0.0f);
    CHECK(safe.max_particles > 0);
    CHECK(safe.max_spawn_per_frame >= 1);
    CHECK(safe.start_alpha <= 1.0f);

    // 运行若干帧确认不崩溃。
    for (int i = 0; i < 10; ++i)
    {
        trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), true));
    }
    CHECK(trail.get_particles().size() <= safe.max_particles);
}

// 验证 REQ-EM-001：emit_rate=200、60 帧 dt=1/60 后存活数约为 200。
TEST_CASE("ParticleTrail emit rate over one second", "[trail]")
{
    ParticleConfig config;
    config.emit_rate = 200.0f;
    config.lifetime = 100.0f; // 足够长，避免测试期间死亡
    config.initial_speed = 0.0f;
    config.gravity = Vector3f::Zero();

    ParticleTrail trail(config);
    for (int i = 0; i < 60; ++i)
    {
        trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), true));
    }
    // 理论上约 200 个，浮点累积允许少量误差。
    CHECK(trail.get_particles().size() == Catch::Approx(200).margin(8));
}

// 验证 REQ-EM-002 / REQ-NFR-014：emitting=false 停发新粒子，已有粒子最终淡出至空。
TEST_CASE("ParticleTrail stops emitting and drains", "[trail]")
{
    ParticleConfig config;
    config.emit_rate = 500.0f;
    config.lifetime = 0.5f;

    ParticleTrail trail(config);
    for (int i = 0; i < 10; ++i)
    {
        trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), true));
    }
    REQUIRE_FALSE(trail.get_particles().empty());
    const std::size_t count_after_emit = trail.get_particles().size();

    // 停发后推进一步：不应有新增（数量只能持平或减少）。
    trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), false));
    CHECK(trail.get_particles().size() <= count_after_emit);

    // 继续推进超过寿命，最终应为空。
    for (int i = 0; i < 120; ++i)
    {
        trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), false));
    }
    CHECK(trail.get_particles().empty());
}

// 验证 REQ-LC-002 / REQ-LC-003：normalized_age = age/lifetime；到寿命后移除，输出永不含 >=1。
TEST_CASE("ParticleTrail age and removal", "[trail]")
{
    ParticleConfig config;
    config.emit_rate = 1000.0f;
    config.lifetime = 1.5f;
    config.initial_speed = 0.0f;
    config.gravity = Vector3f::Zero();

    ParticleTrail trail(config);
    // 生成恰好一批粒子（dt 很小，emit_rate*dt=1 个）。
    trail.update(make_context(0.001f, Vector3f::Zero(), true));
    REQUIRE_FALSE(trail.get_particles().empty());

    // 停发后推进 0.75s：单颗粒子 normalized_age 应约为 0.5。
    trail.update(make_context(0.75f, Vector3f::Zero(), false));
    REQUIRE_FALSE(trail.get_particles().empty());
    CHECK(trail.get_particles().front().normalized_age == Catch::Approx(0.5f).margin(0.05f));

    // 再推进到超过寿命：所有粒子应被移除。
    trail.update(make_context(1.0f, Vector3f::Zero(), false));
    CHECK(trail.get_particles().empty());

    // 任何时刻抽样都不应出现 >=1 的 normalized_age。
    for (const auto& p : trail.get_particles())
    {
        CHECK(p.normalized_age < 1.0f);
    }
}

// 验证 REQ-PH-001~003：gravity=0 时位移≈速度×时间；gravity 向下时 y 下降。
TEST_CASE("ParticleTrail physics uniform and gravity", "[trail]")
{
    // --- 匀速直线：velocity=1 沿 x，无重力，推进 1 秒，位移≈1 ---
    {
        ParticleConfig config;
        config.emit_rate = 1000.0f;
        config.lifetime = 100.0f;
        config.initial_speed = 1.0f;
        config.initial_direction = Vector3f(1.0f, 0.0f, 0.0f);
        config.gravity = Vector3f::Zero();

        ParticleTrail trail(config);
        trail.update(make_context(0.001f, Vector3f::Zero(), true)); // 生成 1 个粒子
        REQUIRE_FALSE(trail.get_particles().empty());
        const float x0 = trail.get_particles().front().position.x();

        for (int i = 0; i < 60; ++i)
        {
            trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), false));
        }
        REQUIRE_FALSE(trail.get_particles().empty());
        const float x1 = trail.get_particles().front().position.x();
        CHECK((x1 - x0) == Catch::Approx(1.0f).margin(0.05f));
    }

    // --- 抛物线：水平初速 + 向下重力，y 应下降 ---
    {
        ParticleConfig config;
        config.emit_rate = 1000.0f;
        config.lifetime = 100.0f;
        config.initial_speed = 2.0f;
        config.initial_direction = Vector3f(1.0f, 0.0f, 0.0f);
        config.gravity = Vector3f(0.0f, -9.8f, 0.0f);

        ParticleTrail trail(config);
        trail.update(make_context(0.001f, Vector3f::Zero(), true));
        REQUIRE_FALSE(trail.get_particles().empty());
        const float y0 = trail.get_particles().front().position.y();
        for (int i = 0; i < 30; ++i)
        {
            trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), false));
        }
        REQUIRE_FALSE(trail.get_particles().empty());
        CHECK(trail.get_particles().front().position.y() < y0);
    }
}

// 验证 REQ-NFR-001 / REQ-NFR-004：总量上限；单个超大 dt 单帧新增不超过 max_spawn_per_frame。
TEST_CASE("ParticleTrail caps", "[trail]")
{
    // --- 总量上限 ---
    {
        ParticleConfig config;
        config.emit_rate = 100000.0f;
        config.lifetime = 100.0f;
        config.max_particles = 50;
        config.max_spawn_per_frame = 1000;

        ParticleTrail trail(config);
        for (int i = 0; i < 20; ++i)
        {
            trail.update(make_context(0.02f, Vector3f::Zero(), true));
        }
        CHECK(trail.get_particles().size() == 50u);
    }

    // --- 单帧生成上限 ---
    {
        ParticleConfig config;
        config.emit_rate = 200.0f;
        config.lifetime = 100.0f;
        config.max_particles = 100000;
        config.max_spawn_per_frame = 200;

        ParticleTrail trail(config);
        trail.update(make_context(10.0f, Vector3f::Zero(), true)); // 异常大帧
        CHECK(trail.get_particles().size() <= 200u);
    }
}

// 验证 REQ-LC-004~007：曲线端点与字段合法区间。
TEST_CASE("ParticleTrail curve endpoints and validity", "[trail]")
{
    ParticleConfig config;
    config.emit_rate = 1000.0f;
    config.lifetime = 1.0f;
    config.size0 = 0.05f;
    config.end_scale = 1.5f;
    config.start_alpha = 1.0f;
    config.base_color = Vector3f(1.0f, 1.0f, 1.0f);

    ParticleTrail trail(config);
    trail.update(make_context(0.001f, Vector3f::Zero(), true));
    REQUIRE_FALSE(trail.get_particles().empty());

    // t≈0：size≈size0、alpha≈start_alpha、RGB 为白色。
    const auto& first = trail.get_particles().front();
    CHECK(first.size == Catch::Approx(0.05f).margin(1e-4f));
    CHECK(first.color.w() == Catch::Approx(1.0f).margin(1e-3f));
    CHECK(first.color.x() == Catch::Approx(1.0f));

    // 推进到接近寿命末端：size 应增大（end_scale>1）、alpha 趋近 0、且所有字段合法。
    trail.update(make_context(0.9f, Vector3f::Zero(), false));
    for (const auto& p : trail.get_particles())
    {
        CHECK(p.size >= 0.0f);
        CHECK(p.color.x() >= 0.0f);
        CHECK(p.color.x() <= 1.0f);
        CHECK(p.color.w() >= 0.0f);
        CHECK(p.color.w() <= 1.0f);
        CHECK(p.normalized_age >= 0.0f);
        CHECK(p.normalized_age < 1.0f);
    }
}

// 验证 REQ-MT-001~005：直线、抛物线、reset、emitting、dt=0 不推进。
TEST_CASE("MotionEmitter modes and controls", "[trail]")
{
    // --- 匀速直线：60 帧后 x≈1 ---
    {
        MotionConfig config;
        config.mode = MotionMode::UniformLinear;
        config.start_position = Vector3f::Zero();
        config.initial_velocity = Vector3f(1.0f, 0.0f, 0.0f);
        config.gravity = Vector3f(0.0f, -9.8f, 0.0f); // 匀速模式下重力应被忽略

        MotionEmitter emitter(config);
        for (int i = 0; i < 60; ++i)
        {
            (void)emitter.build_context(1.0f / 60.0f, Vector3f(0.0f, 2.0f, 5.0f));
        }
        CHECK(emitter.current_position().x() == Catch::Approx(1.0f).margin(0.05f));
        CHECK(emitter.current_position().y() == Catch::Approx(0.0f).margin(1e-4f));
    }

    // --- 抛物线：y 先升后降 ---
    {
        MotionConfig config;
        config.mode = MotionMode::Projectile;
        config.start_position = Vector3f::Zero();
        config.initial_velocity = Vector3f(1.5f, 3.0f, 0.0f);
        config.gravity = Vector3f(0.0f, -9.8f, 0.0f);

        MotionEmitter emitter(config);
        // 推进到约 0.3s（接近顶点）。
        for (int i = 0; i < 18; ++i)
        {
            (void)emitter.build_context(1.0f / 60.0f, Vector3f(0.0f, 2.0f, 5.0f));
        }
        const float y_peak = emitter.current_position().y();
        // 再推进到约 0.6s，y 应下降。
        for (int i = 0; i < 18; ++i)
        {
            (void)emitter.build_context(1.0f / 60.0f, Vector3f(0.0f, 2.0f, 5.0f));
        }
        CHECK(emitter.current_position().y() < y_peak);
    }

    // --- reset 回到初值；set_emitting 反映到 ctx；dt=0 不推进 ---
    {
        MotionConfig config;
        config.mode = MotionMode::UniformLinear;
        config.start_position = Vector3f(1.0f, 2.0f, 3.0f);
        config.initial_velocity = Vector3f(1.0f, 0.0f, 0.0f);

        MotionEmitter emitter(config);
        (void)emitter.build_context(0.5f, Vector3f(0.0f, 2.0f, 5.0f));
        CHECK(emitter.current_position().x() != Catch::Approx(1.0f).margin(1e-3f));

        emitter.reset();
        CHECK(emitter.current_position().x() == Catch::Approx(1.0f).margin(1e-4f));
        CHECK(emitter.current_velocity().x() == Catch::Approx(1.0f).margin(1e-4f));

        emitter.set_emitting(false);
        TrailUpdateContext ctx = emitter.build_context(0.0f, Vector3f(0.0f, 2.0f, 5.0f));
        CHECK(ctx.emitting == false);
        CHECK(ctx.dt == Catch::Approx(0.0f));
        // dt=0 不推进：位置仍为 reset 后的初值。
        CHECK(ctx.emitter_position.x() == Catch::Approx(1.0f).margin(1e-4f));
    }
}


// 验证新增 Wave / Helix 解析轨迹的公式、连续性、reset 与非法参数稳定性。
TEST_CASE("MotionEmitter Wave and Helix analytic trajectories", "[trail]")
{
    // --- Wave：与解析公式一致；dt=0 不推进；reset 回到起点 ---
    {
        MotionConfig config;
        config.mode = MotionMode::Wave;
        config.start_position = Vector3f(0.5f, 0.25f, -0.3f);
        config.wave_span = 1.2f;
        config.wave_amplitude = 0.55f;
        config.wave_depth = 0.45f;
        config.wave_frequency = 1.5f;

        MotionEmitter emitter(config);
        const Vector3f at_zero = config.start_position;
        CHECK((emitter.current_position() - at_zero).norm() < 1e-5f);

        const float dt = 1.0f / 60.0f;
        int steps = 0;
        for (; steps < 60; ++steps)
            (void)emitter.build_context(dt, Vector3f(0.0f, 1.0f, 6.0f));
        const float t = static_cast<float>(steps) * dt;
        const float phase = config.wave_frequency * t;
        const Vector3f expected =
            config.start_position + Vector3f(config.wave_span * std::sin(phase),
                                             config.wave_amplitude * std::sin(2.0f * phase),
                                             config.wave_depth * std::sin(2.0f * phase));
        CHECK((emitter.current_position() - expected).norm() < 1e-3f);
        const Vector3f expected_velocity(
            config.wave_span * config.wave_frequency * std::cos(phase),
            2.0f * config.wave_amplitude * config.wave_frequency * std::cos(2.0f * phase),
            2.0f * config.wave_depth * config.wave_frequency * std::cos(2.0f * phase));
        CHECK((emitter.current_velocity() - expected_velocity).norm() < 1e-3f);
        CHECK(emitter.current_position().allFinite());

        const Vector3f before = emitter.current_position();
        (void)emitter.build_context(0.0f, Vector3f(0.0f, 1.0f, 6.0f));
        CHECK((emitter.current_position() - before).norm() < 1e-6f);

        const Vector3f start_velocity(
            config.wave_span * config.wave_frequency,
            2.0f * config.wave_amplitude * config.wave_frequency,
            2.0f * config.wave_depth * config.wave_frequency);
        emitter.reset();
        CHECK((emitter.current_position() - at_zero).norm() < 1e-5f);
        CHECK((emitter.current_velocity() - start_velocity).norm() < 1e-3f);
    }

    // --- Helix：与解析公式一致；多步数值稳定且有限 ---
    {
        MotionConfig config;
        config.mode = MotionMode::Helix;
        config.start_position = Vector3f(-0.1f, -1.0f, 0.2f);
        config.helix_radius = 0.62f;
        config.helix_angular_speed = 3.5f;
        config.helix_axial_speed = 0.42f;

        MotionEmitter emitter(config);
        CHECK((emitter.current_position() -
               (config.start_position + Vector3f(config.helix_radius, 0.0f, 0.0f)))
                  .norm() < 1e-5f);

        const float dt = 1.0f / 60.0f;
        int steps = 0;
        for (; steps < 150; ++steps) {
            const TrailUpdateContext ctx = emitter.build_context(dt, Vector3f(0.0f, 1.0f, 6.0f));
            CHECK(ctx.emitter_position.allFinite());
            CHECK(std::isfinite(ctx.dt));
        }
        const float t = static_cast<float>(steps) * dt;
        const float angle = config.helix_angular_speed * t;
        const Vector3f expected =
            config.start_position + Vector3f(config.helix_radius * std::cos(angle),
                                             config.helix_axial_speed * t,
                                             config.helix_radius * std::sin(angle));
        CHECK((emitter.current_position() - expected).norm() < 1e-3f);
        const Vector3f expected_velocity(
            -config.helix_radius * config.helix_angular_speed * std::sin(angle),
            config.helix_axial_speed,
            config.helix_radius * config.helix_angular_speed * std::cos(angle));
        CHECK((emitter.current_velocity() - expected_velocity).norm() < 1e-3f);

        emitter.reset();
        CHECK((emitter.current_position() -
               (config.start_position + Vector3f(config.helix_radius, 0.0f, 0.0f)))
                  .norm() < 1e-5f);
    }

    // --- 非法/非有限参数回退与夹取，避免 NaN 传播 ---
    {
        MotionConfig config;
        config.mode = MotionMode::Helix;
        config.helix_radius = -2.0f;
        config.helix_angular_speed = std::numeric_limits<float>::quiet_NaN();
        config.helix_axial_speed = std::numeric_limits<float>::infinity();
        config.wave_frequency = 0.0f;
        config.wave_span = -1.0f;
        MotionEmitter emitter(config);
        const auto& sanitized = emitter.get_config();
        CHECK(sanitized.helix_radius >= 0.0f);
        CHECK(std::isfinite(sanitized.helix_angular_speed));
        CHECK(std::isfinite(sanitized.helix_axial_speed));
        CHECK(sanitized.wave_frequency > 0.0f);
        CHECK(sanitized.wave_span >= 0.0f);
        const TrailUpdateContext ctx = emitter.build_context(1.0f / 60.0f, Vector3f::Zero());
        CHECK(ctx.emitter_position.allFinite());
    }
}
