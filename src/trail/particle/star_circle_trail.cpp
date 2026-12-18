#include "star_circle_trail.hpp"

#include <algorithm>
#include <cmath>

/*!
 * \file trail/particle/star_circle_trail.cpp
 * \ingroup trail
 * \~chinese
 * \brief 混合发光拖尾（星星 + 圆点）生成器实现。只做粒子数据生成，不含任何渲染/GL/贴图调用。
 *
 * 核心流程与第一种例子（ParticleTrail）一致：发射 → 物理推进 → 淘汰 → 重建输出；
 * 区别在于本例子同时维护"星星 / 圆点"两类粒子，各自独立的发射速率、尺寸区间与透明度策略。
 */

// 参数安全回退用的默认值（仅在 sanitize_config 判定原值非法时使用）。
namespace
{
constexpr float       kDefaultLifetime = 1.5f;
constexpr std::size_t kDefaultMax      = 600;
const Eigen::Vector3f kDefaultGravity   = Eigen::Vector3f(0.0f, 0.4f, 0.0f);
} // namespace

// -----------------------------------------------------------------------------
// 构造与配置
// -----------------------------------------------------------------------------

StarCircleTrail::StarCircleTrail()
    : StarCircleTrail(StarCircleConfig{})
{
}

StarCircleTrail::StarCircleTrail(const StarCircleConfig& config)
    : m_config(config)
{
    // 用 random_device 播种，保证每次运行随机尺寸/透明度不同。
    m_rng.seed(std::random_device{}());
    sanitize_config();
    m_out.reserve(m_config.max_particles);
}

void StarCircleTrail::sanitize_config()
{
    // 发射速率：不能为负。
    m_config.star_emit_rate   = std::max(0.0f, m_config.star_emit_rate);
    m_config.circle_emit_rate = std::max(0.0f, m_config.circle_emit_rate);

    // 寿命：必须为正且有限（它是 normalized_age 的分母，绝不能为 0）。
    if (!(m_config.star_lifetime > 0.0f) || !std::isfinite(m_config.star_lifetime)) {
        m_config.star_lifetime = kDefaultLifetime;
    }
    if (!(m_config.circle_lifetime > 0.0f) || !std::isfinite(m_config.circle_lifetime)) {
        m_config.circle_lifetime = kDefaultLifetime;
    }

    // 尺寸：不能为负；并保证 min <= max。
    m_config.star_size_min = std::max(0.0f, m_config.star_size_min);
    m_config.star_size_max = std::max(m_config.star_size_min, m_config.star_size_max);
    m_config.circle_size_min = std::max(0.0f, m_config.circle_size_min);
    m_config.circle_size_max = std::max(m_config.circle_size_min, m_config.circle_size_max);

    // 【关键约束】圆点整体明显小于星星：圆点上限不超过星星下限的 70%，
    // 允许展示预设使用略大但仍远小于星星的细小光点（例如 Star & Glow 的 0.025–0.06）。
    // 先在星星下限为 0 时兜底一个极小刻度，避免把圆点压成 0 导致看不见。
    const float circle_size_cap = std::max(m_config.star_size_min * 0.70f, 1e-4f);
    if (m_config.circle_size_max > circle_size_cap) {
        m_config.circle_size_max = circle_size_cap;
    }
    if (m_config.circle_size_min > m_config.circle_size_max) {
        m_config.circle_size_min = m_config.circle_size_max * 0.5f;
    }

    // 透明度：夹到 [0,1]，并保证 min <= max。
    m_config.star_alpha = std::clamp(m_config.star_alpha, 0.0f, 1.0f);
    m_config.circle_alpha_min = std::clamp(m_config.circle_alpha_min, 0.0f, 1.0f);
    m_config.circle_alpha_max = std::clamp(m_config.circle_alpha_max, m_config.circle_alpha_min, 1.0f);

    // 颜色 tint：夹到 [0,1]。
    m_config.star_color   = m_config.star_color.cwiseMax(0.0f).cwiseMin(1.0f);
    m_config.circle_color = m_config.circle_color.cwiseMax(0.0f).cwiseMin(1.0f);

    // 速度与重力：速度为负无意义；重力必须有限。
    m_config.initial_speed = std::max(0.0f, m_config.initial_speed);
    m_config.speed_spread  = std::max(0.0f, m_config.speed_spread);
    if (!m_config.gravity.allFinite()) {
        m_config.gravity = kDefaultGravity;
    }

    // 容量与单帧上限：至少为 1。
    if (m_config.max_particles == 0) {
        m_config.max_particles = kDefaultMax;
    }
    m_config.max_spawn_per_frame = std::max(1, m_config.max_spawn_per_frame);
}

void StarCircleTrail::set_config(const StarCircleConfig& config)
{
    m_config = config;
    sanitize_config();
    if (m_out.capacity() < m_pool.size()) {
        m_out.reserve(m_pool.size());
    }
    m_out.reserve(m_config.max_particles);
}

const StarCircleConfig& StarCircleTrail::get_config() const
{
    return m_config;
}

// -----------------------------------------------------------------------------
// 每帧主流程
// -----------------------------------------------------------------------------

void StarCircleTrail::update(const TrailUpdateContext& context)
{
    // dt 守卫：暂停/异常帧不推进也不发射，直接返回（保持输出引用稳定）。
    if (!(context.dt > 0.0f) || !std::isfinite(context.dt)) {
        return;
    }

    // ① 推进已存在粒子（本帧新生粒子在步骤③加入，故本帧不会被推进，出生即 age=0）。
    for (Particle& particle : m_pool) {
        advance(particle, context.dt);
    }

    // ② 淘汰死亡粒子（age >= lifetime）一趟压缩，避免 O(n^2) 逐个删除。
    std::erase_if(m_pool, [](const Particle& p) { return p.age >= p.lifetime; });

    // ③ 发射新粒子（emitting 为假时只清空累积器，不清空已有粒子，让其自然淡出）。
    if (context.emitting) {
        emit(context, context.dt);
    } else {
        m_star_accum   = 0.0f;
        m_circle_accum = 0.0f;
    }

    // ④ 重建对外输出（此时幸存粒子必满足 age < lifetime，故 normalized_age < 1）。
    rebuild();
}

// -----------------------------------------------------------------------------
// 发射
// -----------------------------------------------------------------------------

void StarCircleTrail::emit(const TrailUpdateContext& context, float dt)
{
    // 两类粒子各自按 "速率 × dt" 累积；取整数部分发射，小数余量留到后续帧，保证长期平均速率正确。
    m_star_accum   += m_config.star_emit_rate * dt;
    m_circle_accum += m_config.circle_emit_rate * dt;

    int want_star   = static_cast<int>(std::floor(m_star_accum));
    int want_circle = static_cast<int>(std::floor(m_circle_accum));

    // 扣掉取整部分，仅保留小数余量（不足 1 颗的零头跨帧累积）。
    m_star_accum   -= static_cast<float>(want_star);
    m_circle_accum -= static_cast<float>(want_circle);

    // 双重上限：总量剩余空位 room 与单帧上限 max_spawn_per_frame。
    const int room   = static_cast<int>(m_config.max_particles) - static_cast<int>(m_pool.size());
    const int budget = std::min(m_config.max_spawn_per_frame, std::max(room, 0));

    // 先在预算内尽量发星星，再发圆点；被预算截断的部分直接丢弃（不积压，避免之后瞬间爆量）。
    int spawn_star   = std::min(want_star, budget);
    int left         = budget - spawn_star;
    int spawn_circle = std::min(want_circle, left);

    for (int i = 0; i < spawn_star; ++i) {
        spawn_one(context, SpriteKind::Star);
    }
    for (int i = 0; i < spawn_circle; ++i) {
        spawn_one(context, SpriteKind::Circle);
    }
}

void StarCircleTrail::spawn_one(const TrailUpdateContext& context, SpriteKind kind)
{
    Particle particle;
    particle.kind     = kind;
    particle.position = context.emitter_position; // 从当前发射点生成；发射点在动 → 粒子沿轨迹铺开成拖尾
    particle.age      = 0.0f;

    // 初速度：随机方向 × (基础速率 + [0, 随机幅度])，让粒子从发射点向外轻微散开，形成有体积的光尘。
    const float speed = m_config.initial_speed + m_config.speed_spread * rand01();
    particle.velocity = random_unit_vector() * speed;

    if (kind == SpriteKind::Star) {
        // 星星：尺寸在区间内随机；颜色用 tint（默认白→显示纹理原色黄），不透明度固定。
        particle.lifetime = m_config.star_lifetime;
        particle.size     = m_config.star_size_min
                        + (m_config.star_size_max - m_config.star_size_min) * rand01();
        particle.color = Eigen::Vector4f(
            m_config.star_color.x(), m_config.star_color.y(), m_config.star_color.z(),
            m_config.star_alpha);
    } else {
        // 圆点：尺寸明显更小（区间已由 sanitize 保证不超过星星下限的 70%），透明度在区间内随机 → 闪烁点缀。
        particle.lifetime = m_config.circle_lifetime;
        particle.size     = m_config.circle_size_min
                        + (m_config.circle_size_max - m_config.circle_size_min) * rand01();
        const float alpha = m_config.circle_alpha_min
                          + (m_config.circle_alpha_max - m_config.circle_alpha_min) * rand01();
        particle.color = Eigen::Vector4f(
            m_config.circle_color.x(), m_config.circle_color.y(), m_config.circle_color.z(), alpha);
    }

    m_pool.push_back(particle);
}

// -----------------------------------------------------------------------------
// 物理推进
// -----------------------------------------------------------------------------

void StarCircleTrail::advance(Particle& particle, float dt)
{
    // 先累加年龄，使随后重建的 normalized_age 反映本帧真实年龄（与本帧位置同步）。
    particle.age += dt;

    // 前向欧拉：v += g·dt; p += v·dt。
    particle.velocity += m_config.gravity * dt;
    particle.position += particle.velocity * dt;
}

// -----------------------------------------------------------------------------
// 输出重建
// -----------------------------------------------------------------------------

void StarCircleTrail::rebuild()
{
    m_out.clear();
    if (m_out.capacity() < m_pool.size()) {
        m_out.reserve(m_pool.size());
    }

    for (const Particle& particle : m_pool) {
        // lifetime 出生时锁定且 > 0，除法安全；又因淘汰在重建之前，age < lifetime 恒成立。
        const float t = std::clamp(particle.age / particle.lifetime, 0.0f, 1.0f);

        GlowParticleInstance data;
        data.position       = particle.position;
        data.size           = particle.size;
        // 透明度 = 出生时锁定的基础 alpha × (1 - t)：随年龄线性淡出。
        data.color          = Eigen::Vector4f(
            particle.color.x(), particle.color.y(), particle.color.z(), particle.color.w() * (1.0f - t));
        data.normalized_age = t;
        data.kind           = particle.kind;

        // 有限性检查：极端参数可能产生 NaN/Inf，宁可少画一颗也不污染下游渲染。
        if (!data.position.allFinite() || !std::isfinite(data.size)) {
            continue;
        }
        m_out.push_back(data);
    }
}

// -----------------------------------------------------------------------------
// 查询与清空
// -----------------------------------------------------------------------------

const std::vector<GlowParticleInstance>& StarCircleTrail::get_particles() const
{
    return m_out;
}

void StarCircleTrail::clear()
{
    m_pool.clear();
    m_out.clear();
    // 同时清零累积器，避免清空后残留余量在恢复时立刻补一簇。
    m_star_accum   = 0.0f;
    m_circle_accum = 0.0f;
}

// -----------------------------------------------------------------------------
// 随机数工具
// -----------------------------------------------------------------------------

float StarCircleTrail::rand01()
{
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    return dist(m_rng);
}

Eigen::Vector3f StarCircleTrail::random_unit_vector()
{
    // 在 [-1,1]^3 均匀取一点再单位化，得到各向同性方向（近零向量时回退到 +Y）。
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    Eigen::Vector3f v(dist(m_rng), dist(m_rng), dist(m_rng));
    if (v.norm() < 1e-6f) {
        return Eigen::Vector3f(0.0f, 1.0f, 0.0f);
    }
    return v.normalized();
}
