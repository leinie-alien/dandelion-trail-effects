#include "object_drag_controller.hpp"

#include <cmath>

#include <Eigen/Core>

#include "../../scene/camera.h"
#include "../../scene/object.h"
#include "../../scene/scene.h"
#include "viewport_math.hpp"

namespace
{
Object* find_object_mutable(Scene& scene, std::size_t object_id)
{
    if (object_id == kInvalidObjectId) return nullptr;
    Object* found = nullptr;
    scene.for_each_object([&found, object_id](Object& object) -> void {
        if (object.id == object_id) found = &object;
    });
    return found;
}
} // namespace

bool ObjectDragController::begin(Scene& scene, std::size_t object_id, const Camera& camera,
                                 float viewport_width, float viewport_height, float mouse_x,
                                 float mouse_y)
{
    if (active_ || object_id == kInvalidObjectId) return false;
    Object* target = find_object_mutable(scene, object_id);
    if (!target) return false;

    Ray ray;
    if (!viewport_math::make_viewport_ray(
            camera, viewport_width, viewport_height, mouse_x, mouse_y, ray)) {
        return false;
    }
    Eigen::Vector3f hit_point;
    if (!viewport_math::intersect_ray_object(ray, *target, hit_point)) return false;

    Eigen::Vector3f right, up, forward;
    if (!viewport_math::camera_basis(camera, right, up, forward)) return false;

    plane_point_    = hit_point;
    plane_normal_   = forward;
    // 保留鼠标拾取点与物体中心之间的初始偏移，拖动过程中该偏移保持恒定。
    initial_offset_ = target->center - hit_point;
    if (!initial_offset_.allFinite()) {
        initial_offset_.setZero();
        return false;
    }
    object_id_ = object_id;
    active_    = true;

    // 拖拽期间由鼠标控制变换：清零速度与外力，避免固定步物理模拟与拖拽争夺位置/速度。
    target->velocity.setZero();
    target->force.setZero();
    return true;
}

bool ObjectDragController::update(Scene& scene, const Camera& camera, float viewport_width,
                                  float viewport_height, float mouse_x, float mouse_y)
{
    if (!active_) return false;
    Object* target = find_object_mutable(scene, object_id_);
    if (!target) {
        cancel();
        return false;
    }
    Ray ray;
    if (!viewport_math::make_viewport_ray(
            camera, viewport_width, viewport_height, mouse_x, mouse_y, ray)) {
        return false;
    }
    Eigen::Vector3f plane_hit;
    if (!viewport_math::intersect_ray_plane(ray, plane_point_, plane_normal_, plane_hit)) {
        return false;
    }
    const Eigen::Vector3f new_center = plane_hit + initial_offset_;
    if (!new_center.allFinite()) return false;
    target->center = new_center;
    // 物体由鼠标拖拽控制；速度/外力保持为零，松手后不会继续运动。
    target->velocity.setZero();
    target->force.setZero();
    return true;
}

void ObjectDragController::cancel()
{
    active_         = false;
    object_id_      = kInvalidObjectId;
    plane_point_    = Eigen::Vector3f::Zero();
    plane_normal_   = Eigen::Vector3f::Zero();
    initial_offset_ = Eigen::Vector3f::Zero();
}
