#pragma once

#include <algorithm>
#include <cmath>

#include <Eigen/Core>
#include <Eigen/Geometry>

/*!
 * \file trail/source/object_motion_orientation.hpp
 * \ingroup trail
 * \~chinese
 * \brief Scene Object「Orient to Motion」的纯数学辅助：按实际位移方向平滑绕世界 Y 轴转向。
 *
 * 约定：物体局部 +X 为默认正前方。朝向只围绕世界 Y 轴旋转（保持直立），
 * 使用静止阈值、指数平滑与最大角速度限制，避免抖动或瞬间翻转。
 */
namespace object_motion_orientation
{
/*! \~chinese 单个固定步的水平位移阈值（世界单位）；低于该值视为静止，不更新朝向。 */
inline constexpr float kMinHorizontalDisplacement = 5e-4f;
/*! \~chinese 指数平滑速率（1/s）。 */
inline constexpr float kSmoothingRate = 10.0f;
/*! \~chinese 最大角速度（rad/s）。 */
inline constexpr float kMaxAngularSpeed = 8.0f;

/*! \~chinese 将角度归一化到 (-pi, pi]。 */
inline float wrap_angle(float angle)
{
    if (!std::isfinite(angle)) return 0.0f;
    return std::atan2(std::sin(angle), std::cos(angle));
}

/*! \~chinese 由世界空间前向向量计算绕世界 Y 轴的转角（局部 +X 映射到 (cos yaw, 0, -sin yaw)）。 */
inline float yaw_from_forward(const Eigen::Vector3f& forward)
{
    return std::atan2(-forward.z(), forward.x());
}

/*! \~chinese 计算给定朝向下的前向向量；若前向接近竖直（无法确定水平朝向）返回 false。 */
inline bool horizontal_forward_from_rotation(const Eigen::Quaternionf& rotation,
                                             Eigen::Vector3f& forward)
{
    if (!rotation.coeffs().allFinite() || rotation.squaredNorm() < 1e-12f) return false;
    forward = rotation.normalized() * Eigen::Vector3f::UnitX();
    if (!forward.allFinite()) return false;
    const float horizontal_sq = forward.x() * forward.x() + forward.z() * forward.z();
    return horizontal_sq > 1e-6f;
}

/*! \~chinese 判断水平位移是否超过静止阈值。 */
inline bool has_horizontal_velocity(const Eigen::Vector3f& displacement,
                                    float threshold = kMinHorizontalDisplacement)
{
    if (!displacement.allFinite() || !std::isfinite(threshold) || threshold < 0.0f)
        return false;
    const float horizontal_sq =
        displacement.x() * displacement.x() + displacement.z() * displacement.z();
    return horizontal_sq > threshold * threshold;
}

/*! \~chinese 由实际位移方向计算目标 yaw；只使用水平分量（保持直立）。 */
inline float target_yaw_from_displacement(const Eigen::Vector3f& displacement)
{
    return std::atan2(-displacement.z(), displacement.x());
}

/*!
 * \~chinese
 * \brief 计算一个固定步内允许的 yaw 增量（最短角度差 + 指数平滑 + 最大角速度限制）。
 */
inline float step_yaw_delta(float current_yaw, float target_yaw, float dt,
                            float smoothing_rate = kSmoothingRate,
                            float max_angular_speed = kMaxAngularSpeed)
{
    if (!std::isfinite(dt) || dt <= 0.0f || !std::isfinite(current_yaw) ||
        !std::isfinite(target_yaw) || !std::isfinite(smoothing_rate) ||
        smoothing_rate <= 0.0f || !std::isfinite(max_angular_speed) ||
        max_angular_speed <= 0.0f) {
        return 0.0f;
    }
    const float diff = wrap_angle(target_yaw - current_yaw);
    float delta = diff * (1.0f - std::exp(-smoothing_rate * dt));
    const float max_step = max_angular_speed * dt;
    delta = std::clamp(delta, -max_step, max_step);
    return std::isfinite(delta) ? delta : 0.0f;
}

/*!
 * \~chinese
 * \brief 有状态朝向跟随器：按物体中心相邻固定步的实际位移方向平滑更新旋转（仅绕世界 Y 轴）。
 *
 * 首个固定步只记录中心位置；位移低于阈值或仅有竖直位移时保持当前朝向；
 * reset() 后重新开始记录，不会产生跳变。旋转以世界 Y 轴增量左乘当前四元数，
 * 保留物体已有的俯仰/滚转设置（默认竖直放置的模型保持直立）。
 */
class YawFollowState
{
public:
    /*! \~chinese 清除历史中心位置（切换目标/关闭功能/重置模拟时调用）。 */
    void reset() noexcept
    {
        has_previous_center_ = false;
        previous_center_.setZero();
    }

    /*! \~chinese 当前是否已经记录了上一固定步的中心位置。 */
    bool has_previous_center() const noexcept { return has_previous_center_; }

    /*!
     * \~chinese
     * \brief 推进一个固定步；若更新了旋转返回 true。
     * \param rotation 目标物体的旋转四元数（原地平滑修改，保持单位长度与直立）。
     * \param center   目标物体当前世界中心（与上一固定步比较得到实际位移）。
     * \param dt       固定步长（秒）。
     * \param velocity 可选的物体当前世界速度（仅当固定步内中心位移低于阈值时，
     *                 用于物理固定步频率低于拖尾固定步时的方向补充；Mouse Drag 时为零）。
     */
    bool update(Eigen::Quaternionf& rotation, const Eigen::Vector3f& center, float dt,
                const Eigen::Vector3f& velocity = Eigen::Vector3f::Zero())
    {
        if (!std::isfinite(dt) || dt <= 0.0f || !center.allFinite() ||
            !rotation.coeffs().allFinite()) {
            return false;
        }
        if (!has_previous_center_) {
            previous_center_ = center;
            has_previous_center_ = true;
            return false;
        }
        const Eigen::Vector3f displacement = center - previous_center_;
        previous_center_ = center;
        Eigen::Vector3f motion = displacement;
        if (!has_horizontal_velocity(motion)) {
            // 物理步长较粗时相邻拖尾固定步可能没有中心位移；使用物体自身速度方向补充。
            if (velocity.allFinite() && has_horizontal_velocity(velocity * dt)) {
                motion = velocity * dt;
            } else {
                return false;
            }
        }

        Eigen::Vector3f forward;
        if (!horizontal_forward_from_rotation(rotation, forward)) return false;
        const float current_yaw = yaw_from_forward(forward);
        const float target_yaw = target_yaw_from_displacement(motion);
        const float delta = step_yaw_delta(current_yaw, target_yaw, dt);
        if (!std::isfinite(delta) || std::abs(delta) < 1e-8f) return false;

        const Eigen::Quaternionf yaw_step(
            Eigen::AngleAxisf(delta, Eigen::Vector3f::UnitY())
        );
        rotation = (yaw_step * rotation).normalized();
        return rotation.coeffs().allFinite();
    }

private:
    bool            has_previous_center_ = false;
    Eigen::Vector3f previous_center_     = Eigen::Vector3f::Zero();
};
} // namespace object_motion_orientation
