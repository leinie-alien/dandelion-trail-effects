#include <catch2/catch_amalgamated.hpp>

#include <Eigen/Core>

#include "../src/trail/motion/motion_emitter.hpp"
#include "../src/trail/particle/particle_trail.hpp"
#include "../src/trail/ribbon/ribbon_trail.hpp"

TEST_CASE("MotionEmitter drives both trails and drains after emission stops", "[trail-integration]")
{
    MotionConfig motion_config;
    motion_config.mode = MotionMode::UniformLinear;
    motion_config.initial_velocity = Eigen::Vector3f(1.5f, 0.0f, 0.0f);
    MotionEmitter motion(motion_config);

    ParticleConfig particle_config;
    particle_config.emit_rate = 60.0f;
    particle_config.initial_speed = 0.0f;
    particle_config.gravity = Eigen::Vector3f::Zero();
    ParticleTrail particles(particle_config);
    RibbonTrail ribbon;
    const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);

    for (int i = 0; i < 15; ++i) {
        const TrailUpdateContext context = motion.build_context(1.0f / 60.0f, camera);
        particles.update(context);
        ribbon.update(context);
    }
    REQUIRE_FALSE(particles.get_particles().empty());
    REQUIRE_FALSE(ribbon.get_mesh_data().positions.empty());
    const Eigen::Vector3f emitter = motion.current_position();
    CHECK((particles.get_particles().back().position - emitter).norm() < 1e-4f);
    const auto& positions = ribbon.get_mesh_data().positions;
    CHECK(((positions[positions.size() - 2] + positions.back()) * 0.5f - emitter).norm() < 1e-4f);

    motion.set_emitting(false);
    for (int i = 0; i < 120; ++i) {
        const TrailUpdateContext context = motion.build_context(1.0f / 60.0f, camera);
        particles.update(context);
        ribbon.update(context);
    }
    CHECK(particles.get_particles().empty());
    CHECK(ribbon.get_mesh_data().positions.empty());

    motion.reset();
    particles.clear();
    ribbon.clear();
    CHECK((motion.current_position() - motion_config.start_position).norm() < 1e-4f);
    CHECK(particles.get_particles().empty());
    CHECK(ribbon.get_mesh_data().indices.empty());
}
