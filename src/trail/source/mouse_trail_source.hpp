#pragma once

#include <Eigen/Core>

#include "../common/trail_update_context.hpp"

struct Camera;

/*!
 * \file trail/source/mouse_trail_source.hpp
 * \ingroup trail
 * \~chinese
 * \brief 第三种数据源：Mouse Cursor（视口鼠标拖尾，世界空间参考平面方案）。
 *
 * 鼠标像素坐标经相机逆投影与经过 `camera.target`、垂直于相机前向的参考平面求交，
 * 得到世界空间发射点，复用现有 Ribbon / Particle / Cube 算法与 TrailRenderer。
 * 鼠标静止、位于 GUI 上、离开视口或窗口失焦时不发射；离开后重新进入会重置锚点
 * 并通过 `consume_restart()` 请求集成层断开旧 Ribbon，避免跨越画面的异常长条带。
 */

/*! \~chinese Mouse Cursor 数据源配置（独立于展示预设）。 */
struct MouseCursorConfig
{
    /*! \~chinese Enable Trail：关闭时停止新增样本/粒子，已有拖尾继续淡出。 */
    bool enabled = true;
    /*! \~chinese 判定移动的最小世界位移（世界单位/固定步）。 */
    float motion_epsilon = 1e-4f;
};

/*! \~chinese 每帧鼠标/视口输入快照（由 Controller 从 ImGui IO 构造）。 */
struct MouseViewportInput
{
    float viewport_width  = 0.0f;
    float viewport_height = 0.0f;
    float mouse_x         = 0.0f;
    float mouse_y         = 0.0f;
    /*! \~chinese 光标位于三维视口内（非 GUI、窗口内、未失焦）时为真。 */
    bool in_viewport = false;
};

/*! \~chinese 一次鼠标采样的详细结果。 */
struct MouseTrailSample
{
    bool            position_valid = false;
    bool            emitting       = false;
    Eigen::Vector3f position         = Eigen::Vector3f::Zero();
    Eigen::Vector3f velocity         = Eigen::Vector3f::Zero();
    Eigen::Vector3f motion_direction = Eigen::Vector3f::Zero();
    float           speed            = 0.0f;
};

class MouseTrailSource
{
public:
    MouseTrailSource() = default;
    explicit MouseTrailSource(const MouseCursorConfig& config);

    void set_config(const MouseCursorConfig& config);
    const MouseCursorConfig& get_config() const;

    /*! \~chinese 清空采样历史与状态（保留配置与相机签名）。 */
    void clear_state();

    /*! \~chinese 每渲染帧调用：更新光标有效性/相机变化/离开视口的断点状态。 */
    bool observe(const Camera& camera, const MouseViewportInput& input);

    /*! \~chinese 推进一次固定步采样（在固定步回调内调用）。 */
    MouseTrailSample sample(float dt, const Camera& camera, const MouseViewportInput& input);

    /*! \~chinese 装配既有 TrailUpdateContext。 */
    TrailUpdateContext build_context(float dt, const Camera& camera,
                                     const MouseViewportInput& input);

    /*! \~chinese 取出并清除一次“断点”标记（光标重入视口或相机/视口变化）。 */
    bool consume_restart();

    /*! \~chinese 只读查询当前光标对应的世界坐标（不推进采样状态）。 */
    bool query_position(const Camera& camera, const MouseViewportInput& input,
                        Eigen::Vector3f& world_point) const;

    static bool screen_to_world(const Camera& camera, const MouseViewportInput& input,
                                Eigen::Vector3f& world_point);

    bool            position_valid() const { return valid_state_; }
    bool            is_moving() const { return emitting_; }
    Eigen::Vector3f current_position() const { return last_emitter_position_; }
    Eigen::Vector3f current_velocity() const { return estimated_velocity_; }
    Eigen::Vector3f motion_direction() const { return motion_direction_; }
    float           estimated_speed() const { return speed_; }

private:
    bool camera_signature_changed(const Camera& camera);
    void invalidate_for_discontinuity();

    MouseCursorConfig config_;
    bool              valid_state_           = false;
    bool              has_last_sample_       = false;
    bool              has_last_mouse_        = false;
    bool              restart_pending_       = false;
    bool              emitting_              = false;
    Eigen::Vector3f   last_emitter_position_ = Eigen::Vector3f::Zero();
    Eigen::Vector3f   estimated_velocity_    = Eigen::Vector3f::Zero();
    Eigen::Vector3f   motion_direction_      = Eigen::Vector3f::Zero();
    float             speed_                 = 0.0f;
    float             last_mouse_x_          = 0.0f;
    float             last_mouse_y_          = 0.0f;
    bool              has_camera_state_      = false;
    Eigen::Vector3f   last_camera_position_  = Eigen::Vector3f::Zero();
    Eigen::Vector3f   last_camera_target_    = Eigen::Vector3f::Zero();
    float             last_camera_fov_       = 0.0f;
    float             last_camera_aspect_    = 0.0f;
};
