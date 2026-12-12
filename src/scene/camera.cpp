#include "camera.h"

#include <cmath>
#include <Eigen/Geometry>
#include "../utils/formatter.hpp"
#include <spdlog/spdlog.h>

#include "../utils/math.hpp"

using Eigen::Affine3f;
using Eigen::Matrix3f;
using Eigen::Matrix4f;
using Eigen::Vector3f;
using Eigen::Vector4f;

Camera::Camera(
    const Eigen::Vector3f& position, const Eigen::Vector3f& target, float near_plane,
    float far_plane, float fov_y_degrees, float aspect_ratio
) :
    position(position), target(target), near_plane(near_plane), far_plane(far_plane),
    fov_y_degrees(fov_y_degrees), aspect_ratio(aspect_ratio)
{
    world_up.x() = 0.0f;
    world_up.y() = 1.0f;
    world_up.z() = 0.0f;
}

Matrix4f Camera::view()
{
    // Compute the inverted view direction, up and right vectors related to
    // the camera itself.
    Vector3f inv_direction = (position - target).normalized();
    Vector3f right         = (world_up).cross(inv_direction).normalized();
    Vector3f up            = inv_direction.cross(right);
    // The view matrix is multiplication of a rotation and a translation
    // matrices: rotation represented by [right, up, inv_direction]^T and
    // translation represented by -position.
    Matrix4f view_matrix          = Matrix4f::Identity();
    view_matrix.block<1, 3>(0, 0) = right;
    view_matrix.block<1, 3>(1, 0) = up;
    view_matrix.block<1, 3>(2, 0) = inv_direction;
    view_matrix(0, 3)             = -right.dot(position);
    view_matrix(1, 3)             = -up.dot(position);
    view_matrix(2, 3)             = -inv_direction.dot(position);
    return view_matrix;
}

Matrix4f Camera::projection()
{
    const float fov_y = radians(fov_y_degrees);

    // 计算视角缩放系数。fov_y 表示整个竖直视角，从中心方向到画面顶部的夹角为 fov_y / 2。
    // 视角越大，tan(fov_y / 2) 越大，其倒数越小，因此画面里能看到的范围越大，物体看起来越小。
    const float cot_half_fov = 1.0f / std::tan(fov_y / 2.0f);

    Matrix4f projection = Matrix4f::Zero();

    // 根据竖直视角和宽高比，将平截头体的 x、y 范围映射到 [-1, 1]。
    // Y 方向由竖直视角决定，X 方向还要除以宽高比（否则在宽屏窗口中，物体会被横向拉伸）。
    projection(0, 0) = cot_half_fov / aspect_ratio;
    projection(1, 1) = cot_half_fov;

    // 将观察空间中的 [-near, -far] 映射到标准立方体的 z 范围 [-1, 1]。
    projection(2, 2) = -(far_plane + near_plane) / (far_plane - near_plane);
    projection(2, 3) = -(2.0f * far_plane * near_plane) / (far_plane - near_plane);

    // 令裁剪空间的 w = -z，透视除法由此产生近大远小的效果。
    // 远处物体除以更大的数，所以投影到屏幕上会更小。
    projection(3, 2) = -1.0f;

    return projection;
}
