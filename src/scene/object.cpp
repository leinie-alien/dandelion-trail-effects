#include "object.h"

#include <array>
#include <cmath>
#include <optional>
#include <format>

#include "../utils/ray.h"
#include "../utils/rendering.hpp"
#include "../simulation/solver.h"
#include "../utils/logger.h"
#include "../utils/math.hpp"

using Eigen::Matrix4f;
using Eigen::Quaternionf;
using Eigen::Vector3f;
using std::array;
using std::make_unique;
using std::optional;
using std::string;
using std::vector;

bool   Object::BVH_for_collision = false;
size_t Object::next_available_id = 0;
std::function<KineticState(const KineticState&, const KineticState&)> Object::step =
    forward_euler_step;

Object::Object(const string& object_name) :
    name(object_name), center(0.0f, 0.0f, 0.0f), scaling(1.0f, 1.0f, 1.0f),
    rotation(1.0f, 0.0f, 0.0f, 0.0f), velocity(0.0f, 0.0f, 0.0f), force(0.0f, 0.0f, 0.0f),
    mass(1.0f)
{
    visible  = true;
    modified = false;
    id       = next_available_id;
    ++next_available_id;
    material = make_unique<PhongMaterial>(
        Vector3f(0.0f, 0.0f, 0.0f), default_face_color, Vector3f(0.0f, 0.0f, 0.0f), 10.0f
    );
    bvh                      = make_unique<BVH>(mesh);
    BVH_boxes.name           = "BVH";
    BVH_boxes.color          = highlight_wireframe_color;
    const string logger_name = std::format("{} (Object ID: {})", name, id);
    logger                   = get_logger(logger_name);
}

Matrix4f Object::model() const
{
    // 构造齐次平移矩阵，平移量位于矩阵的最后一列。
    Matrix4f translation = Matrix4f::Identity();
    translation.block<3, 1>(0, 3) = center;

    // 工具函数返回以角度为单位的 ZYX 欧拉角，而三角函数需要使用弧度。
    const Quaternionf& r = rotation;
    auto [x_angle, y_angle, z_angle] =
        quaternion_to_ZYX_euler(r.w(), r.x(), r.y(), r.z());
    const float x = radians(x_angle);
    const float y = radians(y_angle);
    const float z = radians(z_angle);

    // 分别手动构造绕 X、Y、Z 轴的三个旋转矩阵。
    Matrix4f rotation_x = Matrix4f::Identity();
    rotation_x(1, 1) = std::cos(x);
    rotation_x(1, 2) = -std::sin(x);
    rotation_x(2, 1) = std::sin(x);
    rotation_x(2, 2) = std::cos(x);

    Matrix4f rotation_y = Matrix4f::Identity();
    rotation_y(0, 0) = std::cos(y);
    rotation_y(0, 2) = std::sin(y);
    rotation_y(2, 0) = -std::sin(y);
    rotation_y(2, 2) = std::cos(y);

    Matrix4f rotation_z = Matrix4f::Identity();
    rotation_z(0, 0) = std::cos(z);
    rotation_z(0, 1) = -std::sin(z);
    rotation_z(1, 0) = std::sin(z);
    rotation_z(1, 1) = std::cos(z);

    // 使用 scaling 构造缩放矩阵。
    Matrix4f scale = Matrix4f::Identity();
    scale(0, 0) = scaling.x();
    scale(1, 1) = scaling.y();
    scale(2, 2) = scaling.z();

    // 矩阵从右向左作用于列向量，因此变换顺序为：缩放 → 绕 Z 轴旋转 → 绕 Y 轴旋转 → 绕 X 轴旋转 → 平移。
    return translation * rotation_x * rotation_y * rotation_z * scale;
}

void Object::update(vector<Object*>& all_objects)
{
    // 最小运动学推进：根据当前位姿/速度/外力调用求解器（默认前向欧拉）得到下一状态。
    // 碰撞检测与响应不在本阶段范围内，保留 all_objects 参数以兼容既有调用约定。
    (void)all_objects;
    if (!center.allFinite() || !velocity.allFinite() || !force.allFinite()) {
        return;
    }
    const float inverse_mass =
        (std::isfinite(mass) && std::abs(mass) > 1e-8f) ? 1.0f / mass : 0.0f;
    const KineticState current_state{center, velocity, force * inverse_mass};
    const KineticState next_state = step(prev_state, current_state);
    if (!next_state.position.allFinite() || !next_state.velocity.allFinite()) {
        return;
    }
    prev_state = current_state;
    center     = next_state.position;
    velocity   = next_state.velocity;
}

void Object::rebuild_BVH()
{
    bvh->recursively_delete(bvh->root);
    bvh->build();
    BVH_boxes.clear();
    refresh_BVH_boxes(bvh->root);
}

void Object::refresh_BVH_boxes(BVHNode* node)
{
    if (node == nullptr) {
        return;
    }
    BVH_boxes.add_AABB(node->aabb.p_min, node->aabb.p_max);
    refresh_BVH_boxes(node->left);
    refresh_BVH_boxes(node->right);
}
