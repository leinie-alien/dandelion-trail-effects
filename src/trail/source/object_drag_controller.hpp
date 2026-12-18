#pragma once

#include <cstddef>

#include <Eigen/Core>

#include "object_trail_source.hpp"

class Scene;
struct Camera;

/*!
 * \file trail/source/object_drag_controller.hpp
 * \ingroup trail
 * \~chinese
 * \brief 场景物体鼠标拖拽的纯逻辑控制器（不依赖 ImGui/OpenGL，便于单元测试）。
 *
 * 使用方式：
 *  - 鼠标在视口按下时调用 `begin(scene, object_id, camera, vw, vh, mx, my)`；
 *    对目标物体做射线求交，记录拾取点、相机视平面法线与“拾取点 → 物体中心”的初始偏移；
 *    同时清零目标物体速度/外力，避免与物理模拟争夺控制权。
 *  - 按住拖动期间每帧调用 `update(...)`：将鼠标射线与经过初始拾取点、平行于相机视平面的
 *    拖动平面求交，令 `center = plane_hit + initial_offset`，因此拖动开始时物体不会跳动。
 *  - 松开鼠标或目标失效时调用 `cancel()`；物体已停止（速度为零），已有拖尾自然淡出。
 */
class ObjectDragController
{
public:
    bool begin(Scene& scene, std::size_t object_id, const Camera& camera,
               float viewport_width, float viewport_height, float mouse_x, float mouse_y);
    bool update(Scene& scene, const Camera& camera, float viewport_width,
                float viewport_height, float mouse_x, float mouse_y);
    void cancel();

    bool        active() const { return active_; }
    std::size_t object_id() const { return object_id_; }
    Eigen::Vector3f plane_point() const { return plane_point_; }
    Eigen::Vector3f plane_normal() const { return plane_normal_; }
    Eigen::Vector3f initial_offset() const { return initial_offset_; }

private:
    bool            active_          = false;
    std::size_t     object_id_       = kInvalidObjectId;
    Eigen::Vector3f plane_point_     = Eigen::Vector3f::Zero();
    Eigen::Vector3f plane_normal_    = Eigen::Vector3f::Zero();
    Eigen::Vector3f initial_offset_  = Eigen::Vector3f::Zero();
};
