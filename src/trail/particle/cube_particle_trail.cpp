#include "cube_particle_trail.hpp"

#include <algorithm>
#include <cmath>

/*!
 * \file trail/particle/cube_particle_trail.cpp
 * \ingroup trail
 * \~chinese
 * \brief 立方体粒子拖尾生成器实现。只做粒子数据生成，不含任何渲染/GL/网格加载。
 *
 * 与第一种例子（ParticleTrail）流程一致：发射 → 物理推进 → 淘汰 → 重建输出；
 * 额外为每颗粒子锁定随机大小与随机朝向，并在重建时按生命周期做“末尾淡出”。
 */

namespace
{
constexpr float       kDefaultLifetime = 1.5f;
constexpr std::size_t kDefaultMax      = 900;
const Eigen::Vector3f kDefaultGravity   = Eigen::Vector3f(0.0f, -2.5f, 0.0f);
constexpr float       kTwoPi           = 6.28318530717958647692f;
} // namespace

CubeParticleTrail::CubeParticleTrail()
    : CubeParticleTrail(CubeTrailConfig{})
{
}

CubeParticleTrail::CubeParticleTrail(const CubeTrailConfig& config)
    : m_config(config)
{
    m_rng.seed(std::random_device{}());
    sanitize_config();
    m_out.reserve(m_config.max_particles);
}

void CubeParticleTrail::sanitize_config()
{
    m_config.emit_rate = std::max(0.0f, m_config.emit_rate);

    if (!(m_config.lifetime > 0.0f) || !std::isfinite(m_config.lifetime)) {
        m_config.lifetime = kDefaultLifetime;
    }

    // 尺寸：非负且 min <= max。
    m_config.size_min = std::max(0.0f, m_config.size_min);
    m_config.size_max = std::max(m_config.size_min, m_config.size_max);

    // 透明度 / 淡出起点夹到 [0,1]。
    m_config.start_alpha = std::clamp(m_config.start_alpha, 0.0f, 1.0f);
    m_config.fade_start  = std::clamp(m_config.fade_start, 0.0f, 1.0f);

    // 颜色夹到 [0,1]。
    m_config.color = m_config.color.cwiseMax(0.0f).cwiseMin(1.0f);

    // 速度/重力。
    m_config.initial_speed = std::max(0.0f, m_config.initial_speed);
    m_config.speed_spread  = std::max(0.0f, m_config.speed_spread);
    if (!m_config.gravity.allFinite()) {
        m_config.gravity = kDefaultGravity;
    }

    if (m_config.max_particles == 0) {
        m_config.max_particles = kDefaultMax;
    }
    m_config.max_spawn_per_frame = std::max(1, m_config.max_spawn_per_frame);
}

void CubeParticleTrail::set_config(const CubeTrailConfig& config)
{
    m_config = config;
    sanitize_config();
    m_out.reserve(m_config.max_particles);
}

const CubeTrailConfig& CubeParticleTrail::get_config() const
{
    return m_config;
}

void CubeParticleTrail::update(const TrailUpdateContext& context)
{
    if (!(context.dt > 0.0f) || !std::isfinite(context.dt)) {
        return;
    }

    // ① 推进已存在的粒子（本帧新生粒子稍后加入，本帧不被推进）。
    for (Particle& particle : m_pool) {
        advance(particle, context.dt);
    }

    // ② 淘汰死亡粒子。
    std::erase_if(m_pool, [](const Particle& p) { return p.age >= p.lifetime; });

    // ③ 发射（不发射时清空累积器、保留已有粒子自然淡出）。
    if (context.emitting) {
        emit(context, context.dt);
    } else {
        m_accum = 0.0f;
    }

    // ④ 重建输出（幸存粒子 age < lifetime）。
    rebuild();
}

void CubeParticleTrail::emit(const TrailUpdateContext& context, float dt)
{
    // 按“速率 × dt”累积，取整数发射，小数余量跨帧保留，保证长期平均速率正确。
    m_accum += m_config.emit_rate * dt;
    int want = static_cast<int>(std::floor(m_accum));
    m_accum -= static_cast<float>(want);

    // 双重上限：剩余空位与单帧上限。
    const int room   = static_cast<int>(m_config.max_particles) - static_cast<int>(m_pool.size());
    const int budget = std::min(m_config.max_spawn_per_frame, std::max(room, 0));
    const int spawn  = std::min(want, budget); // 被截断的直接丢弃，避免之后爆量

    for (int i = 0; i < spawn; ++i) {
        spawn_one(context);
    }
}

void CubeParticleTrail::spawn_one(const TrailUpdateContext& context)
{
    Particle particle;
    particle.position = context.emitter_position;
    particle.age      = 0.0f;
    particle.lifetime = m_config.lifetime;

    // 大小随机（世界边长）。
    particle.size = m_config.size_min + (m_config.size_max - m_config.size_min) * rand01();

    // 朝向随机：三个欧拉角分别在 [0, 2π) 内随机，出生锁定。
    particle.euler = Eigen::Vector3f(
        rand01() * kTwoPi, rand01() * kTwoPi, rand01() * kTwoPi);

    // 初速度：随机方向 × (基础速度 + 随机幅度)。
    const float speed = m_config.initial_speed + m_config.speed_spread * rand01();
    particle.velocity = random_unit_vector() * speed;

    // 颜色（含基础透明度，末尾淡出在重建时再施加）。
    particle.color = Eigen::Vector4f(
        m_config.color.x(), m_config.color.y(), m_config.color.z(), m_config.start_alpha);

    m_pool.push_back(particle);
}

void CubeParticleTrail::advance(Particle& particle, float dt)
{
    particle.age += dt;
    particle.velocity += m_config.gravity * dt;
    particle.position += particle.velocity * dt;
}

void CubeParticleTrail::rebuild()
{
    m_out.clear();
    m_out.reserve(m_pool.size());

    for (const Particle& particle : m_pool) {
        const float t = std::clamp(particle.age / particle.lifetime, 0.0f, 1.0f);

        // 末尾淡出：t < fade_start 时保持不透明；之后用 smoothstep 平滑淡到 0。
        float fade = 1.0f;
        if (t > m_config.fade_start) {
            const float u = (t - m_config.fade_start) / (1.0f - m_config.fade_start);
            fade = 1.0f - (u * u * (3.0f - 2.0f * u)); // smoothstep(u)
        }

        CubeParticleInstance data;
        data.position       = particle.position;
        data.size           = particle.size;
        data.euler          = particle.euler;
        data.color          = Eigen::Vector4f(particle.color.x(), particle.color.y(),
                                              particle.color.z(), particle.color.w() * fade);
        data.normalized_age = t;

        // 有限性检查，避免极端参数污染渲染。
        if (!data.position.allFinite() || !std::isfinite(data.size) || !data.euler.allFinite()) {
            continue;
        }
        m_out.push_back(data);
    }
}

const std::vector<CubeParticleInstance>& CubeParticleTrail::get_particles() const
{
    return m_out;
}

void CubeParticleTrail::clear()
{
    m_pool.clear();
    m_out.clear();
    m_accum = 0.0f;
}

float CubeParticleTrail::rand01()
{
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    return dist(m_rng);
}

Eigen::Vector3f CubeParticleTrail::random_unit_vector()
{
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    Eigen::Vector3f v(dist(m_rng), dist(m_rng), dist(m_rng));
    if (v.norm() < 1e-6f) {
        return Eigen::Vector3f(0.0f, 1.0f, 0.0f);
    }
    return v.normalized();
}
