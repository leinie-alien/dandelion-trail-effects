#pragma once

#include <Eigen/Core>

#include "../common/trail_update_context.hpp"

// 前向声明：本头文件只在 .cpp 中需要读取 Scene::main_camera.position，
// 这里用前向声明保持头文件轻量，避免把头文件污染成“依赖整个场景”。
class Scene;

/*!
 * \file trail/motion/motion_emitter.hpp
 * \ingroup trail
 * \~chinese
 * \brief 运动源（Motion Emitter）——成员 B 的运动控制模块。
 *
 * 职责：每帧推进“发射点”的运动，并构造一个完整的 TrailUpdateContext（dt / emitter_position /
 * camera_position / emitting）交给 ParticleTrail（以及并行模块 A 的 RibbonTrail）使用。
 *
 * 边界：
 *   - 本类**不读取全局场景单例**，相机位置由调用方注入（便于单元测试）；另提供读 const Scene& 的
 *     便捷重载。
 *   - 本类**不调用** ParticleTrail，也不会产生任何粒子；它只负责“发射点怎么动、上下文怎么装配”。
 *   - 不涉及任何渲染。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 发射点的运动模式。
 */
enum class MotionMode
{
    /*! \~chinese 匀速直线运动：加速度为零（含静止），轨迹为直线。 */
    UniformLinear,
    /*! \~chinese 抛物线运动：受恒定重力加速度影响，典型为水平初速度 + 竖直向下重力。 */
    Projectile,
    /*! \~chinese 连续空间波浪轨迹：解析三维 Lissajous 波形，供 Silk Ribbon 使用。 */
    Wave,
    /*! \~chinese 三维螺旋轨迹：解析参数螺旋，供 Helix Trail 使用。 */
    Helix
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 运动源的可调参数。
 */
struct MotionConfig
{
    /*! \~chinese 运动模式。默认抛物线——第一版演示中抛物线轨迹最直观。 */
    MotionMode mode = MotionMode::Projectile;

    /*! \~chinese 发射点初始位置（世界坐标）。 */
    Eigen::Vector3f start_position = Eigen::Vector3f(0.0f, 0.0f, 0.0f);

    /*! \~chinese 发射点初始速度（世界单位/秒）。默认 (1.5,3,0) 给出一条漂亮的抛物线。 */
    Eigen::Vector3f initial_velocity = Eigen::Vector3f(1.5f, 3.0f, 0.0f);

    /*! \~chinese 重力加速度（世界单位/秒²）；仅抛物线模式生效，设为 (0,0,0) 可退化为匀速。 */
    Eigen::Vector3f gravity = Eigen::Vector3f(0.0f, -9.8f, 0.0f);

    // ---- Wave：p(t) = start_position + (span·sin(ωt), amplitude·sin(2ωt), depth·(cos(ωt) - 1)) ----
    /*! \~chinese Wave 模式：沿 X 方向的波浪半跨度。 */
    float wave_span = 1.15f;
    /*! \~chinese Wave 模式：Y 方向起伏振幅。 */
    float wave_amplitude = 0.45f;
    /*! \~chinese Wave 模式：Z 方向的纵深摆动幅度（与 Y 相差 90°，形成真正非平面三维曲线）。 */
    float wave_depth = 0.42f;
    /*! \~chinese Wave 模式：角频率（弧度/秒）。 */
    float wave_frequency = 1.5f;

    // ---- Helix：p(t) = start_position + (radius·cos(ωt), axial_speed·t, radius·sin(ωt)) ----
    /*! \~chinese Helix 模式：螺旋半径。 */
    float helix_radius = 0.62f;
    /*! \~chinese Helix 模式：绕 Y 轴的角速度（弧度/秒）。 */
    float helix_angular_speed = 3.5f;
    /*! \~chinese Helix 模式：沿 +Y 轴的轴向速度（世界单位/秒）。 */
    float helix_axial_speed = 0.42f;

    /*! \~chinese 是否处于发射状态。写入上下文的 emitting 字段；粒子侧据此决定是否生成新粒子。 */
    bool emitting = true;

    /*! \~chinese 是否允许鼠标拖动驱动发射点（可选特性；关闭时 set_dragging 不生效）。 */
    bool use_mouse_drag = true;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 发射点运动源：推进发射点并装配每帧 TrailUpdateContext。
 */
class MotionEmitter
{
public:
    /*! \~chinese 用默认 MotionConfig 构造。 */
    MotionEmitter();

    /*! \~chinese 用自定义配置构造（构造时对配置做安全夹取）。 */
    explicit MotionEmitter(const MotionConfig& config);

    /*!
     * \~chinese
     * \brief 推进发射点一步并装配上下文（主接口）。
     * \param dt              距上一帧时长（秒）。dt<=0 或非有限时只跳过积分，仍返回合法上下文。
     * \param camera_position 当前相机世界坐标，原样写入 ctx.camera_position。
     */
    TrailUpdateContext build_context(float dt, const Eigen::Vector3f& camera_position);

    /*! \~chinese 便捷重载：相机位置取自 scene.main_camera.position（只读取，不修改场景）。 */
    TrailUpdateContext build_context(float dt, const Scene& scene);

    /*! \~chinese 复位发射点到初始位置/初始速度、清零内部计时。注意：不清空粒子（见 clear 的配合说明）。 */
    void reset();

    /*! \~chinese 设置配置：赋值 + 安全夹取 + 复位（换模式/初值后从起点重新演示）。 */
    void set_config(const MotionConfig& config);

    /*! \~chinese 返回当前配置的只读引用（供 GUI 回显）。 */
    const MotionConfig& get_config() const;

    /*! \~chinese 设置是否发射（只影响 ctx.emitting）。 */
    void set_emitting(bool on);

    /*! \~chinese 设置拖动目标位置（仅在配置允许拖动时、且 set_dragging(true) 后才被采用）。 */
    void set_drag_target(const Eigen::Vector3f& target);

    /*! \~chinese 进入/退出拖动状态（仅在 use_mouse_drag 为真时才允许进入拖动）。 */
    void set_dragging(bool dragging);

    /*! \~chinese 当前发射点位置（供 GUI 回显/调试，不参与渲染数据链路）。 */
    Eigen::Vector3f current_position() const;

    /*! \~chinese 当前发射点速度（供 GUI 回显/调试）。 */
    Eigen::Vector3f current_velocity() const;

private:
    /*! \~chinese 按运动模式积分一步（匀速：加速度=0；抛物线：加速度=重力；Wave/Helix 解析求值）。 */
    void integrate(float dt);

    /*! \~chinese 当前是否为解析参数轨迹模式（Wave / Helix）。 */
    bool is_analytic_mode() const noexcept;

    /*! \~chinese 解析轨迹在时刻 t 的位置（仅 Wave / Helix 使用）。 */
    Eigen::Vector3f analytic_position(float t) const;

    /*! \~chinese 解析轨迹在时刻 t 的速度。 */
    Eigen::Vector3f analytic_velocity(float t) const;

    /*! \~chinese 对配置做安全检查（非有限值回退默认）。 */
    void sanitize_config();

    MotionConfig    m_config;                         // 当前配置（含初值）
    Eigen::Vector3f m_position;                       // 运行态位置（与配置初值分离，reset 才复位）
    Eigen::Vector3f m_velocity;                       // 运行态速度
    float           m_elapsed = 0.0f;                 // 已运行时间（秒），调试/演示用
    bool            m_dragging = false;               // 当前是否处于拖动
    Eigen::Vector3f m_drag_target = Eigen::Vector3f::Zero(); // 拖动目标位置
};
