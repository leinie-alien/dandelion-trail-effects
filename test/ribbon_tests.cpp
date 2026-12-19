#include <cmath>
#include <cstddef>

#include <catch2/catch_amalgamated.hpp>

#include <Eigen/Core>

#include "../src/trail/ribbon/ribbon_trail.hpp"

/*!
 * \file test/ribbon_tests.cpp
 * \ingroup trail
 * \~chinese
 * \brief 条带拖尾（成员 A）的单元测试。
 *
 * 说明：
 * - 所有用例都使用“显式配置”，不依赖 RibbonConfig 的默认值，避免以后调默认参数导致用例变脆；
 * - 每个 TEST_CASE 前面都注明它在验证什么需求/不变量；
 * - 这里只测试 CPU 数据生成（网格、生命周期、采样），渲染由 C 的 TrailRenderer 负责。
 */

using Eigen::Vector3f;

namespace
{
/*! \~chinese 构造一个稳定的上下文：相机固定在 (0,2,6)，只改变 dt / 发射点 / 是否发射。 */
TrailUpdateContext make_context(float dt, const Vector3f& emitter, bool emitting)
{
    TrailUpdateContext ctx;
    ctx.dt               = dt;
    ctx.emitter_position = emitter;
    ctx.camera_position  = Vector3f(0.0f, 2.0f, 6.0f);
    ctx.emitting         = emitting;
    return ctx;
}

/*!
 * \~chinese
 * \brief 检查 RibbonMeshData 的全部不变量（docs/INTERFACE.md 的公共约定）。
 *
 * - positions / uvs / colors 等长；
 * - indices 是 3 的倍数，且每个索引都指向已存在的顶点；
 * - 所有位置 / UV 都是有限值（没有 NaN / inf）；
 * - 颜色 RGBA 各分量都在 [0,1] 内。
 */
void check_mesh_invariants(const RibbonMeshData& mesh)
{
    CHECK(mesh.positions.size() == mesh.uvs.size());
    CHECK(mesh.positions.size() == mesh.colors.size());
    CHECK(mesh.indices.size() % 3u == 0u);

    for (const unsigned int index: mesh.indices)
        CHECK(index < mesh.positions.size());

    for (const Eigen::Vector3f& position: mesh.positions)
        CHECK(position.allFinite());

    for (const Eigen::Vector2f& uv: mesh.uvs)
        CHECK(uv.allFinite());

    for (const Eigen::Vector4f& color: mesh.colors) {
        CHECK(color.x() >= 0.0f);
        CHECK(color.x() <= 1.0f);
        CHECK(color.y() >= 0.0f);
        CHECK(color.y() <= 1.0f);
        CHECK(color.z() >= 0.0f);
        CHECK(color.z() <= 1.0f);
        CHECK(color.w() >= 0.0f);
        CHECK(color.w() <= 1.0f);
    }
}
} // namespace

// -----------------------------------------------------------------------------
// 空状态与 clear
// -----------------------------------------------------------------------------

// 验证：刚构造时为空；clear() 幂等（连续调用多次不崩溃），之后仍为空。
TEST_CASE("RibbonTrail empty and clear idempotent", "[ribbon]")
{
    RibbonTrail trail;

    CHECK(trail.get_mesh_data().positions.empty());
    CHECK(trail.get_mesh_data().uvs.empty());
    CHECK(trail.get_mesh_data().colors.empty());
    CHECK(trail.get_mesh_data().indices.empty());

    trail.clear();
    trail.clear();
    trail.clear();

    CHECK(trail.get_mesh_data().positions.empty());
    CHECK(trail.get_mesh_data().indices.empty());
}

TEST_CASE("RibbonTrail refreshes camera facing mesh while paused", "[ribbon]")
{
    RibbonConfig config;
    config.camera_facing = true;
    config.width_start = 0.2f;
    config.width_end = 0.2f;
    config.lifetime = 1.0f;
    config.fade_time = 1.0f;
    RibbonTrail trail(config);
    trail.update(make_context(0.1f, Vector3f(0.0f, 0.0f, 0.0f), true));
    trail.update(make_context(0.1f, Vector3f(1.0f, 0.0f, 0.0f), true));
    REQUIRE_FALSE(trail.get_mesh_data().positions.empty());
    const auto before = trail.get_mesh_data().positions;
    const auto before_colors = trail.get_mesh_data().colors;
    const auto before_indices = trail.get_mesh_data().indices;
    auto paused = make_context(0.0f, Vector3f(5.0f, 0.0f, 0.0f), true);
    paused.camera_position = Vector3f(0.0f, 6.0f, 0.0f);
    trail.update(paused);
    CHECK(trail.get_mesh_data().positions.size() == before.size());
    CHECK(trail.get_mesh_data().indices == before_indices);
    for (std::size_t i = 0; i < before.size(); i += 2) {
        const Vector3f old_center = (before[i] + before[i + 1]) * 0.5f;
        const Vector3f new_center = (trail.get_mesh_data().positions[i] +
                                     trail.get_mesh_data().positions[i + 1]) * 0.5f;
        CHECK((new_center - old_center).norm() < 1e-5f);
        CHECK(trail.get_mesh_data().colors[i].w() == Catch::Approx(before_colors[i].w()));
    }
    CHECK((trail.get_mesh_data().positions.front() - before.front()).norm() > 0.01f);
    check_mesh_invariants(trail.get_mesh_data());

    // 正时间仍能正常采样、推进年龄并淘汰过期样本。
    trail.update(make_context(0.1f, Vector3f(2.0f, 0.0f, 0.0f), true));
    REQUIRE(trail.get_mesh_data().positions.size() > before.size());
    CHECK(trail.get_mesh_data().colors.front().w() < before_colors.front().w());
    trail.update(make_context(1.1f, Vector3f(3.0f, 0.0f, 0.0f), false));
    CHECK(trail.get_mesh_data().positions.empty());
    CHECK(trail.get_mesh_data().indices.empty());
}

// 验证：clear() 清掉已有网格之后，仍然可以继续正常生成条带（不是一次性失效）。
TEST_CASE("RibbonTrail clear resets mesh but keeps working", "[ribbon]")
{
    RibbonTrail trail;
    for (int i = 0; i < 20; ++i) {
        trail.update(make_context(
            0.02f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), true
        ));
    }
    REQUIRE_FALSE(trail.get_mesh_data().positions.empty());

    trail.clear();
    CHECK(trail.get_mesh_data().positions.empty());
    CHECK(trail.get_mesh_data().indices.empty());

    for (int i = 0; i < 20; ++i) {
        trail.update(make_context(
            0.02f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), true
        ));
    }
    CHECK_FALSE(trail.get_mesh_data().positions.empty());
    check_mesh_invariants(trail.get_mesh_data());
}

// -----------------------------------------------------------------------------
// dt 守卫
// -----------------------------------------------------------------------------

// 验证：dt <= 0 时不推进年龄、不采样、不改变已有输出（防止负时间让年龄倒退）。
TEST_CASE("RibbonTrail ignores non-positive dt", "[ribbon]")
{
    RibbonTrail trail;
    for (int i = 0; i < 12; ++i) {
        trail.update(make_context(
            1.0f / 60.0f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), true
        ));
    }
    REQUIRE_FALSE(trail.get_mesh_data().positions.empty());
    const std::size_t vertex_count = trail.get_mesh_data().positions.size();

    trail.update(make_context(0.0f, Vector3f(5.0f, 0.0f, 0.0f), true));
    trail.update(make_context(-1.0f / 60.0f, Vector3f(6.0f, 0.0f, 0.0f), true));

    CHECK(trail.get_mesh_data().positions.size() == vertex_count);
}

// -----------------------------------------------------------------------------
// 配置安全夹取
// -----------------------------------------------------------------------------

// 验证：非法的配置（零寿命、零上限、负距离、越界透明度等）会被夹取/回退成安全值，
//       构造后仍能安全运行。
TEST_CASE("RibbonTrail sanitizes illegal config", "[ribbon]")
{
    RibbonConfig config;
    config.lifetime        = 0.0f;   // 非法：寿命必须 > 0
    config.max_samples     = 0;      // 非法：至少 2 个样本
    config.sample_distance = -1.0f;  // 非法：距离不能为负
    config.sample_angle    = -1.0f;  // 非法：角度必须 > 0
    config.width_start     = -2.0f;  // 非法：宽度不能为负
    config.fade_time       = -1.0f;  // 非法：时长不能为负
    config.opacity         = 5.0f;   // 越界：不透明度应在 [0,1]

    RibbonTrail trail(config);
    const RibbonConfig& safe = trail.get_config();

    CHECK(safe.lifetime > 0.0f);
    CHECK(safe.max_samples >= 2u);
    CHECK(safe.sample_distance >= 0.0f);
    CHECK(safe.sample_angle > 0.0f);
    CHECK(safe.width_start >= 0.0f);
    CHECK(safe.fade_time >= 0.0f);
    CHECK(safe.opacity >= 0.0f);
    CHECK(safe.opacity <= 1.0f);
}

// -----------------------------------------------------------------------------
// 采样：距离阈值与自适应转角
// -----------------------------------------------------------------------------

// 验证：静止发射点不会每帧重复采样（只有 1 个点、构不成条带）；
//       移动超过 sample_distance 才会产生新样本。
TEST_CASE("RibbonTrail samples by distance", "[ribbon]")
{
    RibbonConfig config;
    config.sample_distance  = 0.1f;
    config.adaptive_sampling = false;

    RibbonTrail trail(config);

    // ❶ 发射点静止 10 帧 → 只有一个样本 → 少于 2 个点，网格为空。
    for (int i = 0; i < 10; ++i)
        trail.update(make_context(1.0f / 60.0f, Vector3f::Zero(), true));
    CHECK(trail.get_mesh_data().positions.empty());

    // ❷ 每帧走 0.05（小于 0.1）：第 2、4 帧各采一个点；4 帧后形成条带。
    for (int i = 1; i <= 4; ++i) {
        trail.update(make_context(
            1.0f / 60.0f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), true
        ));
    }
    CHECK_FALSE(trail.get_mesh_data().positions.empty());
    check_mesh_invariants(trail.get_mesh_data());
}

// 验证（加分项：曲率自适应采样）：急转弯处即使距离没到阈值也会插点，
//       所以同一段“转角路径”下，自适应模式产生的顶点数 > 关闭时。
TEST_CASE("RibbonTrail adaptive sampling inserts extra samples at turns", "[ribbon]")
{
    // 路径：先走一段 +x（距离足够产生第二个样本），随后 90° 转向 +y，
    // 每步位移 0.05 小于 sample_distance(0.1)，只有自适应模式会在拐角处插点。
    const Vector3f path[] = {
        Vector3f(0.00f, 0.00f, 0.0f),
        Vector3f(0.10f, 0.00f, 0.0f),
        Vector3f(0.10f, 0.05f, 0.0f),
        Vector3f(0.10f, 0.10f, 0.0f),
        Vector3f(0.05f, 0.10f, 0.0f),
    };

    RibbonConfig off;
    off.sample_distance   = 0.1f;
    off.adaptive_sampling = false;

    RibbonConfig on = off;
    on.adaptive_sampling = true;

    RibbonTrail trail_off(off);
    RibbonTrail trail_on(on);
    for (const Vector3f& position: path) {
        trail_off.update(make_context(0.02f, position, true));
        trail_on.update(make_context(0.02f, position, true));
    }

    CHECK(trail_on.get_mesh_data().positions.size()
          > trail_off.get_mesh_data().positions.size());
    check_mesh_invariants(trail_on.get_mesh_data());
}

// -----------------------------------------------------------------------------
// 网格结构
// -----------------------------------------------------------------------------

// 验证：连续移动时能生成合法的三角形带网格；
//       顶点数为偶数（每个样本 2 个顶点），三角形数 = 顶点数 - 2。
TEST_CASE("RibbonTrail produces valid triangle strip mesh", "[ribbon]")
{
    RibbonTrail trail;
    for (int i = 0; i < 40; ++i) {
        const float t = static_cast<float>(i);
        trail.update(make_context(
            1.0f / 60.0f,
            Vector3f(0.03f * t, 0.20f * std::sin(0.20f * t), 0.10f * t), true
        ));
    }

    const RibbonMeshData& mesh = trail.get_mesh_data();
    REQUIRE(mesh.positions.size() >= 4);

    check_mesh_invariants(mesh);

    // 每个样本 2 个顶点 → 顶点数必为偶数；n 个样本产生 2(n-1) 个三角形。
    CHECK(mesh.positions.size() % 2u == 0u);
    CHECK(mesh.indices.size() / 3u == mesh.positions.size() - 2u);

    // 透明度应随年龄增大而减小：最老的尾端顶点 alpha <= 最新的头端顶点 alpha。
    CHECK(mesh.colors.front().w() <= mesh.colors.back().w());
}

// -----------------------------------------------------------------------------
// 生命周期
// -----------------------------------------------------------------------------

// 验证：停止发射后不会“瞬间清空”——已有数据还在，但继续衰减；
//       经过超过寿命的时间后，所有样本过期，网格自然变空。
TEST_CASE("RibbonTrail fades out and expires after emitting stops", "[ribbon]")
{
    RibbonTrail trail;
    for (int i = 0; i < 30; ++i) {
        trail.update(make_context(
            0.05f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), true
        ));
    }
    REQUIRE_FALSE(trail.get_mesh_data().positions.empty());

    // 停止发射后立刻再走一帧：网格还在（没有立刻被清空）。
    trail.update(make_context(0.02f, Vector3f(50.0f, 0.0f, 0.0f), false));
    CHECK_FALSE(trail.get_mesh_data().positions.empty());

    // 再推进超过寿命的时间，所有样本过期 → 四个数组全部为空。
    for (int i = 0; i < 100; ++i)
        trail.update(make_context(0.05f, Vector3f(50.0f, 0.0f, 0.0f), false));

    CHECK(trail.get_mesh_data().positions.empty());
    CHECK(trail.get_mesh_data().uvs.empty());
    CHECK(trail.get_mesh_data().colors.empty());
    CHECK(trail.get_mesh_data().indices.empty());
}

// 验证：初始为空且 emitting=false 时，无论推进多少帧都不会产生任何几何数据。
TEST_CASE("RibbonTrail stays empty when not emitting", "[ribbon]")
{
    RibbonTrail trail;
    for (int i = 0; i < 20; ++i) {
        trail.update(make_context(
            0.02f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), false
        ));
    }
    CHECK(trail.get_mesh_data().positions.empty());
    CHECK(trail.get_mesh_data().indices.empty());
}

// -----------------------------------------------------------------------------
// 样本上限
// -----------------------------------------------------------------------------

// 验证：样本数量被 max_samples 严格限制（顶点 <= 2 × max_samples），
//       防止长时间运行/卡顿后顶点数爆炸。
TEST_CASE("RibbonTrail respects max_samples", "[ribbon]")
{
    RibbonConfig config;
    config.max_samples      = 8;
    config.lifetime         = 100.0f;
    config.sample_distance  = 0.01f;

    RibbonTrail trail(config);
    for (int i = 0; i < 100; ++i) {
        trail.update(make_context(
            1.0f / 60.0f, Vector3f(0.05f * static_cast<float>(i), 0.0f, 0.0f), true
        ));
    }

    const RibbonMeshData& mesh = trail.get_mesh_data();
    CHECK(mesh.positions.size() <= config.max_samples * 2u);
    check_mesh_invariants(mesh);
}


// 验证只读调试接口与真实网格/样本/统计一致，并覆盖生命周期清空。
TEST_CASE("RibbonTrail debug accessors match mesh and lifetime", "[ribbon]")
{
    RibbonConfig config;
    config.lifetime = 1.0f;
    config.fade_time = 0.5f;
    config.sample_distance = 0.2f;
    config.adaptive_sampling = false;
    config.smoothing_subdivisions = 0;
    config.width_start = 0.2f;
    config.width_end = 0.1f;

    RibbonTrail smooth0(config);
    for (int i = 0; i < 8; ++i) {
        smooth0.update(make_context(
            0.05f, Vector3f(0.15f * static_cast<float>(i), 0.1f * std::sin(0.7f * i), 0.0f),
            true
        ));
    }
    const std::size_t raw0 = smooth0.raw_sample_count();
    REQUIRE(raw0 >= 3);
    CHECK(smooth0.debug_raw_samples().size() == raw0);
    CHECK(smooth0.centerline_point_count() == raw0);
    CHECK(smooth0.debug_centerline().size() == raw0);
    const RibbonMeshData& mesh0 = smooth0.get_mesh_data();
    CHECK(mesh0.positions.size() == 2u * raw0);
    CHECK(mesh0.indices.size() / 3u == 2u * (raw0 - 1u));
    check_mesh_invariants(mesh0);

    // 同一批输入在 Catmull-Rom 细分 4 后：原始样本数不变，中心线与顶点/三角形数按公式增加。
    config.smoothing_subdivisions = 4;
    RibbonTrail smooth4(config);
    for (int i = 0; i < 8; ++i) {
        smooth4.update(make_context(
            0.05f, Vector3f(0.15f * static_cast<float>(i), 0.1f * std::sin(0.7f * i), 0.0f),
            true
        ));
    }
    const std::size_t raw4 = smooth4.raw_sample_count();
    const std::size_t center4 = (raw4 - 1u) * 4u + 1u;
    CHECK(raw4 == raw0);
    CHECK(smooth4.centerline_point_count() == center4);
    CHECK(smooth4.debug_centerline().size() == center4);
    CHECK(smooth4.get_mesh_data().positions.size() == 2u * center4);
    CHECK(smooth4.get_mesh_data().indices.size() / 3u == 2u * (center4 - 1u));
    check_mesh_invariants(smooth4.get_mesh_data());

    // 关闭发射并推进超过寿命：样本、中心线与网格清空，统计归零。
    smooth0.update(make_context(1.5f, Vector3f(5.0f, 0.0f, 0.0f), false));
    CHECK(smooth0.raw_sample_count() == 0);
    CHECK(smooth0.centerline_point_count() == 0);
    CHECK(smooth0.debug_raw_samples().empty());
    CHECK(smooth0.debug_centerline().empty());
    CHECK(smooth0.get_mesh_data().positions.empty());
    CHECK(smooth0.get_mesh_data().indices.empty());

    smooth0.clear();
    CHECK(smooth0.raw_sample_count() == 0);
    CHECK(smooth0.get_mesh_data().indices.empty());
}

// 验证曲率自适应采样在弯曲轨迹上确实产生更多真实样本（同路径、同距离阈值）。
TEST_CASE("RibbonTrail adaptive sampling increases samples on curved path", "[ribbon]")
{
    RibbonConfig base;
    base.lifetime = 100.0f;
    base.fade_time = 100.0f;
    base.max_samples = 1024;
    base.sample_distance = 0.10f;
    base.sample_angle = 0.04f;
    base.smoothing_subdivisions = 0;

    RibbonConfig adaptive = base;
    adaptive.adaptive_sampling = true;
    base.adaptive_sampling = false;

    RibbonTrail off(base);
    RibbonTrail on(adaptive);
    constexpr float radius = 0.5f;
    for (int i = 0; i <= 90; ++i) {
        const float angle = 0.06f * static_cast<float>(i);
        const Vector3f position(radius * std::cos(angle), radius * std::sin(angle), 0.0f);
        const auto ctx = make_context(1.0f / 60.0f, position, true);
        off.update(ctx);
        on.update(ctx);
    }
    CHECK(off.raw_sample_count() >= 2u);
    CHECK(on.raw_sample_count() > off.raw_sample_count());
    CHECK(on.debug_raw_samples().size() == on.raw_sample_count());
    check_mesh_invariants(off.get_mesh_data());
    check_mesh_invariants(on.get_mesh_data());
}
