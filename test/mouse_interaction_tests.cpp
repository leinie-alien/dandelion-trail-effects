#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_amalgamated.hpp>
#include <Eigen/Core>
#include <Eigen/Geometry>

#include "../src/scene/camera.h"
#include "../src/scene/group.h"
#include "../src/scene/object.h"
#include "../src/scene/scene.h"
#include "../src/trail/particle/particle_trail.hpp"
#include "../src/trail/ribbon/ribbon_trail.hpp"
#include "../src/trail/source/mouse_trail_source.hpp"
#include "../src/trail/source/object_drag_controller.hpp"
#include "../src/trail/source/object_trail_source.hpp"
#include "../src/trail/source/viewport_math.hpp"

namespace
{
constexpr float kViewportWidth  = 1000.0f;
constexpr float kViewportHeight = 800.0f;
constexpr float kDt             = 1.0f / 60.0f;

void fill_cube_mesh(Object& object, float half = 0.4f)
{
    object.mesh.positions.clear();
    object.mesh.faces.clear();
    for (int z = -1; z <= 1; z += 2) {
        for (int y = -1; y <= 1; y += 2) {
            for (int x = -1; x <= 1; x += 2) {
                object.mesh.positions.emplace_back(x * half, y * half, z * half);
            }
        }
    }
    auto add_quad = [&object](unsigned int a, unsigned int b, unsigned int c, unsigned int d) {
        object.mesh.faces.push_back({a, b, c});
        object.mesh.faces.push_back({a, c, d});
    };
    // vertex index = (z+1)/2*4 + (y+1)/2*2 + (x+1)/2
    add_quad(0, 1, 3, 2); // -z
    add_quad(4, 6, 7, 5); // +z
    add_quad(0, 4, 5, 1); // -y
    add_quad(2, 3, 7, 6); // +y
    add_quad(0, 2, 6, 4); // -x
    add_quad(1, 5, 7, 3); // +x
    object.mesh.modified = true;
}

Object* add_cube_object(Scene& scene, const std::string& name)
{
    if (scene.groups.empty()) {
        scene.groups.push_back(std::make_unique<Group>("test_group"));
    }
    scene.groups.back()->objects.push_back(std::make_unique<Object>(name));
    Object* object = scene.groups.back()->objects.back().get();
    fill_cube_mesh(*object);
    return object;
}

Camera make_camera()
{
    return Camera(Eigen::Vector3f(0.0f, 0.0f, 5.0f), Eigen::Vector3f(0.0f, 0.0f, 0.0f), 0.1f,
                  100.0f, 45.0f, kViewportWidth / kViewportHeight);
}

MouseViewportInput make_mouse_input(float x, float y, bool in_viewport = true)
{
    MouseViewportInput input;
    input.viewport_width  = kViewportWidth;
    input.viewport_height = kViewportHeight;
    input.mouse_x         = x;
    input.mouse_y         = y;
    input.in_viewport     = in_viewport;
    return input;
}

Eigen::Vector2f project_to_viewport(Camera& camera, const Eigen::Vector3f& world,
                                    float width, float height)
{
    Eigen::Matrix4f view = camera.view();
    Eigen::Matrix4f proj = camera.projection();
    Eigen::Vector4f clip = proj * (view * world.homogeneous());
    const Eigen::Vector3f ndc = clip.head<3>() / clip.w();
    return Eigen::Vector2f((ndc.x() + 1.0f) * 0.5f * width,
                           (1.0f - ndc.y()) * 0.5f * height);
}
} // namespace

TEST_CASE("Viewport ray and reference plane round-trip to the same pixel", "[mouse-input]")
{
    Camera camera = make_camera();
    Ray    ray;
    REQUIRE(viewport_math::make_viewport_ray(
        camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f, ray));
    CHECK(ray.origin.isApprox(camera.position, 1e-5f));
    CHECK(ray.direction.isApprox(Eigen::Vector3f(0.0f, 0.0f, -1.0f), 1e-5f));
    CHECK(ray.direction.norm() == Catch::Approx(1.0f).margin(1e-5f));

    Ray right_ray;
    REQUIRE(viewport_math::make_viewport_ray(
        camera, kViewportWidth, kViewportHeight, 700.0f, 400.0f, right_ray));
    CHECK(right_ray.direction.x() > 0.0f);
    CHECK(std::abs(right_ray.direction.y()) < 1e-5f);
    Ray top_ray;
    REQUIRE(viewport_math::make_viewport_ray(
        camera, kViewportWidth, kViewportHeight, 500.0f, 200.0f, top_ray));
    CHECK(top_ray.direction.y() > 0.0f);
    CHECK(std::abs(top_ray.direction.x()) < 1e-5f);

    // 鼠标像素 → 相机参考平面世界点 → 投影回屏幕，应与原像素一致。
    for (const Eigen::Vector2f pixel : {Eigen::Vector2f(500.0f, 400.0f),
                                        Eigen::Vector2f(123.0f, 678.0f),
                                        Eigen::Vector2f(860.0f, 90.0f)}) {
        Eigen::Vector3f world;
        REQUIRE(viewport_math::mouse_to_camera_plane(
            camera, kViewportWidth, kViewportHeight, pixel.x(), pixel.y(), world));
        REQUIRE(world.z() == Catch::Approx(0.0f).margin(1e-4f));
        const Eigen::Vector2f reprojected =
            project_to_viewport(camera, world, kViewportWidth, kViewportHeight);
        CHECK(reprojected.x() == Catch::Approx(pixel.x()).margin(0.05f));
        CHECK(reprojected.y() == Catch::Approx(pixel.y()).margin(0.05f));
        // 世界点必须位于相机射线方向上。
        const Eigen::Vector3f to_point = (world - camera.position).normalized();
        Ray pixel_ray;
        REQUIRE(viewport_math::make_viewport_ray(
            camera, kViewportWidth, kViewportHeight, pixel.x(), pixel.y(), pixel_ray));
        CHECK(to_point.dot(pixel_ray.direction) > 0.9999f);
    }

    Ray invalid;
    CHECK_FALSE(viewport_math::make_viewport_ray(camera, 0.0f, kViewportHeight, 1.0f, 1.0f, invalid));
    CHECK_FALSE(viewport_math::make_viewport_ray(camera, kViewportWidth, kViewportHeight,
                                                 std::nanf(""), 1.0f, invalid));

    Eigen::Vector3f hit;
    REQUIRE(viewport_math::intersect_ray_plane(
        ray, Eigen::Vector3f(0.0f, 0.0f, 0.0f), Eigen::Vector3f(0.0f, 0.0f, 1.0f), hit));
    CHECK(hit.isApprox(Eigen::Vector3f(0.0f, 0.0f, 0.0f), 1e-5f));
    // 平行射线与平面无交点。
    Ray parallel{{0.0f, 0.0f, 5.0f}, {1.0f, 0.0f, 0.0f}};
    CHECK_FALSE(viewport_math::intersect_ray_plane(
        parallel, Eigen::Vector3f::Zero(), Eigen::Vector3f(0.0f, 0.0f, 1.0f), hit));
}

TEST_CASE("Ray-object intersection respects object transform", "[mouse-input]")
{
    Scene   scene;
    Object* cube = add_cube_object(scene, "Cube");
    Camera  camera = make_camera();
    Ray     center_ray;
    REQUIRE(viewport_math::make_viewport_ray(
        camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f, center_ray));

    Eigen::Vector3f hit;
    REQUIRE(viewport_math::intersect_ray_object(center_ray, *cube, hit));
    CHECK(hit.x() == Catch::Approx(0.0f).margin(1e-4f));
    CHECK(hit.y() == Catch::Approx(0.0f).margin(1e-4f));
    CHECK(hit.z() == Catch::Approx(0.4f).margin(1e-4f));

    // 平移 + 缩放 + 旋转后的局部坐标仍位于立方体表面。
    cube->center  = Eigen::Vector3f(0.3f, -0.1f, 0.0f);
    cube->scaling = Eigen::Vector3f(1.5f, 0.8f, 1.2f);
    cube->rotation =
        Eigen::Quaternionf(Eigen::AngleAxisf(0.6f, Eigen::Vector3f::UnitY()));
    const Eigen::Vector3f ray_origin(0.0f, 0.0f, 5.0f);
    Ray toward_center{ray_origin,
                      (Eigen::Vector3f(0.3f, -0.1f, 0.0f) - ray_origin).normalized()};
    REQUIRE(viewport_math::intersect_ray_object(toward_center, *cube, hit));
    REQUIRE(hit.allFinite());
    const Eigen::Vector4f local_h =
        cube->model().inverse() * Eigen::Vector4f(hit.x(), hit.y(), hit.z(), 1.0f);
    const Eigen::Vector3f local = local_h.head<3>() / local_h.w();
    CHECK(local.cwiseAbs().maxCoeff() == Catch::Approx(0.4f).margin(1e-3f));

    Ray miss{{0.0f, 0.0f, 5.0f}, Eigen::Vector3f(1.0f, 1.0f, 0.0f).normalized()};
    CHECK_FALSE(viewport_math::intersect_ray_object(miss, *cube, hit));
    Camera far_camera = Camera(Eigen::Vector3f(0.0f, 0.0f, 5.0f),
                               Eigen::Vector3f(5.0f, 5.0f, 20.0f), 0.1f, 100.0f, 45.0f,
                               kViewportWidth / kViewportHeight);
    Ray away_ray;
    REQUIRE(viewport_math::make_viewport_ray(
        far_camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f, away_ray));
    CHECK_FALSE(viewport_math::intersect_ray_object(away_ray, *cube, hit));
}

TEST_CASE("ObjectDragController preserves pick offset and moves parallel to view plane",
          "[mouse-input]")
{
    Scene   scene;
    Object* cube = add_cube_object(scene, "Cube");
    cube->velocity = Eigen::Vector3f(1.0f, 2.0f, 3.0f);
    cube->force    = Eigen::Vector3f(4.0f, 5.0f, 6.0f);
    cube->mass     = 1.0f;
    Camera camera  = make_camera();

    ObjectDragController drag;
    REQUIRE(drag.begin(scene, cube->id, camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f));
    CHECK(drag.active());
    CHECK(drag.object_id() == cube->id);
    CHECK(cube->velocity.isZero(1e-6f));
    CHECK(cube->force.isZero(1e-6f));
    CHECK(drag.plane_normal().isApprox(Eigen::Vector3f(0.0f, 0.0f, -1.0f), 1e-5f));
    CHECK(drag.plane_point().isApprox(Eigen::Vector3f(0.0f, 0.0f, 0.4f), 1e-4f));
    const Eigen::Vector3f initial_offset = cube->center - drag.plane_point();
    CHECK(initial_offset.isApprox(Eigen::Vector3f(0.0f, 0.0f, -0.4f), 1e-4f));
    CHECK(drag.initial_offset().isApprox(initial_offset, 1e-4f));

    // 同一像素更新：物体不应跳到鼠标位置。
    REQUIRE(drag.update(scene, camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f));
    CHECK(cube->center.isApprox(Eigen::Vector3f(0.0f, 0.0f, 0.0f), 1e-4f));

    // 移动鼠标：center = 视平面交点 + 初始偏移，且沿相机视平面平行移动。
    REQUIRE(drag.update(scene, camera, kViewportWidth, kViewportHeight, 650.0f, 300.0f));
    Ray ray;
    REQUIRE(viewport_math::make_viewport_ray(
        camera, kViewportWidth, kViewportHeight, 650.0f, 300.0f, ray));
    Eigen::Vector3f plane_hit;
    REQUIRE(viewport_math::intersect_ray_plane(
        ray, drag.plane_point(), drag.plane_normal(), plane_hit));
    CHECK(cube->center.isApprox(plane_hit + initial_offset, 1e-4f));
    CHECK((cube->center - plane_hit).isApprox(initial_offset, 1e-4f));
    CHECK(cube->center.z() == Catch::Approx(0.0f).margin(1e-4f));
    CHECK(cube->center.x() > 0.0f);
    CHECK(cube->center.y() > 0.0f);
    CHECK(cube->velocity.isZero(1e-6f));
    CHECK(cube->force.isZero(1e-6f));

    drag.cancel();
    CHECK_FALSE(drag.active());
    const Eigen::Vector3f last_center = cube->center;
    CHECK_FALSE(drag.update(scene, camera, kViewportWidth, kViewportHeight, 700.0f, 400.0f));
    CHECK(cube->center.isApprox(last_center, 1e-6f));

    // 未点中目标物体时不会开始拖拽。
    CHECK_FALSE(drag.begin(scene, cube->id, camera, kViewportWidth, kViewportHeight, 10.0f, 10.0f));
    CHECK_FALSE(drag.active());
    CHECK_FALSE(drag.begin(scene, kInvalidObjectId, camera, kViewportWidth, kViewportHeight,
                           500.0f, 400.0f));

    // 拖拽中目标被删除：自动取消且不崩溃。
    cube->center = Eigen::Vector3f::Zero();
    REQUIRE(drag.begin(scene, cube->id, camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f));
    scene.groups.clear();
    CHECK_FALSE(drag.update(scene, camera, kViewportWidth, kViewportHeight, 600.0f, 400.0f));
    CHECK_FALSE(drag.active());
}

TEST_CASE("MouseTrailSource maps cursor to world plane and stops when stationary", "[mouse-input]")
{
    Camera camera = make_camera();
    MouseTrailSource source;
    REQUIRE(source.get_config().enabled);

    // 首次进入：只建立锚点，不发射。
    const auto first = source.sample(kDt, camera, make_mouse_input(500.0f, 400.0f));
    CHECK(first.position_valid);
    CHECK_FALSE(first.emitting);
    CHECK(first.position.isApprox(Eigen::Vector3f(0.0f, 0.0f, 0.0f), 1e-4f));

    // 静止鼠标：不发射。
    for (int i = 0; i < 10; ++i) {
        const auto still = source.sample(kDt, camera, make_mouse_input(500.0f, 400.0f));
        CHECK(still.position_valid);
        CHECK_FALSE(still.emitting);
        CHECK(still.speed == Catch::Approx(0.0f).margin(1e-6f));
    }

    // 向右移动：发射并估计速度/方向，位置在相机参考平面上。
    float x = 500.0f;
    MouseTrailSample moving;
    for (int i = 0; i < 20; ++i) {
        x += 8.0f;
        moving = source.sample(kDt, camera, make_mouse_input(x, 400.0f));
    }
    REQUIRE(moving.position_valid);
    CHECK(moving.emitting);
    CHECK(moving.position.z() == Catch::Approx(0.0f).margin(1e-4f));
    CHECK(moving.position.x() > 0.0f);
    CHECK(moving.velocity.x() > 0.0f);
    CHECK(moving.motion_direction.x() > 0.99f);
    CHECK(moving.speed > 0.0f);
    CHECK(moving.position.isApprox(source.current_position(), 1e-5f));

    Eigen::Vector3f queried;
    REQUIRE(source.query_position(camera, make_mouse_input(x, 400.0f), queried));
    CHECK(queried.isApprox(moving.position, 1e-4f));

    // 鼠标停下：立即停止发射，已有拖尾由算法按生命周期淡出。
    const auto stopped = source.sample(kDt, camera, make_mouse_input(x, 400.0f));
    CHECK_FALSE(stopped.emitting);
    CHECK(stopped.speed == Catch::Approx(0.0f).margin(1e-6f));
    CHECK(stopped.position.isApprox(moving.position, 1e-5f));

    // Enable Trail 关闭时移动也不发射，但仍更新位置。
    source.set_config(MouseCursorConfig{false, 1e-4f});
    const auto disabled = source.sample(kDt, camera, make_mouse_input(x + 20.0f, 400.0f));
    CHECK(disabled.position_valid);
    CHECK_FALSE(disabled.emitting);
    CHECK(disabled.position.x() > moving.position.x());

    // 光标离开视口（GUI/窗口外）：不发射且位置无效。
    source.set_config(MouseCursorConfig{true, 1e-4f});
    source.observe(camera, make_mouse_input(x + 20.0f, 400.0f, false));
    const auto outside = source.sample(kDt, camera, make_mouse_input(x + 20.0f, 400.0f, false));
    CHECK_FALSE(outside.position_valid);
    CHECK_FALSE(outside.emitting);
}

TEST_CASE("MouseTrailSource drives trails, breaks on re-entry, and handles camera changes",
          "[mouse-input]")
{
    Camera camera = make_camera();
    MouseTrailSource source;

    RibbonConfig ribbon_config;
    ribbon_config.lifetime               = 1.0f;
    ribbon_config.sample_distance        = 0.02f;
    ribbon_config.smoothing_subdivisions = 0;
    RibbonTrail ribbon(ribbon_config);

    ParticleConfig particle_config;
    particle_config.emit_rate     = 120.0f;
    particle_config.lifetime      = 0.8f;
    particle_config.initial_speed = 0.0f;
    particle_config.gravity       = Eigen::Vector3f::Zero();
    ParticleTrail particles(particle_config);

    auto advance = [&](const MouseViewportInput& input) {
        source.observe(camera, input);
        bool restarted = false;
        TrailUpdateContext context;
        // 与 PreviewRenderer 相同：固定 60Hz 单步推进。
        const float dt = kDt;
        context        = source.build_context(dt, camera, input);
        restarted      = source.consume_restart();
        if (restarted) ribbon.clear();
        particles.update(context);
        ribbon.update(context);
        return restarted;
    };

    // 画一条水平线 + 圆弧（自由轨迹）。
    for (int i = 0; i <= 25; ++i) {
        advance(make_mouse_input(300.0f + i * 10.0f, 400.0f));
    }
    for (int i = 1; i <= 30; ++i) {
        const float angle = static_cast<float>(i) * 0.2f;
        advance(make_mouse_input(550.0f + 120.0f * std::cos(angle),
                                 300.0f + 100.0f * std::sin(angle)));
    }
    REQUIRE_FALSE(ribbon.get_mesh_data().positions.empty());
    REQUIRE_FALSE(particles.get_particles().empty());
    const auto& mesh = ribbon.get_mesh_data();
    CHECK(mesh.positions.size() == mesh.uvs.size());
    CHECK(mesh.positions.size() == mesh.colors.size());
    CHECK(mesh.indices.size() % 3 == 0);
    for (unsigned int index : mesh.indices) CHECK(index < mesh.positions.size());
    // 头部与最新鼠标世界位置一致。
    const Eigen::Vector3f head_center =
        (mesh.positions[mesh.positions.size() - 2] + mesh.positions.back()) * 0.5f;
    CHECK((head_center - source.current_position()).norm() < 1e-3f);

    // 鼠标离开视口：旧拖尾继续淡出（不立即清空，也不新增）。
    const std::size_t vertices_before_leave = mesh.positions.size();
    for (int i = 0; i < 6; ++i) {
        advance(make_mouse_input(670.0f, 200.0f, false));
    }
    CHECK(ribbon.get_mesh_data().positions.size() <= vertices_before_leave);
    CHECK_FALSE(ribbon.get_mesh_data().positions.empty());

    // 在视口另一侧重新进入：首帧仅建立锚点并请求断开旧 Ribbon，不产生跨屏连线。
    const Eigen::Vector2f reentry_pixel(900.0f, 120.0f);
    const bool restarted = advance(make_mouse_input(reentry_pixel.x(), reentry_pixel.y(), true));
    CHECK(restarted);
    CHECK(ribbon.get_mesh_data().positions.empty());
    // 继续移动：新轨迹只出现在新位置附近，不与旧轨迹相连。
    const Eigen::Vector3f reentry_world = source.current_position();
    for (int i = 1; i <= 10; ++i) {
        advance(make_mouse_input(reentry_pixel.x() + i * 6.0f, reentry_pixel.y(), true));
    }
    REQUIRE_FALSE(ribbon.get_mesh_data().positions.empty());
    float max_distance_from_reentry = 0.0f;
    for (const auto& p : ribbon.get_mesh_data().positions) {
        max_distance_from_reentry =
            std::max(max_distance_from_reentry, (p - reentry_world).norm());
    }
    CHECK(max_distance_from_reentry < 1.0f);

    // 等待超过寿命后旧轨迹完全消散（鼠标保持静止）。
    const MouseViewportInput rest_input =
        make_mouse_input(reentry_pixel.x() + 60.0f, reentry_pixel.y(), true);
    for (int i = 0; i < 90; ++i) {
        advance(rest_input);
    }
    CHECK(ribbon.get_mesh_data().positions.empty());
    CHECK(particles.get_particles().empty());

    // 相机变化（旋转/缩放）即使鼠标不动也断开旧轨迹，不发射。
    for (int i = 0; i < 20; ++i) {
        advance(make_mouse_input(400.0f + i * 8.0f, 400.0f, true));
    }
    REQUIRE_FALSE(ribbon.get_mesh_data().positions.empty());
    camera.position = Eigen::Vector3f(1.5f, 1.0f, 5.0f);
    const bool camera_restart = advance(make_mouse_input(552.0f, 400.0f, true));
    CHECK(camera_restart);
    CHECK(ribbon.get_mesh_data().positions.empty());
    const auto after_camera = source.sample(kDt, camera, make_mouse_input(552.0f, 400.0f, true));
    CHECK_FALSE(after_camera.emitting);
}

TEST_CASE("Mouse drag and ObjectTrailSource drive a continuous trail that drains after release",
          "[mouse-input]")
{
    Scene   scene;
    Object* cube = add_cube_object(scene, "Cube");
    Camera  camera = make_camera();
    ObjectTrailSource source;
    ObjectTrailSourceConfig config;
    config.target_object_id = cube->id;
    config.enabled          = true;
    source.set_config(config);

    RibbonConfig ribbon_config;
    ribbon_config.lifetime               = 1.0f;
    ribbon_config.sample_distance        = 0.02f;
    ribbon_config.smoothing_subdivisions = 0;
    RibbonTrail ribbon(ribbon_config);

    ParticleConfig particle_config;
    particle_config.emit_rate     = 120.0f;
    particle_config.lifetime      = 0.8f;
    particle_config.initial_speed = 0.0f;
    particle_config.gravity       = Eigen::Vector3f::Zero();
    ParticleTrail particles(particle_config);

    ObjectDragController drag;
    REQUIRE(drag.begin(scene, cube->id, camera, kViewportWidth, kViewportHeight, 500.0f, 400.0f));
    {   // 首次采样仅建立物体锚点，避免把拖拽开始瞬间当成位移。
        const TrailUpdateContext anchor = source.build_context(kDt, scene, camera.position);
        CHECK_FALSE(anchor.emitting);
    }
    for (int i = 1; i <= 30; ++i) {
        const float mx = 500.0f + i * 6.0f;
        const float my = 400.0f + std::sin(static_cast<float>(i) * 0.25f) * 40.0f;
        REQUIRE(drag.update(scene, camera, kViewportWidth, kViewportHeight, mx, my));
        const TrailUpdateContext context = source.build_context(kDt, scene, camera.position);
        CHECK(context.emitting);
        particles.update(context);
        ribbon.update(context);
    }
    REQUIRE_FALSE(ribbon.get_mesh_data().positions.empty());
    REQUIRE_FALSE(particles.get_particles().empty());
    const Eigen::Vector3f object_after_drag = cube->center;
    CHECK(cube->velocity.isZero(1e-6f));
    CHECK(cube->force.isZero(1e-6f));
    const auto& mesh = ribbon.get_mesh_data();
    const Eigen::Vector3f head_center =
        (mesh.positions[mesh.positions.size() - 2] + mesh.positions.back()) * 0.5f;
    CHECK((head_center - cube->center).norm() < 1e-3f);

    // 松开鼠标：物体静止，不再发射，拖尾在寿命内自然消散。
    drag.cancel();
    const auto& before_drain = particles.get_particles().size();
    for (int i = 0; i < 20; ++i) {
        const TrailUpdateContext context = source.build_context(kDt, scene, camera.position);
        CHECK_FALSE(context.emitting);
        particles.update(context);
        ribbon.update(context);
        CHECK(particles.get_particles().size() <= before_drain);
    }
    CHECK(cube->center.isApprox(object_after_drag, 1e-6f));
    for (int i = 0; i < 90; ++i) {
        const TrailUpdateContext context = source.build_context(kDt, scene, camera.position);
        CHECK_FALSE(context.emitting);
        particles.update(context);
        ribbon.update(context);
    }
    CHECK(ribbon.get_mesh_data().positions.empty());
    CHECK(particles.get_particles().empty());
}
