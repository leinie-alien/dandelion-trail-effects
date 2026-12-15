#include <catch2/catch_amalgamated.hpp>

#include "../src/trail/effects/trail_fixed_step_clock.hpp"

#include <limits>

namespace {
int run_one_second(TrailFixedStepClock& clock, int fps)
{
    int calls = 0;
    for (int frame = 0; frame < fps; ++frame) {
        clock.advance(1.0 / fps, true, [&](float dt) {
            CHECK(dt == Catch::Approx(1.0f / 60.0f));
            ++calls;
        });
    }
    return calls;
}
}

TEST_CASE("Trail fixed updates are independent of render frame rate", "[trail-clock]")
{
    TrailFixedStepClock at_60, at_30, at_144;
    CHECK(run_one_second(at_60, 60) == 60);
    CHECK(run_one_second(at_30, 30) == 60);
    CHECK(run_one_second(at_144, 144) == 60);
    CHECK(at_60.simulation_time() == Catch::Approx(1.0));
    CHECK(at_30.simulation_time() == Catch::Approx(at_60.simulation_time()));
    CHECK(at_144.simulation_time() == Catch::Approx(at_60.simulation_time()));
}

TEST_CASE("Trail pause retains fractional time but never catches up", "[trail-clock]")
{
    TrailFixedStepClock clock;
    int calls = 0;
    CHECK(clock.advance(TrailFixedStepClock::fixed_dt / 2, true, [&](float) { ++calls; }) == 0);
    const double remainder = clock.accumulator();
    CHECK(clock.advance(10.0, false, [&](float) { ++calls; }) == 0);
    CHECK(clock.accumulator() == Catch::Approx(remainder));
    CHECK(clock.simulation_time() == 0.0);
    CHECK(clock.advance(TrailFixedStepClock::fixed_dt / 2, true, [&](float) { ++calls; }) == 1);
    CHECK(calls == 1);
    CHECK(clock.simulation_time() == Catch::Approx(TrailFixedStepClock::fixed_dt));
    const double running_time = clock.simulation_time();
    CHECK(clock.advance(10.0, false, [&](float) { ++calls; }) == 0);
    CHECK(clock.simulation_time() == Catch::Approx(running_time));
    CHECK(calls == 1);
    CHECK(clock.advance(TrailFixedStepClock::fixed_dt / 2, true, [&](float) { ++calls; }) == 0);
    CHECK(clock.accumulator() > 0.0);
    clock.reset();
    CHECK(clock.accumulator() == 0.0);
    CHECK(clock.simulation_time() == 0.0);
    CHECK(clock.advance(TrailFixedStepClock::fixed_dt / 2, true, [&](float) { ++calls; }) == 0);
}

TEST_CASE("Trail frame clamp and step cap discard full backlog", "[trail-clock]")
{
    TrailFixedStepClock clock;
    int calls = 0;
    CHECK(clock.advance(100.0, true, [&](float) { ++calls; }) == 8);
    CHECK(calls == 8);
    CHECK(clock.accumulator() >= 0.0);
    CHECK(clock.accumulator() < TrailFixedStepClock::fixed_dt);
    CHECK(clock.advance(0.0, true, [&](float) { ++calls; }) == 0);
    CHECK(clock.advance(std::numeric_limits<double>::infinity(), true, [&](float) { ++calls; }) == 0);
    CHECK(calls == 8);
    CHECK(clock.advance(TrailFixedStepClock::fixed_dt, true, [&](float) { ++calls; }) == 1);
    CHECK(calls == 9);
    CHECK(clock.accumulator() < TrailFixedStepClock::fixed_dt);
    CHECK(clock.advance(100.0, true, [&](float) { ++calls; }) == 8);
    CHECK(clock.accumulator() < TrailFixedStepClock::fixed_dt);
}
