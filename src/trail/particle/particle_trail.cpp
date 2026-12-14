#include "particle_trail.hpp"

#include <algorithm>
#include <cmath>

/*!
 * \file trail/particle/particle_trail.cpp
 * \ingroup trail
 * \~chinese
 * \brief 粒子拖尾生成器的实现。
 *
 * 本文件只做“粒子数据生成”，不涉及任何渲染、贴图或 GL 调用。核心逻辑：
 *   - 发射：按 emit_rate × dt 累积生成，仅保留不足一个粒子的分数余量，超出帧上限的整数量丢弃；
 *   - 推进：年龄 age += dt，位置用显式前向欧拉积分；
 *   - 淘汰：age >= lifetime 的粒子在 update 结束前移除；
 *   - 输出：把内部状态压平成 ParticleInstanceData 数组，字段全部夹在合法区间。
 *
 * 所有可调参数集中在 ParticleConfig，本文件不出现散落的魔法数字（REQ-NFR-011）。
 */

namespace
{
// 参数安全回退用的默认值（仅在 sanitize_config 判定原值非法时使用）。
constexpr float          kDefaultLifetime  = 1.5f;
constexpr std::size_t    kDefaultMax       = 2000;
const Eigen::Vector3f kDefaultGravity   = Eigen::Vector3f(0.0f, -9.8f, 0.0f);
const Eigen::Vector3f kDefaultDirection = Eigen::Vector3f(0.0f, 1.0f, 0.0f);
} // namespace

// -----------------------------------------------------------------------------
// 构造与配置
// -----------------------------------------------------------------------------

ParticleTrail::ParticleTrail()
    : ParticleTrail(ParticleConfig{}) // 委托构造：默认值只写在 ParticleConfig 一处
{
}

ParticleTrail::ParticleTrail(const ParticleConfig& config)
    : m_config(config)
{
    // 随机数发生器种子：用 random_device 保证每次运行初速度扩散不同（仅在开启 speed_spread 时才有影响）。
    m_rng.seed(std::random_device{}());

    // 入口统一做一次安全夹取，保证后续所有逻辑面对的都是合法配置。
    sanitize_config();

    // 预留输出数组容量，避免每帧重建输出时反复扩容（性能：O(存活数) 内的稳定分配）。
    m_buffer.reserve(m_config.max_particles);
}

void ParticleTrail::set_config(const ParticleConfig& config)
{
    m_config = config;
    sanitize_config();

    // 若上限调小，确保输出缓冲不会因意外预留过大而浪费；不清空已存活粒子
    // （已存活粒子的 lifetime/size0/color 在生成时已锁定，改全局配置只影响新粒子）。
    if (m_buffer.capacity() < m_pool.size())
    {
        m_buffer.reserve(m_pool.size());
    }
    m_buffer.reserve(m_config.max_particles);
}

const ParticleConfig& ParticleTrail::get_config() const
{
    return m_config;
}

void ParticleTrail::sanitize_config()
{
    // 发射速率：不能为负（负速率无物理意义）。
    m_config.emit_rate = std::max(0.0f, m_config.emit_rate);

    // 寿命：必须为正且有限，否则回退默认——因为它是 normalized_age 的分母，绝不能为 0（除零保护）。
    if (!(m_config.lifetime > 0.0f) || !std::isfinite(m_config.lifetime))
    {
        m_config.lifetime = kDefaultLifetime;
    }

    // 尺寸相关：不能为负；初始透明度与颜色通道夹到 [0,1]。
    m_config.size0 = std::max(0.0f, m_config.size0);
    m_config.end_scale = std::max(0.0f, m_config.end_scale);
    m_config.start_alpha = std::clamp(m_config.start_alpha, 0.0f, 1.0f);
    m_config.base_color = m_config.base_color.cwiseMax(0.0f).cwiseMin(1.0f);

    // 粒子数量上限：至少为 1（为 0 时回退默认，避免永远无法发射）。
    if (m_config.max_particles == 0)
    {
        m_config.max_particles = kDefaultMax;
    }

    // 单帧上限：至少为 1（为 0 会导致永远发不出粒子）。
    m_config.max_spawn_per_frame = std::max(1, m_config.max_spawn_per_frame);

    // 速度与扩散：不能为负。
    m_config.initial_speed = std::max(0.0f, m_config.initial_speed);
    m_config.speed_spread = std::max(0.0f, m_config.speed_spread);

    // 重力：必须为有限值，否则回退默认重力。
    if (!m_config.gravity.allFinite())
    {
        m_config.gravity = kDefaultGravity;
    }

    // 初始方向：先校验有限性，再处理“零向量”——单位化后才能用 (方向 × 速率) 得到正确的速度大小。
    if (!m_config.initial_direction.allFinite() || m_config.initial_direction.norm() < 1e-6f)
    {
        m_config.initial_direction = kDefaultDirection;
    }
    else
    {
        m_config.initial_direction.normalize();
    }
}

// -----------------------------------------------------------------------------
// 每帧主流程
// -----------------------------------------------------------------------------

void ParticleTrail::update(const TrailUpdateContext& context)
{
    // 【dt 守卫】暂停/异常帧（dt<=0 或非有限）既不推进年龄也不发射。
    // 直接返回而不重建输出，可让 get_particles() 的引用在这一帧保持稳定、内容不变（REQ-NFR-006）。
    if (!(context.dt > 0.0f) || !std::isfinite(context.dt))
    {
        return;
    }

    // ① 推进所有“已存在”的粒子（本帧新生的粒子在步骤④才加入，故不会被本帧推进，出生即 age=0）。
    for (Particle& particle : m_pool)
    {
        advance_particle(particle, context.dt);
    }

    // ② 淘汰死亡粒子：age >= lifetime 等价于 normalized_age >= 1。
    // 用 erase_if 一趟压缩（O(存活数)），避免逐个 erase 造成 O(n²) 反复搬移（REQ-NFR-002）。
    std::erase_if(m_pool, [](const Particle& particle) { return particle.age >= particle.lifetime; });

    // ③ 发射阶段：
    //    - emitting 为真：按速率发射新粒子；
    //    - emitting 为假：只清零发射累积器（否则停发期间余量会攒成大数，恢复瞬间“爆一簇”），
    //      但绝不清空 m_pool——已有粒子应继续按寿命自然淡出消亡（REQ-EM-002 / REQ-NFR-014）。
    if (context.emitting)
    {
        emit_particles(context, context.dt);
    }
    else
    {
        m_emit_accumulator = 0.0f;
    }

    // ④ 重建对外输出。
    // 【顺序理由】本步在“推进 + 淘汰”之后执行，幸存粒子必满足 age < lifetime，因此输出里
    // normalized_age 必然 < 1（REQ-LC-003 / REQ-LC-007）。
    rebuild_instance_buffer();
}

// -----------------------------------------------------------------------------
// 生命周期 + 物理推进
// -----------------------------------------------------------------------------

void ParticleTrail::advance_particle(Particle& particle, float dt)
{
    // 生命推进：先累加年龄，使随后计算的 normalized_age = age/lifetime 反映本帧真实年龄，
    // 从而保证大小/透明度曲线与本帧位置同步（而不是滞后一帧）。
    particle.age += dt;

    // 前向欧拉第一步：v += a·dt。加速度取全局重力；重力为 0 时该步自动退化为匀速直线（REQ-PH-002）。
    particle.velocity += m_config.gravity * dt;

    // 前向欧拉第二步：p += v·dt。
    // 【为什么先更新速度再更新位置】这样重力在本帧就生效（半隐式/显式欧拉取舍；此处选简单直接的
    // 显式推进，对轻量无碰撞粒子足够稳定）。若后续大 dt 出现抖动，可在本函数把 dt 拆成若干固定
    // 小步循环，接口不变（design 2.6 预留扩展位）。
    particle.position += particle.velocity * dt;

    // 注意：本函数不负责移除死亡粒子——移除统一交给 update 的 erase_if，保持职责单一，
    // 避免在遍历容器时修改容器。
}

// -----------------------------------------------------------------------------
// 发射
// -----------------------------------------------------------------------------

void ParticleTrail::emit_particles(const TrailUpdateContext& context, float dt)
{
    // 累积“本帧应发射的数量”：速率 × dt 的余量保留在累积器中，低帧率时下一帧补发，
    // 这样长期平均发放率才等于 emit_rate（REQ-EM-001）。
    // 使用 double 累积，避免极端但有限的 float dt / emit_rate 相乘后溢出 int。
    m_emit_accumulator += static_cast<double>(m_config.emit_rate) * static_cast<double>(dt);
    if (!std::isfinite(m_emit_accumulator))
    {
        m_emit_accumulator = 0.0;
        return;
    }

    // 只保留小于 1 的分数余量；本帧未能生成的整数量直接丢弃，避免后续帧补发形成粒子洪峰。
    const double whole_requested = std::floor(m_emit_accumulator);
    if (whole_requested < 1.0)
    {
        return;
    }

    const std::size_t room = m_config.max_particles > m_pool.size()
        ? m_config.max_particles - m_pool.size()
        : 0;
    const std::size_t frame_limit = static_cast<std::size_t>(m_config.max_spawn_per_frame);
    const std::size_t spawn_limit = std::min(room, frame_limit);
    const std::size_t spawn = whole_requested >= static_cast<double>(spawn_limit)
        ? spawn_limit
        : static_cast<std::size_t>(whole_requested);

    // 无论是否触及总量上限或单帧上限，都消费本帧全部整数需求，只留下 fractional remainder。
    m_emit_accumulator -= whole_requested;
    if (spawn == 0)
    {
        return;
    }
    for (std::size_t i = 0; i < spawn; ++i)
    {
        Particle particle;

        // 生成位置取当前发射点——发射点每帧在动，所以粒子自然沿运动轨迹铺开形成拖尾。
        particle.position = context.emitter_position;

        // 初速度 = 方向 × 速率 +（可选）随机扩散。扩散为 0 时结果与纯方向速度完全一致。
        particle.velocity = m_config.initial_direction * m_config.initial_speed + random_spread();

        // 刚生成，age=0 → normalized_age=0（REQ-EM-003 验收）。
        particle.age = 0.0f;

        // 出生契约：把当前配置的寿命/尺寸/颜色锁定进粒子本身。之后运行中改配置不会让
        // 已存活粒子突然跳变或除零（见 tasks Q3）。
        particle.lifetime = m_config.lifetime;
        particle.size0 = m_config.size0;
        particle.base_color =
            Eigen::Vector4f(m_config.base_color.x(), m_config.base_color.y(), m_config.base_color.z(),
                            m_config.start_alpha);

        m_pool.push_back(particle);
    }
}

Eigen::Vector3f ParticleTrail::random_spread()
{
    // 默认关闭（speed_spread<=0）时返回零向量，完全不影响既有行为。
    if (m_config.speed_spread <= 0.0f)
    {
        return Eigen::Vector3f::Zero();
    }

    // 各轴在 [-1,1] 均匀扰动，再乘以扩散幅度，得到有体积感的初速度扰动。
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    return Eigen::Vector3f(dist(m_rng), dist(m_rng), dist(m_rng)) * m_config.speed_spread;
}

// -----------------------------------------------------------------------------
// 曲线映射与输出重建
// -----------------------------------------------------------------------------

float ParticleTrail::evaluate_alpha(float t, float start_alpha)
{
    // 使用粒子出生时锁定的 alpha 起点，避免运行中修改配置影响已有粒子（REQ-LC-004/007）。
    return std::clamp(start_alpha * (1.0f - t), 0.0f, 1.0f);
}

float ParticleTrail::evaluate_size(float t, const ParticleConfig& config)
{
    // 尺寸从 size0 连续过渡到 size0*end_scale：end_scale=1 保持原尺寸，>1 呈“先扩散后淡出”。
    float scale = 1.0f + (config.end_scale - 1.0f) * t;
    // max(...,0) 防止意外负尺寸（REQ-LC-005/007）。
    return std::max(config.size0 * scale, 0.0f);
}

void ParticleTrail::rebuild_instance_buffer()
{
    // 清空但保留容量（不 shrink），后续 push_back 不会反复扩容。
    m_buffer.clear();
    if (m_buffer.capacity() < m_pool.size())
    {
        m_buffer.reserve(m_pool.size());
    }

    for (const Particle& particle : m_pool)
    {
        // lifetime 已在出生时锁定且经夹取 > 0，故此处除法安全，不会除零。
        // 又因为本函数在移除死亡粒子之后调用，age < lifetime 恒成立，clamp 后 t 必 < 1。
        float t = std::clamp(particle.age / particle.lifetime, 0.0f, 1.0f);

        ParticleInstanceData data;
        data.position = particle.position;
        data.size = evaluate_size(t, m_config);
        // RGB 与 Alpha 起点均取出生时锁定的颜色；仅 A 通道随年龄淡出（REQ-LC-006）。
        data.color = Eigen::Vector4f(particle.base_color.x(), particle.base_color.y(),
                                     particle.base_color.z(), evaluate_alpha(t, particle.base_color.w()));
        data.normalized_age = t;

        // 最后一道有限性检查：极端参数可能产生 NaN/Inf，宁可少画一个也不污染下游渲染（REQ-IF-001）。
        if (!data.position.allFinite() || !std::isfinite(data.size))
        {
            continue;
        }

        m_buffer.push_back(data);
    }
}

// -----------------------------------------------------------------------------
// 查询与清空
// -----------------------------------------------------------------------------

const std::vector<ParticleInstanceData>& ParticleTrail::get_particles() const
{
    // 返回只读引用——仅在下一次 update/clear 之前有效，调用方应“每帧重取、不要跨帧缓存”（REQ-IF-003）。
    return m_buffer;
}

void ParticleTrail::clear()
{
    m_pool.clear();
    m_buffer.clear();

    // 必须同时清零发射累积器：否则清空后残留的“半颗粒子”余量会在恢复发射时立刻补出，
    // 造成视觉突兀。配置 m_config 完全不动（REQ-IF-004：清空不清配置）。
    m_emit_accumulator = 0.0f;
}
