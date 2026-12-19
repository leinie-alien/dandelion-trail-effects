#include "object_trail_source.hpp"

#include <algorithm>
#include <cmath>

#include <Eigen/Geometry>

#include "../../scene/object.h"
#include "../../scene/scene.h"

namespace
{
constexpr float kDefaultMotionEpsilon = 1e-4f;
constexpr float kMinDirectionSpeed    = 1e-6f;
// 场景物理固定步（默认 1/30s）比拖尾固定步（1/60s）粗；在两次物体变换更新之间，
// 用物体自身的运动学速度桥接短暂的“变换未变”步，停步后最多保留一小段桥接时间。
constexpr float kKineticBridgeHold    = 0.05f;

float sanitize_epsilon(float value)
{
    if (!std::isfinite(value) || value <= 0.0f) return kDefaultMotionEpsilon;
    return value;
}
} // namespace

ObjectTrailSource::ObjectTrailSource(const ObjectTrailSourceConfig& config)
{
    set_config(config);
}

void ObjectTrailSource::set_config(const ObjectTrailSourceConfig& config)
{
    const std::size_t previous_id = config_.target_object_id;
    ObjectTrailSourceConfig sanitized = config;
    if (!sanitized.local_offset.allFinite()) sanitized.local_offset.setZero();
    sanitized.motion_epsilon = sanitize_epsilon(sanitized.motion_epsilon);
    sanitized.trail_scale    = sanitize_object_trail_scale(sanitized.trail_scale);
    config_ = sanitized;
    if (config_.target_object_id != previous_id) {
        clear_state();
    }
}

const ObjectTrailSourceConfig& ObjectTrailSource::get_config() const
{
    return config_;
}

void ObjectTrailSource::clear_state()
{
    has_last_sample_       = false;
    target_valid_          = false;
    emitting_              = false;
    last_emitter_position_ = Eigen::Vector3f::Zero();
    estimated_velocity_    = Eigen::Vector3f::Zero();
    motion_direction_      = Eigen::Vector3f::Zero();
    speed_                 = 0.0f;
    bridge_remaining_      = 0.0f;
}

const Object* ObjectTrailSource::find_object(const Scene& scene, std::size_t object_id)
{
    if (object_id == kInvalidObjectId) return nullptr;
    const Object* found = nullptr;
    scene.for_each_object([&found, object_id](const Object& object) -> void {
        if (object.id == object_id) found = &object;
    });
    return found;
}

bool ObjectTrailSource::compute_emitter_position(const Object& object,
                                                 const Eigen::Vector3f& local_offset,
                                                 Eigen::Vector3f& world_position)
{
    if (!local_offset.allFinite()) return false;
    const Eigen::Matrix4f model = object.model();
    if (!model.allFinite()) return false;
    const Eigen::Vector4f homogeneous =
        model * Eigen::Vector4f(local_offset.x(), local_offset.y(), local_offset.z(), 1.0f);
    if (!homogeneous.allFinite()) return false;
    const float w = homogeneous.w();
    if (std::abs(w) < 1e-8f) return false;
    const Eigen::Vector3f result = homogeneous.head<3>() / w;
    if (!result.allFinite()) return false;
    world_position = result;
    return true;
}

bool ObjectTrailSource::target_world_matrix(const Scene& scene,
                                            Eigen::Matrix4f& world_matrix) const
{
    const Object* object = find_object(scene, config_.target_object_id);
    if (!object) return false;
    world_matrix = object->model();
    return world_matrix.allFinite();
}

bool ObjectTrailSource::target_world_position(const Scene& scene,
                                              Eigen::Vector3f& world_position) const
{
    const Object* object = find_object(scene, config_.target_object_id);
    if (!object) return false;
    const Eigen::Matrix4f model = object->model();
    const Eigen::Vector4f world  = model * Eigen::Vector4f(0.0f, 0.0f, 0.0f, 1.0f);
    if (!world.allFinite() || std::abs(world.w()) < 1e-8f) return false;
    const Eigen::Vector3f result = world.head<3>() / world.w();
    if (!result.allFinite()) return false;
    world_position = result;
    return true;
}

bool ObjectTrailSource::query_emitter_position(const Scene& scene,
                                               Eigen::Vector3f& world_position) const
{
    const Object* object = find_object(scene, config_.target_object_id);
    if (!object) return false;
    return compute_emitter_position(*object, config_.local_offset, world_position);
}

ObjectTrailSample ObjectTrailSource::sample(float dt, const Scene& scene)
{
    ObjectTrailSample result;
    result.position = last_emitter_position_;

    const Object* object = find_object(scene, config_.target_object_id);
    Eigen::Vector3f world_position;
    if (!object || !compute_emitter_position(*object, config_.local_offset, world_position)) {
        // 目标被删除、场景重置或 ID 失效：安全降级为不发射，不保留悬空引用。
        clear_state();
        return result;
    }

    const bool valid_dt = std::isfinite(dt) && dt > 0.0f;
    const float epsilon = config_.motion_epsilon;
    const bool kinetic_motion = object->velocity.allFinite() &&
                                object->velocity.norm() > epsilon;

    result.target_valid = true;
    target_valid_       = true;
    result.position     = world_position;

    if (!has_last_sample_) {
        has_last_sample_       = true;
        last_emitter_position_ = world_position;
        bridge_remaining_      = 0.0f;
        if (valid_dt && kinetic_motion) {
            estimated_velocity_ = object->velocity;
            speed_              = estimated_velocity_.norm();
            motion_direction_   = speed_ > kMinDirectionSpeed
                                      ? Eigen::Vector3f(estimated_velocity_ / speed_)
                                      : Eigen::Vector3f::Zero();
            bridge_remaining_   = kKineticBridgeHold;
            emitting_           = config_.enabled;
        } else {
            estimated_velocity_.setZero();
            motion_direction_.setZero();
            speed_    = 0.0f;
            emitting_ = false;
        }
        result.emitting         = emitting_;
        result.velocity         = estimated_velocity_;
        result.motion_direction = motion_direction_;
        result.speed            = speed_;
        return result;
    }

    const Eigen::Vector3f delta    = world_position - last_emitter_position_;
    const float           distance = delta.norm();
    const bool            moved    = std::isfinite(distance) && distance > epsilon;

    if (valid_dt) {
        if (moved) {
            // 相邻采样位置差分估计发射点世界速度与运动方向。
            estimated_velocity_ = delta / dt;
            bridge_remaining_   = kKineticBridgeHold;
        } else if (kinetic_motion && bridge_remaining_ > 0.0f) {
            estimated_velocity_ = object->velocity;
            bridge_remaining_   = std::max(0.0f, bridge_remaining_ - dt);
        } else {
            estimated_velocity_.setZero();
            bridge_remaining_ = std::max(0.0f, bridge_remaining_ - dt);
        }
        if (!estimated_velocity_.allFinite()) estimated_velocity_.setZero();
    }

    const bool moving = moved || (valid_dt && kinetic_motion && bridge_remaining_ > 0.0f);
    last_emitter_position_ = world_position;
    speed_                 = estimated_velocity_.norm();
    motion_direction_      = speed_ > kMinDirectionSpeed
                                 ? Eigen::Vector3f(estimated_velocity_ / speed_)
                                 : Eigen::Vector3f::Zero();
    emitting_              = config_.enabled && moving;

    result.emitting         = emitting_;
    result.velocity         = estimated_velocity_;
    result.motion_direction = motion_direction_;
    result.speed            = speed_;
    return result;
}

TrailUpdateContext ObjectTrailSource::build_context(float dt, const Scene& scene,
                                                    const Eigen::Vector3f& camera_position)
{
    const ObjectTrailSample sampled = sample(dt, scene);
    TrailUpdateContext      context;
    context.dt               = dt;
    context.emitter_position = sampled.position;
    context.camera_position  = camera_position;
    context.emitting         = sampled.emitting;
    return context;
}
