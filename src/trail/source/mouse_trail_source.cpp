#include "mouse_trail_source.hpp"

#include <algorithm>
#include <cmath>

#include "../../scene/camera.h"
#include "viewport_math.hpp"

namespace
{
constexpr float kDefaultMotionEpsilon = 1e-4f;
constexpr float kMinDirectionSpeed    = 1e-6f;
constexpr float kScreenMoveEpsilon    = 1e-3f; // 像素
constexpr float kCameraPosEpsilon     = 1e-5f;
constexpr float kCameraFovEpsilon     = 1e-4f;

float sanitize_epsilon(float value)
{
    if (!std::isfinite(value) || value <= 0.0f) return kDefaultMotionEpsilon;
    return value;
}
} // namespace

MouseTrailSource::MouseTrailSource(const MouseCursorConfig& config)
{
    set_config(config);
}

void MouseTrailSource::set_config(const MouseCursorConfig& config)
{
    config_.enabled        = config.enabled;
    config_.motion_epsilon = sanitize_epsilon(config.motion_epsilon);
}

const MouseCursorConfig& MouseTrailSource::get_config() const
{
    return config_;
}

void MouseTrailSource::clear_state()
{
    valid_state_           = false;
    has_last_sample_       = false;
    has_last_mouse_        = false;
    restart_pending_       = false;
    emitting_              = false;
    last_emitter_position_ = Eigen::Vector3f::Zero();
    estimated_velocity_    = Eigen::Vector3f::Zero();
    motion_direction_      = Eigen::Vector3f::Zero();
    speed_                 = 0.0f;
    last_mouse_x_          = 0.0f;
    last_mouse_y_          = 0.0f;
    has_camera_state_      = false;
    last_camera_position_  = Eigen::Vector3f::Zero();
    last_camera_target_    = Eigen::Vector3f::Zero();
    last_camera_fov_       = 0.0f;
    last_camera_aspect_    = 0.0f;
}

bool MouseTrailSource::camera_signature_changed(const Camera& camera)
{
    bool changed = false;
    if (has_camera_state_) {
        changed = (camera.position - last_camera_position_).norm() > kCameraPosEpsilon ||
                  (camera.target - last_camera_target_).norm() > kCameraPosEpsilon ||
                  std::abs(camera.fov_y_degrees - last_camera_fov_) > kCameraFovEpsilon ||
                  std::abs(camera.aspect_ratio - last_camera_aspect_) > kCameraPosEpsilon;
    }
    last_camera_position_ = camera.position;
    last_camera_target_   = camera.target;
    last_camera_fov_      = camera.fov_y_degrees;
    last_camera_aspect_   = camera.aspect_ratio;
    has_camera_state_     = true;
    return changed;
}

void MouseTrailSource::invalidate_for_discontinuity()
{
    if (valid_state_ || has_last_sample_) restart_pending_ = true;
    valid_state_          = false;
    has_last_sample_      = false;
    has_last_mouse_       = false;
    emitting_             = false;
    estimated_velocity_.setZero();
    motion_direction_.setZero();
    speed_ = 0.0f;
}

bool MouseTrailSource::observe(const Camera& camera, const MouseViewportInput& input)
{
    if (camera_signature_changed(camera)) {
        // 相机移动/缩放/窗口比例变化会改变光标对应的世界点：断开旧轨迹，避免连接线。
        if (valid_state_ || has_last_sample_) restart_pending_ = true;
        has_last_sample_      = false;
        has_last_mouse_       = false;
        estimated_velocity_.setZero();
        motion_direction_.setZero();
        speed_ = 0.0f;
    }
    Eigen::Vector3f world;
    if (!screen_to_world(camera, input, world)) {
        invalidate_for_discontinuity();
        return false;
    }
    valid_state_ = true;
    return true;
}

MouseTrailSample MouseTrailSource::sample(float dt, const Camera& camera,
                                          const MouseViewportInput& input)
{
    MouseTrailSample result;
    result.position = last_emitter_position_;

    if (camera_signature_changed(camera)) {
        if (valid_state_ || has_last_sample_) restart_pending_ = true;
        has_last_sample_ = false;
        has_last_mouse_  = false;
        estimated_velocity_.setZero();
        motion_direction_.setZero();
        speed_ = 0.0f;
    }

    Eigen::Vector3f world;
    if (!screen_to_world(camera, input, world)) {
        invalidate_for_discontinuity();
        return result;
    }
    valid_state_    = true;
    result.position_valid = true;
    result.position       = world;

    const bool valid_dt = std::isfinite(dt) && dt > 0.0f;
    if (!has_last_sample_) {
        // 首次进入视口/重入/相机变化后的锚点：只记录位置，不发射，避免连接线。
        has_last_sample_       = true;
        has_last_mouse_        = true;
        last_mouse_x_          = input.mouse_x;
        last_mouse_y_          = input.mouse_y;
        last_emitter_position_ = world;
        estimated_velocity_.setZero();
        motion_direction_.setZero();
        speed_    = 0.0f;
        emitting_ = false;
        result.emitting = false;
        return result;
    }

    const float screen_dx = input.mouse_x - last_mouse_x_;
    const float screen_dy = input.mouse_y - last_mouse_y_;
    const bool  screen_moved =
        std::isfinite(screen_dx) && std::isfinite(screen_dy) &&
        (std::abs(screen_dx) > kScreenMoveEpsilon || std::abs(screen_dy) > kScreenMoveEpsilon);
    const Eigen::Vector3f delta    = world - last_emitter_position_;
    const float           distance = delta.norm();
    const bool world_moved = std::isfinite(distance) && distance > config_.motion_epsilon;
    const bool moved       = screen_moved && world_moved;

    if (valid_dt) {
        if (moved) {
            estimated_velocity_ = delta / dt;
        } else {
            estimated_velocity_.setZero();
        }
        if (!estimated_velocity_.allFinite()) estimated_velocity_.setZero();
    }

    last_emitter_position_ = world;
    last_mouse_x_          = input.mouse_x;
    last_mouse_y_          = input.mouse_y;
    has_last_mouse_        = true;
    speed_                 = estimated_velocity_.norm();
    motion_direction_      = speed_ > kMinDirectionSpeed
                                 ? Eigen::Vector3f(estimated_velocity_ / speed_)
                                 : Eigen::Vector3f::Zero();
    emitting_              = config_.enabled && moved;

    result.emitting         = emitting_;
    result.velocity         = estimated_velocity_;
    result.motion_direction = motion_direction_;
    result.speed            = speed_;
    return result;
}

TrailUpdateContext MouseTrailSource::build_context(float dt, const Camera& camera,
                                                   const MouseViewportInput& input)
{
    const MouseTrailSample sampled = sample(dt, camera, input);
    TrailUpdateContext     context;
    context.dt               = dt;
    context.emitter_position = sampled.position_valid ? sampled.position : last_emitter_position_;
    context.camera_position  = camera.position;
    context.emitting         = sampled.emitting;
    return context;
}

bool MouseTrailSource::consume_restart()
{
    // 仅在光标重新处于有效视口位置（重入/相机变化后的首个有效采样）时消费断点；
    // 光标位于 GUI/视口外期间保留标记，让旧拖尾先自然淡出，重入时再断开 Ribbon 历史。
    if (!restart_pending_ || !valid_state_) return false;
    restart_pending_ = false;
    return true;
}

bool MouseTrailSource::query_position(const Camera& camera, const MouseViewportInput& input,
                                      Eigen::Vector3f& world_point) const
{
    return screen_to_world(camera, input, world_point);
}

bool MouseTrailSource::screen_to_world(const Camera& camera, const MouseViewportInput& input,
                                       Eigen::Vector3f& world_point)
{
    if (!input.in_viewport) return false;
    return viewport_math::mouse_to_camera_plane(
        camera, input.viewport_width, input.viewport_height, input.mouse_x, input.mouse_y,
        world_point);
}
