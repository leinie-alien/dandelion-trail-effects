#include "motion_emitter.hpp"

#include <algorithm>
#include <cmath>

// 仅在 .cpp 中引入场景定义，用于 build_context(dt, const Scene&) 便捷重载读取主相机位置。
#include "../../scene/scene.h"

/*!
 * \file trail/motion/motion_emitter.cpp
 * \ingroup trail
 * \~chinese
 * \brief 运动源实现：只做“运动学积分 + 上下文装配”，不产生粒子、不接触渲染。
 */

namespace
{
// 配置安全回退用的默认值（仅在 sanitize_config 判定原值非法时使用）。
const Eigen::Vector3f kDefaultStartPosition   = Eigen::Vector3f(0.0f, 0.0f, 0.0f);
const Eigen::Vector3f kDefaultInitialVelocity = Eigen::Vector3f(1.5f, 3.0f, 0.0f);
const Eigen::Vector3f kDefaultGravity         = Eigen::Vector3f(0.0f, -9.8f, 0.0f);
} // namespace

// -----------------------------------------------------------------------------
// 构造与配置
// -----------------------------------------------------------------------------

MotionEmitter::MotionEmitter()
    : MotionEmitter(MotionConfig{}) // 委托构造：默认值只写在 MotionConfig 一处
{
}

MotionEmitter::MotionEmitter(const MotionConfig& config)
    : m_config(config)
{
    // 入口统一做一次安全夹取，然后让运行态从配置初值起步。
    sanitize_config();
    if (is_analytic_mode()) {
        m_position = analytic_position(0.0f);
        m_velocity = analytic_velocity(0.0f);
    } else {
        m_position = m_config.start_position;
        m_velocity = m_config.initial_velocity;
    }
}

void MotionEmitter::sanitize_config()
{
    // 位置/速度/重力必须是有限值，否则回退默认，避免 NaN 传播进粒子位置导致下游渲染异常。
    if (!m_config.start_position.allFinite())
    {
        m_config.start_position = kDefaultStartPosition;
    }
    if (!m_config.initial_velocity.allFinite())
    {
        m_config.initial_velocity = kDefaultInitialVelocity;
    }
    if (!m_config.gravity.allFinite())
    {
        m_config.gravity = kDefaultGravity;
    }
    const auto sanitize_nonnegative = [](float& value, float fallback) {
        if (!std::isfinite(value))
            value = fallback;
        else
            value = std::max(0.0f, value);
    };
    sanitize_nonnegative(m_config.wave_span, 1.15f);
    sanitize_nonnegative(m_config.wave_amplitude, 0.45f);
    sanitize_nonnegative(m_config.wave_depth, 0.42f);
    if (!std::isfinite(m_config.wave_frequency) || m_config.wave_frequency <= 0.0f)
        m_config.wave_frequency = 1.5f;
    sanitize_nonnegative(m_config.helix_radius, 0.62f);
    if (!std::isfinite(m_config.helix_angular_speed))
        m_config.helix_angular_speed = 3.5f;
    if (!std::isfinite(m_config.helix_axial_speed))
        m_config.helix_axial_speed = 0.42f;
}

void MotionEmitter::set_config(const MotionConfig& config)
{
    m_config = config;
    sanitize_config();

    // 换模式/换初值后必须复位，否则发射点会带着旧运动状态继续跑，演示不可复现。
    reset();
}

const MotionConfig& MotionEmitter::get_config() const
{
    return m_config;
}

void MotionEmitter::reset()
{
    // 只复位发射点（位置/速度/计时/拖动），不清空粒子——这是单一职责。
    // 演示重置时应成对调用 motion.reset() 与 particles.clear()，否则会短暂出现“两段轨迹”。
    m_elapsed = 0.0f;
    m_dragging = false;
    if (is_analytic_mode()) {
        m_position = analytic_position(0.0f);
        m_velocity = analytic_velocity(0.0f);
    } else {
        m_position = m_config.start_position;
        m_velocity = m_config.initial_velocity;
    }
}

bool MotionEmitter::is_analytic_mode() const noexcept
{
    return m_config.mode == MotionMode::Wave || m_config.mode == MotionMode::Helix;
}

Eigen::Vector3f MotionEmitter::analytic_position(float t) const
{
    if (m_config.mode == MotionMode::Wave) {
        const float phase = m_config.wave_frequency * t;
        return m_config.start_position +
               Eigen::Vector3f(m_config.wave_span * std::sin(phase),
                               m_config.wave_amplitude * std::sin(2.0f * phase),
                               m_config.wave_depth * std::sin(2.0f * phase));
    }
    if (m_config.mode == MotionMode::Helix) {
        const float angle = m_config.helix_angular_speed * t;
        return m_config.start_position +
               Eigen::Vector3f(m_config.helix_radius * std::cos(angle),
                               m_config.helix_axial_speed * t,
                               m_config.helix_radius * std::sin(angle));
    }
    return m_config.start_position;
}

Eigen::Vector3f MotionEmitter::analytic_velocity(float t) const
{
    if (m_config.mode == MotionMode::Wave) {
        const float phase = m_config.wave_frequency * t;
        const float omega = m_config.wave_frequency;
        return Eigen::Vector3f(m_config.wave_span * omega * std::cos(phase),
                               2.0f * m_config.wave_amplitude * omega * std::cos(2.0f * phase),
                               2.0f * m_config.wave_depth * omega * std::cos(2.0f * phase));
    }
    if (m_config.mode == MotionMode::Helix) {
        const float angle = m_config.helix_angular_speed * t;
        const float omega = m_config.helix_angular_speed;
        return Eigen::Vector3f(-m_config.helix_radius * omega * std::sin(angle),
                               m_config.helix_axial_speed,
                               m_config.helix_radius * omega * std::cos(angle));
    }
    return Eigen::Vector3f::Zero();
}

// -----------------------------------------------------------------------------
// 每帧：积分 + 装配上下文
// -----------------------------------------------------------------------------

void MotionEmitter::integrate(float dt)
{
    if (is_analytic_mode()) {
        // Wave / Helix 使用连续解析参数曲线；位置只在当前时刻求值，不累计数值误差。
        const float next_elapsed = m_elapsed + dt;
        m_position = analytic_position(next_elapsed);
        m_velocity = analytic_velocity(next_elapsed);
        return;
    }

    // 匀速模式加速度视为零；抛物线模式取重力。这样两模式共用同一套前向欧拉，
    // 保证“发射点运动”和“粒子物理”在观感上一致（REQ-MT-002）。
    Eigen::Vector3f acceleration =
        (m_config.mode == MotionMode::Projectile) ? m_config.gravity : Eigen::Vector3f::Zero();

    // 前向欧拉：v += a·dt; p += v·dt（与粒子推进同一套公式）。
    m_velocity += acceleration * dt;
    m_position += m_velocity * dt;
}

TrailUpdateContext MotionEmitter::build_context(float dt, const Eigen::Vector3f& camera_position)
{
    // 先按 dt 推进发射点：dt<=0 或非有限时只跳过积分，不返回空、不抛异常，
    // 仍装配一份合法上下文（双保险：ParticleTrail::update 也会再守卫一次）。
    if (dt > 0.0f && std::isfinite(dt))
    {
        if (m_dragging)
        {
            // 拖动时位置由用户决定、速度置零（第一版不做差分求速度，避免抖动）。
            m_position = m_drag_target;
            m_velocity = Eigen::Vector3f::Zero();
        }
        else
        {
            integrate(dt);
        }
        m_elapsed += dt;
    }

    // 装配上下文：四字段逐一赋值，每个字段的语义见 common/trail_update_context.hpp。
    TrailUpdateContext context;
    context.dt = dt;                          // 距上一帧时长（秒）
    context.emitter_position = m_position;    // 当前发射点（世界坐标）
    context.camera_position = camera_position; // 当前相机位置（世界坐标）
    context.emitting = m_config.emitting;     // 是否发射
    return context;
}

TrailUpdateContext MotionEmitter::build_context(float dt, const Scene& scene)
{
    // 相机位置取自 scene.main_camera.position（src/scene/scene.h），只读取不修改。
    return build_context(dt, scene.main_camera.position);
}

// -----------------------------------------------------------------------------
// 运行时控制
// -----------------------------------------------------------------------------

void MotionEmitter::set_emitting(bool on)
{
    // 只影响 ctx.emitting；粒子侧的“停发不立即消失”由 ParticleTrail 保证（REQ-EM-002）。
    m_config.emitting = on;
}

void MotionEmitter::set_drag_target(const Eigen::Vector3f& target)
{
    if (target.allFinite())
    {
        m_drag_target = target;
    }
}

void MotionEmitter::set_dragging(bool dragging)
{
    // 仅在配置允许拖动时才允许进入拖动，避免面板/交互误开。
    if (dragging && !m_config.use_mouse_drag)
    {
        return;
    }
    m_dragging = dragging;
}

Eigen::Vector3f MotionEmitter::current_position() const
{
    return m_position;
}

Eigen::Vector3f MotionEmitter::current_velocity() const
{
    return m_velocity;
}
