#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_amalgamated.hpp>
#include <Eigen/Core>
#include <Eigen/Geometry>

#include "../src/scene/group.h"
#include "../src/scene/object.h"
#include "../src/scene/scene.h"
#include "../src/trail/particle/particle_trail.hpp"
#include "../src/trail/ribbon/ribbon_trail.hpp"
#include "../src/trail/source/object_trail_source.hpp"
#include "../src/utils/kinetic_state.h"

namespace
{
constexpr float kDt = 1.0f / 60.0f;

Object* add_test_object(Scene& scene, const std::string& name)
{
    if (scene.groups.empty()) {
        scene.groups.push_back(std::make_unique<Group>("test_group"));
    }
    auto& group = scene.groups.back();
    group->objects.push_back(std::make_unique<Object>(name));
    return group->objects.back().get();
}

ObjectTrailSourceConfig make_config(const Object& object, const Eigen::Vector3f& offset)
{
    ObjectTrailSourceConfig config;
    config.target_object_id = object.id;
    config.local_offset      = offset;
    config.enabled           = true;
    config.motion_epsilon    = 1e-4f;
    return config;
}
} // namespace

TEST_CASE("ObjectTrailSource transforms local offset with object model matrix", "[trail-source]")
{
    Scene   scene;
    Object* object = add_test_object(scene, "Cube");
    object->center  = Eigen::Vector3f(2.0f, -1.0f, 0.5f);
    object->scaling = Eigen::Vector3f(2.0f, 1.0f, 0.5f);
    object->rotation =
        Eigen::AngleAxisf(static_cast<float>(EIGEN_PI) * 0.5f, Eigen::Vector3f::UnitZ());

    const Eigen::Vector3f local_offset(0.0f, 0.0f, -2.0f);
    const Eigen::Vector4f homogeneous = object->model() * local_offset.homogeneous();
    const Eigen::Vector3f expected    = homogeneous.head<3>() / homogeneous.w();
    // Rz(90°) does not change z; scaling.z=0.5 maps -2 -> -1, then center translation.
    CHECK(expected.isApprox(Eigen::Vector3f(2.0f, -1.0f, -0.5f), 1e-4f));

    Eigen::Vector3f emitter;
    REQUIRE(ObjectTrailSource::compute_emitter_position(*object, local_offset, emitter));
    CHECK(emitter.isApprox(expected, 1e-4f));

    ObjectTrailSource source(make_config(*object, local_offset));
    Eigen::Matrix4f    world_matrix;
    REQUIRE(source.target_world_matrix(scene, world_matrix));
    CHECK((world_matrix - object->model()).norm() < 1e-5f);
    Eigen::Vector3f world_position;
    REQUIRE(source.target_world_position(scene, world_position));
    CHECK(world_position.isApprox(object->center, 1e-4f));
    REQUIRE(source.query_emitter_position(scene, emitter));
    CHECK(emitter.isApprox(expected, 1e-4f));

    // Rotation + non-uniform scaling: Rx(90°) maps scaled (0,1,0) to (0,0,1)*scale.y.
    object->center   = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
    object->scaling  = Eigen::Vector3f(1.0f, 2.0f, 1.0f);
    object->rotation =
        Eigen::AngleAxisf(static_cast<float>(EIGEN_PI) * 0.5f, Eigen::Vector3f::UnitX());
    REQUIRE(ObjectTrailSource::compute_emitter_position(
        *object, Eigen::Vector3f(0.0f, 1.0f, 0.0f), emitter));
    CHECK(emitter.isApprox(Eigen::Vector3f(0.0f, 0.0f, 2.0f), 1e-4f));

    // Invalid / unbindable configurations fail safely.
    Eigen::Vector3f untouched(9.0f, 9.0f, 9.0f);
    ObjectTrailSource invalid;
    CHECK_FALSE(invalid.query_emitter_position(scene, untouched));
    CHECK(invalid.sample(kDt, scene).target_valid == false);
}

TEST_CASE("ObjectTrailSource rotates the attach point with model rotation", "[trail-source]")
{
    Scene   scene;
    Object* object = add_test_object(scene, "Model");
    object->center = Eigen::Vector3f::Zero();
    object->scaling = Eigen::Vector3f::Ones();
    const Eigen::Vector3f local_offset(1.0f, 0.0f, 0.0f);
    ObjectTrailSource source(make_config(*object, local_offset));
    const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);

    object->rotation = Eigen::Quaternionf::Identity();
    const auto first = source.sample(kDt, scene);
    REQUIRE(first.target_valid);
    CHECK_FALSE(first.emitting); // stationary anchor does not emit duplicate points
    CHECK(first.position.isApprox(Eigen::Vector3f(1.0f, 0.0f, 0.0f), 1e-4f));

    const float angular_step = 0.05f; // radians per tick
    float       previous_angle = 0.0f;
    bool        saw_motion     = false;
    for (int i = 1; i <= 12; ++i) {
        const float angle = angular_step * static_cast<float>(i);
        object->rotation =
            Eigen::Quaternionf(Eigen::AngleAxisf(angle, Eigen::Vector3f::UnitZ()));
        const auto sampled = source.sample(kDt, scene);
        REQUIRE(sampled.target_valid);
        REQUIRE(sampled.emitting);
        saw_motion = true;
        CHECK(sampled.position.norm() == Catch::Approx(1.0f).margin(1e-4f));
        CHECK(sampled.position.x() == Catch::Approx(std::cos(angle)).margin(1e-4f));
        CHECK(sampled.position.y() == Catch::Approx(std::sin(angle)).margin(1e-4f));
        // The chord direction is tangent to the circle at mid-angle.
        const float mid = previous_angle + 0.5f * angular_step;
        const Eigen::Vector3f tangent(-std::sin(mid), std::cos(mid), 0.0f);
        CHECK(sampled.motion_direction.dot(tangent) > 0.99f);
        CHECK(sampled.speed > 0.0f);
        previous_angle = angle;
    }
    CHECK(saw_motion);

    previous_angle = angular_step * 12.0f;
    object->rotation = Eigen::Quaternionf(
        Eigen::AngleAxisf(previous_angle + angular_step, Eigen::Vector3f::UnitZ()));
    const TrailUpdateContext context = source.build_context(kDt, scene, camera);
    CHECK(context.camera_position.isApprox(camera));
    CHECK(context.emitting);
    CHECK(context.dt == Catch::Approx(kDt));
    CHECK(context.emitter_position.isApprox(source.current_position(), 1e-5f));
}

TEST_CASE("ObjectTrailSource estimates motion and stops emitting when stationary", "[trail-source]")
{
    Scene   scene;
    Object* object = add_test_object(scene, "Cube");
    object->center = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
    ObjectTrailSource source(make_config(*object, Eigen::Vector3f::Zero()));
    const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);

    // Stationary object never emits.
    for (int i = 0; i < 15; ++i) {
        const auto context = source.build_context(kDt, scene, camera);
        CHECK_FALSE(context.emitting);
        CHECK(context.emitter_position.isApprox(object->center, 1e-5f));
        CHECK(context.camera_position.isApprox(camera));
    }

    // Moving object: consecutive samples emit and estimate velocity/direction.
    source.clear_state();
    const float speed = 2.5f;
    float       x     = 0.0f;
    for (int i = 0; i < 30; ++i) {
        x += speed * kDt;
        object->center = Eigen::Vector3f(x, 0.0f, 0.0f);
        source.sample(kDt, scene);
    }
    x += speed * kDt;
    object->center = Eigen::Vector3f(x, 0.0f, 0.0f);
    const auto sampled = source.sample(kDt, scene);
    CHECK(sampled.target_valid);
    CHECK(sampled.emitting);
    CHECK(sampled.position.isApprox(object->center, 1e-5f));
    CHECK(sampled.velocity.x() == Catch::Approx(speed).margin(0.05f));
    CHECK(sampled.motion_direction.x() > 0.99f);
    CHECK(sampled.speed == Catch::Approx(speed).margin(0.05f));

    // Stop moving: immediate stop of emission and zero velocity estimate.
    const auto stopped = source.sample(kDt, scene);
    CHECK_FALSE(stopped.emitting);
    CHECK(stopped.position.isApprox(object->center, 1e-5f));
    CHECK(stopped.speed == Catch::Approx(0.0f).margin(1e-5f));
    CHECK(source.build_context(kDt, scene, camera).emitting == false);

    // Enable Trail false suppresses emission even while the object moves.
    source.set_config(ObjectTrailSourceConfig{object->id, Eigen::Vector3f::Zero(), false, 1e-4f});
    object->center.x() += 1.0f;
    const auto disabled = source.sample(kDt, scene);
    CHECK(disabled.target_valid);
    CHECK_FALSE(disabled.emitting);
}

TEST_CASE("ObjectTrailSource emits valid fast trails and drains after stop", "[trail-source]")
{
    Scene   scene;
    Object* object = add_test_object(scene, "Cube");
    ObjectTrailSource source(make_config(*object, Eigen::Vector3f(0.0f, 0.0f, 0.5f)));

    RibbonConfig ribbon_config;
    ribbon_config.lifetime               = 0.4f;
    ribbon_config.sample_distance        = 0.02f;
    ribbon_config.smoothing_subdivisions = 0;
    RibbonTrail ribbon(ribbon_config);

    ParticleConfig particle_config;
    particle_config.emit_rate     = 60.0f;
    particle_config.lifetime      = 0.35f;
    particle_config.initial_speed = 0.0f;
    particle_config.gravity       = Eigen::Vector3f::Zero();
    ParticleTrail particles(particle_config);

    const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);
    const float           fast_speed = 8.0f; // 0.133 world units per tick > sample_distance
    float                 x          = 0.0f;
    for (int i = 0; i < 20; ++i) {
        x += fast_speed * kDt;
        object->center = Eigen::Vector3f(x, 0.0f, 0.0f);
        const auto context = source.build_context(kDt, scene, camera);
        ribbon.update(context);
        particles.update(context);
    }
    const auto& mesh = ribbon.get_mesh_data();
    REQUIRE_FALSE(mesh.positions.empty());
    REQUIRE_FALSE(mesh.indices.empty());
    CHECK(mesh.positions.size() == mesh.uvs.size());
    CHECK(mesh.positions.size() == mesh.colors.size());
    CHECK(mesh.indices.size() % 3 == 0);
    for (unsigned int index : mesh.indices) CHECK(index < mesh.positions.size());
    CHECK_FALSE(particles.get_particles().empty());
    const std::size_t particles_at_stop = particles.get_particles().size();

    // Freeze the object (and clear any kinematic velocity): no new emission, existing trail decays.
    object->velocity = Eigen::Vector3f::Zero();
    for (int i = 0; i < 10; ++i) {
        const auto context = source.build_context(kDt, scene, camera);
        CHECK_FALSE(context.emitting);
        ribbon.update(context);
        particles.update(context);
        CHECK(particles.get_particles().size() <= particles_at_stop);
    }
    CHECK_FALSE(ribbon.get_mesh_data().positions.empty()); // still fading within lifetime

    for (int i = 0; i < 60; ++i) {
        const auto context = source.build_context(kDt, scene, camera);
        CHECK_FALSE(context.emitting);
        ribbon.update(context);
        particles.update(context);
    }
    CHECK(particles.get_particles().empty());
    CHECK(ribbon.get_mesh_data().positions.empty());
    CHECK(ribbon.get_mesh_data().indices.empty());
}

TEST_CASE("ObjectTrailSource handles target switching and invalid references", "[trail-source]")
{
    Scene   scene;
    Object* first  = add_test_object(scene, "Cube");
    Object* second = add_test_object(scene, "Cow");
    first->center  = Eigen::Vector3f(-2.0f, 0.0f, 0.0f);
    second->center = Eigen::Vector3f(2.0f, 0.0f, 0.0f);
    const std::size_t first_id  = first->id;
    const std::size_t second_id = second->id;

    ObjectTrailSource source(make_config(*first, Eigen::Vector3f::Zero()));
    const Eigen::Vector3f camera(0.0f, 2.0f, 6.0f);
    source.sample(kDt, scene);
    first->center.x() += 1.0f;
    const auto first_sample = source.sample(kDt, scene);
    REQUIRE(first_sample.emitting);
    CHECK(first_sample.position.isApprox(first->center, 1e-5f));

    // Switch target: sampling history resets, old object is no longer sampled.
    source.set_config(make_config(*second, Eigen::Vector3f(0.0f, 0.5f, 0.0f)));
    const auto anchor = source.sample(kDt, scene);
    REQUIRE(anchor.target_valid);
    CHECK_FALSE(anchor.emitting);
    CHECK(anchor.position.isApprox(second->center + Eigen::Vector3f(0.0f, 0.5f, 0.0f), 1e-5f));
    second->center.x() += 1.0f;
    const auto second_sample = source.sample(kDt, scene);
    REQUIRE(second_sample.emitting);
    CHECK(second_sample.position.isApprox(second->center + Eigen::Vector3f(0.0f, 0.5f, 0.0f), 1e-5f));
    CHECK(source.target_object_id() == second_id);
    CHECK(ObjectTrailSource::find_object(scene, first_id) == first);

    // Deleting the target object leaves the binding safely invalid.
    scene.groups.clear();
    const auto missing = source.sample(kDt, scene);
    CHECK_FALSE(missing.target_valid);
    CHECK_FALSE(missing.emitting);
    CHECK_FALSE(source.target_valid());
    Eigen::Vector3f queried;
    CHECK_FALSE(source.query_emitter_position(scene, queried));
    Eigen::Matrix4f matrix;
    CHECK_FALSE(source.target_world_matrix(scene, matrix));
    const auto context = source.build_context(kDt, scene, camera);
    CHECK_FALSE(context.emitting);

    // New objects get fresh IDs; the stale binding never aliases them.
    Object* replacement = add_test_object(scene, "Replacement");
    CHECK(replacement->id != second_id);
    const auto after_reload = source.sample(kDt, scene);
    CHECK_FALSE(after_reload.target_valid);
    CHECK_FALSE(after_reload.emitting);
}

TEST_CASE("Object kinematics advance along velocity using existing solver entry", "[trail-source]")
{
    const float saved_time_step = time_step;
    time_step                   = 1.0f / 30.0f;

    Object object("Cube");
    object.center   = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
    object.velocity = Eigen::Vector3f(1.5f, 0.0f, 0.0f);
    object.force    = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
    object.mass     = 1.0f;
    object.prev_state =
        KineticState{object.center, object.velocity, object.force / object.mass};
    std::vector<Object*> all{&object};
    object.update(all);
    CHECK(object.center.x() == Catch::Approx(1.5f / 30.0f).margin(1e-5f));
    CHECK(object.velocity.x() == Catch::Approx(1.5f).margin(1e-5f));

    // Constant acceleration from force/mass is integrated by the selected solver.
    object.velocity = Eigen::Vector3f::Zero();
    object.force    = Eigen::Vector3f(3.0f * object.mass, 0.0f, 0.0f);
    object.prev_state =
        KineticState{object.center, object.velocity, object.force / object.mass};
    const float before = object.center.x();
    object.update(all);
    CHECK(object.center.x() == Catch::Approx(before).margin(1e-5f)); // forward Euler
    CHECK(object.velocity.x() == Catch::Approx(3.0f / 30.0f).margin(1e-5f));

    time_step = saved_time_step;
}
