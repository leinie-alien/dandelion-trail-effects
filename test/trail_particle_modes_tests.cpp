#include <catch2/catch_amalgamated.hpp>

#include "../src/render/trail_lab_settings.hpp"
#include "../src/trail/effects/trail_fixed_step_clock.hpp"

namespace {
std::size_t alive(TrailParticleType type, const ParticleTrail& billboard,
                  const StarCircleTrail& star, const CubeParticleTrail& cube)
{
    switch (type) {
    case TrailParticleType::Billboard: return billboard.get_particles().size();
    case TrailParticleType::StarGlow: return star.get_particles().size();
    case TrailParticleType::Cube: return cube.get_particles().size();
    }
    return 0;
}
}

TEST_CASE("All particle modes share motion and fixed clock with Ribbon", "[trail-modes]")
{
    for (TrailParticleType type : {TrailParticleType::Billboard,
                                   TrailParticleType::StarGlow, TrailParticleType::Cube}) {
        MotionConfig motion_config;
        motion_config.mode = MotionMode::UniformLinear;
        motion_config.initial_velocity = Eigen::Vector3f(2.0f, 0.0f, 0.0f);
        MotionEmitter motion(motion_config);
        TrailFixedStepClock clock;
        ParticleTrail billboard;
        StarCircleTrail star;
        CubeParticleTrail cube;
        RibbonTrail ribbon;
        const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);
        for (int frame = 0; frame < 30; ++frame) {
            clock.advance(1.0 / 60.0, true, [&](float dt) {
                auto context = motion.build_context(dt, camera);
                update_selected_particle(type, context, billboard, star, cube);
                ribbon.update(context);
            });
        }
        REQUIRE(alive(type, billboard, star, cube) > 0);
        REQUIRE_FALSE(ribbon.get_mesh_data().positions.empty());
        if (type != TrailParticleType::Billboard) CHECK(billboard.get_particles().empty());
        if (type != TrailParticleType::StarGlow) CHECK(star.get_particles().empty());
        if (type != TrailParticleType::Cube) CHECK(cube.get_particles().empty());

        const auto count_before_pause = alive(type, billboard, star, cube);
        const auto time_before_pause = clock.simulation_time();
        CHECK(clock.advance(0.5, false, [&](float) { FAIL("paused clock advanced"); }) == 0);
        CHECK(clock.simulation_time() == Catch::Approx(time_before_pause));
        CHECK(alive(type, billboard, star, cube) == count_before_pause);

        motion.set_emitting(false);
        for (int frame = 0; frame < 180; ++frame) {
            clock.advance(1.0 / 60.0, true, [&](float dt) {
                auto context = motion.build_context(dt, camera);
                update_selected_particle(type, context, billboard, star, cube);
                ribbon.update(context);
            });
        }
        CHECK(alive(type, billboard, star, cube) == 0);
        CHECK(ribbon.get_mesh_data().positions.empty());
    }
}

TEST_CASE("Particle mode Apply and restart clear all previous output", "[trail-modes]")
{
    TrailLabSettings draft;
    TrailParticleType active = TrailParticleType::Billboard;
    MotionEmitter motion;
    TrailFixedStepClock clock;
    ParticleTrail billboard;
    StarCircleTrail star;
    CubeParticleTrail cube;
    RibbonTrail ribbon;
    const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);
    auto step = [&] {
        clock.advance(1.0 / 60.0, true, [&](float dt) {
            auto context = motion.build_context(dt, camera);
            update_selected_particle(active, context, billboard, star, cube);
            ribbon.update(context);
        });
    };
    for (int i = 0; i < 20; ++i) step();
    REQUIRE_FALSE(billboard.get_particles().empty());
    draft.particle_type = TrailParticleType::StarGlow;
    step(); // 仅编辑草稿时不丢弃旧轨迹。
    CHECK(active == TrailParticleType::Billboard);
    CHECK_FALSE(billboard.get_particles().empty());

    active = draft.particle_type; // Apply & Restart 的状态转换。
    motion.reset();
    clear_particle_modes(billboard, star, cube);
    ribbon.clear();
    clock.reset();
    CHECK(billboard.get_particles().empty());
    CHECK(clock.simulation_time() == 0.0);
    for (int i = 0; i < 20; ++i) step();
    REQUIRE_FALSE(star.get_particles().empty());
    CHECK(billboard.get_particles().empty());
    CHECK_FALSE(ribbon.get_mesh_data().positions.empty());

    // Auto Replay 到达周期边界时使用与预览渲染器相同的清空操作。
    motion.reset();
    clear_particle_modes(billboard, star, cube);
    ribbon.clear();
    CHECK(star.get_particles().empty());
    CHECK(cube.get_particles().empty());
    CHECK(ribbon.get_mesh_data().indices.empty());
}

TEST_CASE("Star and Cube outputs retain their own shape and lifetime fields", "[trail-modes]")
{
    StarCircleConfig star_config;
    star_config.star_emit_rate = 120.0f;
    star_config.circle_emit_rate = 120.0f;
    CubeTrailConfig cube_config;
    cube_config.emit_rate = 120.0f;
    StarCircleTrail star(star_config);
    CubeParticleTrail cube(cube_config);
    TrailUpdateContext context;
    context.dt = 0.1f;
    context.emitting = true;
    context.emitter_position = Eigen::Vector3f::Zero();
    context.camera_position = Eigen::Vector3f(0.0f, 0.0f, 5.0f);
    star.update(context);
    cube.update(context);
    bool seen_star = false, seen_circle = false;
    for (const auto& p : star.get_particles()) {
        seen_star |= p.kind == SpriteKind::Star;
        seen_circle |= p.kind == SpriteKind::Circle;
        CHECK(p.normalized_age < 1.0f);
        CHECK(p.color.w() > 0.0f);
    }
    CHECK(seen_star);
    CHECK(seen_circle);
    REQUIRE_FALSE(cube.get_particles().empty());
    for (const auto& p : cube.get_particles()) {
        CHECK(p.euler.allFinite());
        CHECK(p.size > 0.0f);
        CHECK(p.normalized_age < 1.0f);
    }
    context.dt = 0.0f;
    const auto star_count = star.get_particles().size();
    const auto cube_count = cube.get_particles().size();
    star.update(context);
    cube.update(context);
    CHECK(star.get_particles().size() == star_count);
    CHECK(cube.get_particles().size() == cube_count);
}
