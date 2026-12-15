#include <catch2/catch_amalgamated.hpp>

#include "../src/render/trail_lab_settings.hpp"

TEST_CASE("Trail Lab presets restore module defaults after custom edits", "[trail-lab]")
{
    TrailLabSettings lab;
    REQUIRE(lab.preset == TrailLabPreset::IntegratedShowcase);
    CHECK(lab.motion.initial_velocity.x() == Catch::Approx(2.0f));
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
    CHECK(lab.motion.initial_velocity.x() == Catch::Approx(2.0f));
    CHECK(lab.ribbon.smoothing_subdivisions == 3);
    CHECK(lab.particles.gravity.y() == Catch::Approx(-0.35f));
}
