#include "viewport_math.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include <Eigen/Dense>

#include "../../scene/camera.h"
#include "../../scene/object.h"
#include "../../utils/math.hpp"

namespace viewport_math
{
namespace
{
constexpr float kEpsilon = 1e-6f;
}

bool camera_basis(const Camera& camera, Eigen::Vector3f& right, Eigen::Vector3f& up,
                  Eigen::Vector3f& forward)
{
    if (!camera.position.allFinite() || !camera.target.allFinite()) return false;
    const Eigen::Vector3f to_camera = camera.position - camera.target;
    const float           length    = to_camera.norm();
    if (!(length > 1e-8f) || !std::isfinite(length)) return false;
    const Eigen::Vector3f inv_direction = to_camera / length;

    Eigen::Vector3f world_up = camera.world_up;
    if (!world_up.allFinite() || world_up.squaredNorm() < 1e-10f) {
        world_up = Eigen::Vector3f(0.0f, 1.0f, 0.0f);
    }
    Eigen::Vector3f candidate = world_up.cross(inv_direction);
    if (candidate.squaredNorm() < 1e-10f) {
        // 视线与 world_up 平行时选一个不与视线共线的备用向量，避免退化。
        const Eigen::Vector3f fallback =
            std::abs(inv_direction.x()) < 0.9f ? Eigen::Vector3f::UnitX()
                                               : Eigen::Vector3f::UnitZ();
        candidate = fallback.cross(inv_direction);
    }
    if (candidate.squaredNorm() < 1e-10f) return false;
    right = candidate.normalized();
    Eigen::Vector3f candidate_up = inv_direction.cross(right);
    if (candidate_up.squaredNorm() < 1e-10f) return false;
    up      = candidate_up.normalized();
    forward = -inv_direction;
    return right.allFinite() && up.allFinite() && forward.allFinite();
}

bool make_viewport_ray(const Camera& camera, float viewport_width, float viewport_height,
                       float mouse_x, float mouse_y, Ray& out_ray)
{
    if (!std::isfinite(viewport_width) || !std::isfinite(viewport_height) ||
        viewport_width <= 0.0f || viewport_height <= 0.0f) {
        return false;
    }
    if (!std::isfinite(mouse_x) || !std::isfinite(mouse_y)) return false;
    if (!std::isfinite(camera.fov_y_degrees) || camera.fov_y_degrees <= 0.0f ||
        camera.fov_y_degrees >= 180.0f) {
        return false;
    }
    Eigen::Vector3f right, up, forward;
    if (!camera_basis(camera, right, up, forward)) return false;

    const float ndc_x = 2.0f * mouse_x / viewport_width - 1.0f;
    const float ndc_y = 1.0f - 2.0f * mouse_y / viewport_height;
    if (!std::isfinite(ndc_x) || !std::isfinite(ndc_y)) return false;

    const float aspect =
        (std::isfinite(camera.aspect_ratio) && camera.aspect_ratio > 0.0f)
            ? camera.aspect_ratio
            : (viewport_width / viewport_height);
    const float tan_half = std::tan(radians(camera.fov_y_degrees) * 0.5f);
    if (!(tan_half > 0.0f) || !std::isfinite(tan_half)) return false;

    Eigen::Vector3f direction =
        right * (ndc_x * aspect * tan_half) + up * (ndc_y * tan_half) + forward;
    const float length = direction.norm();
    if (!(length > 1e-8f) || !std::isfinite(length)) return false;
    direction /= length;
    if (!direction.allFinite()) return false;

    out_ray.origin    = camera.position;
    out_ray.direction = direction;
    return true;
}

bool intersect_ray_plane(const Ray& ray, const Eigen::Vector3f& plane_point,
                         const Eigen::Vector3f& plane_normal, Eigen::Vector3f& hit_point)
{
    if (!ray.origin.allFinite() || !ray.direction.allFinite() ||
        !plane_point.allFinite() || !plane_normal.allFinite()) {
        return false;
    }
    const float normal_length = plane_normal.norm();
    if (!(normal_length > 1e-8f)) return false;
    const Eigen::Vector3f normal = plane_normal / normal_length;
    const float           denom  = normal.dot(ray.direction);
    if (std::abs(denom) < kEpsilon) return false;
    const float t = normal.dot(plane_point - ray.origin) / denom;
    if (!std::isfinite(t) || t <= kEpsilon) return false;
    const Eigen::Vector3f point = ray.origin + t * ray.direction;
    if (!point.allFinite()) return false;
    hit_point = point;
    return true;
}

bool intersect_ray_object(const Ray& ray, const Object& object, Eigen::Vector3f& hit_point)
{
    if (!ray.origin.allFinite() || !ray.direction.allFinite()) return false;
    const Mesh& mesh = object.mesh;
    if (mesh.faces.empty() || mesh.positions.empty()) return false;
    const Eigen::Matrix4f model = object.model();
    if (!model.allFinite()) return false;
    const float det = model.determinant();
    if (!std::isfinite(det) || std::abs(det) < 1e-12f) return false;
    const Eigen::Matrix4f inverse = model.inverse();
    if (!inverse.allFinite()) return false;

    // 把世界射线变换到模型坐标系；保持参数 t 不变（不归一化局部方向）。
    const Eigen::Vector4f origin_h = inverse * ray.origin.homogeneous();
    if (!origin_h.allFinite() || std::abs(origin_h.w()) < 1e-8f) return false;
    const Eigen::Vector3f local_origin = origin_h.head<3>() / origin_h.w();
    const Eigen::Vector3f local_dir =
        inverse.block<3, 3>(0, 0) * ray.direction;
    if (!local_origin.allFinite() || !local_dir.allFinite() ||
        local_dir.squaredNorm() < 1e-16f) {
        return false;
    }

    float best_t = std::numeric_limits<float>::infinity();
    for (std::size_t face_index = 0; face_index < mesh.faces.size(); ++face_index) {
        const auto& face = mesh.faces[face_index];
        if (face[0] >= mesh.positions.size() || face[1] >= mesh.positions.size() ||
            face[2] >= mesh.positions.size()) {
            continue;
        }
        const Eigen::Vector3f& a = mesh.positions[face[0]];
        const Eigen::Vector3f& b = mesh.positions[face[1]];
        const Eigen::Vector3f& c = mesh.positions[face[2]];
        const Eigen::Vector3f  e1 = b - a;
        const Eigen::Vector3f  e2 = c - a;
        const Eigen::Vector3f  pvec = local_dir.cross(e2);
        const float            det_t = e1.dot(pvec);
        if (std::abs(det_t) < 1e-10f) continue;
        const float inv_det = 1.0f / det_t;
        const Eigen::Vector3f tvec = local_origin - a;
        const float           u    = tvec.dot(pvec) * inv_det;
        if (u < -kEpsilon || u > 1.0f + kEpsilon) continue;
        const Eigen::Vector3f qvec = tvec.cross(e1);
        const float           v    = local_dir.dot(qvec) * inv_det;
        if (v < -kEpsilon || u + v > 1.0f + kEpsilon) continue;
        const float t = e2.dot(qvec) * inv_det;
        if (t > kEpsilon && t < best_t && std::isfinite(t)) {
            best_t = t;
        }
    }
    if (!std::isfinite(best_t)) return false;
    const Eigen::Vector3f point = ray.origin + best_t * ray.direction;
    if (!point.allFinite()) return false;
    hit_point = point;
    return true;
}

bool mouse_to_camera_plane(const Camera& camera, float viewport_width, float viewport_height,
                           float mouse_x, float mouse_y, Eigen::Vector3f& world_point)
{
    Eigen::Vector3f right, up, forward;
    if (!camera_basis(camera, right, up, forward)) return false;
    Ray ray;
    if (!make_viewport_ray(camera, viewport_width, viewport_height, mouse_x, mouse_y, ray)) {
        return false;
    }
    // 参考平面经过 camera.target，法线为相机前向：鼠标像素对应的世界点在该平面上
    // 投影后与鼠标像素完全一致，且缩放/旋转相机时拖尾世界尺度与场景保持一致。
    return intersect_ray_plane(ray, camera.target, forward, world_point);
}
} // namespace viewport_math
