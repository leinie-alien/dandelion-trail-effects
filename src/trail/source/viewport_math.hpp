#pragma once

#include <Eigen/Core>

#include "../../utils/ray.h"

class Object;

/*!
 * \file trail/source/viewport_math.hpp
 * \ingroup trail
 * \~chinese
 * \brief 视口鼠标射线与场景求交的公共数学工具（Source 层，不依赖 OpenGL/ImGui）。
 *
 * 现有教学工程中的 `generate_ray` / BVH 求交仍是占位实现，本模块为鼠标拖拽与
 * Mouse Cursor 数据源提供完整、可单测的逆投影与求交：
 *  - 屏幕坐标（视口像素，原点左上）→ 世界射线；
 *  - 射线与相机视平面（法线为相机前向）求交；
 *  - 射线与任意 Object（含 model 平移/旋转/缩放）的三角面求交。
 */

namespace viewport_math
{
/*!
 * \~chinese
 * \brief 计算与 `Camera::view()` 一致的相机正交基（right / up / forward）。
 */
bool camera_basis(const Camera& camera, Eigen::Vector3f& right, Eigen::Vector3f& up,
                  Eigen::Vector3f& forward);

/*!
 * \~chinese
 * \brief 根据视口像素坐标生成世界空间射线（原点位于相机位置）。
 * \param viewport_width  视口宽度（像素，需 > 0）
 * \param viewport_height 视口高度（像素，需 > 0）
 * \param mouse_x         鼠标 X（像素，原点左上）
 * \param mouse_y         鼠标 Y（像素，原点左上）
 */
bool make_viewport_ray(const Camera& camera, float viewport_width, float viewport_height,
                       float mouse_x, float mouse_y, Ray& out_ray);

/*! \~chinese 射线与平面求交（平面由一点与法线定义）。 */
bool intersect_ray_plane(const Ray& ray, const Eigen::Vector3f& plane_point,
                         const Eigen::Vector3f& plane_normal, Eigen::Vector3f& hit_point);

/*! \~chinese 射线与物体网格（经 `Object::model()` 变换）求最近交点。 */
bool intersect_ray_object(const Ray& ray, const Object& object,
                          Eigen::Vector3f& hit_point);

/*!
 * \~chinese
 * \brief 鼠标像素坐标反投影到经过 `camera.target`、垂直于相机前向的参考平面。
 */
bool mouse_to_camera_plane(const Camera& camera, float viewport_width, float viewport_height,
                           float mouse_x, float mouse_y, Eigen::Vector3f& world_point);
} // namespace viewport_math
