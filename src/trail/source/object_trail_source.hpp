#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include <Eigen/Core>

#include "../common/trail_update_context.hpp"

class Scene;
class Object;

/*!
 * \file trail/source/object_trail_source.hpp
 * \ingroup trail
 * \~chinese
 * \brief 拖尾数据源类型与「任意场景物体」数据源（第一版，无渲染依赖）。
 *
 * `ObjectTrailSource` 把 Dandelion 场景物体的当前世界变换转换为拖尾系统已有的
 * `TrailUpdateContext`：每帧解析目标物体（按稳定 ID，不长期保存裸指针）、把局部
 * 发射偏移经 `Object::model()` 变换到世界坐标、根据相邻采样估计运动方向/速度，
 * 并在物体静止时停止发射。渲染与 A/B 拖尾算法不改动。
 */

/*! \~chinese 拖尾发射位置的数据来源。 */
enum class TrailSourceType
{
    /*! \~chinese 原有 MotionEmitter：由预设运动轨迹驱动。 */
    MotionEmitter,
    /*! \~chinese 任意场景物体：由物体世界变换驱动。 */
    SceneObject,
    /*! \~chinese 视口鼠标：由鼠标像素反投影到相机参考平面驱动。 */
    MouseCursor
};

/*! \~chinese 无效的目标物体 ID 哨兵（Object::id 从 0 开始单调递增，不会被复用）。 */
inline constexpr std::size_t kInvalidObjectId = std::numeric_limits<std::size_t>::max();

/*! \~chinese Scene Object 拖尾视觉尺寸倍率的默认值与允许范围（仅作用于 Scene Object 数据源）。
 *  通用默认 2.0；Bunny 推荐 4.0、Cube 推荐 2.0（在面板中手动调整，不做文件名或包围盒特殊处理）。 */
inline constexpr float kObjectTrailScaleMin     = 0.25f;
inline constexpr float kObjectTrailScaleMax     = 5.0f;
inline constexpr float kObjectTrailScaleDefault = 2.0f;

/*! \~chinese 对 Trail Scale 做有限性与范围夹取，非法值回退默认值。 */
inline float sanitize_object_trail_scale(float value)
{
    if (!std::isfinite(value)) return kObjectTrailScaleDefault;
    return std::clamp(value, kObjectTrailScaleMin, kObjectTrailScaleMax);
}

/*! \~chinese ObjectTrailSource 的配置（GUI 与预设共享）。 */
struct ObjectTrailSourceConfig
{
    /*! \~chinese 目标场景物体的稳定 ID；kInvalidObjectId 表示未绑定。 */
    std::size_t target_object_id = kInvalidObjectId;

    /*! \~chinese 物体局部坐标系中的发射偏移，由物体的模型变换矩阵转换到世界坐标。 */
    Eigen::Vector3f local_offset = Eigen::Vector3f::Zero();

    /*! \~chinese Enable Trail：关闭时停止新增样本/粒子，已有拖尾继续按生命周期淡出。 */
    bool enabled = true;

    /*! \~chinese 判定运动的最小位移阈值（世界单位/固定步），用于抑制静止时的重复发射。 */
    float motion_epsilon = 1e-4f;

    /*! \~chinese Scene Object 模式下允许在三维视口中按住左键拖动目标物体。 */
    bool mouse_drag = false;

    /*! \~chinese Orient to Motion：按实际运动方向（左右）平滑转向，局部 +X 为默认前向。默认关闭。 */
    bool orient_to_motion = false;

    /*! \~chinese Scene Object 拖尾视觉尺寸倍率：仅缩放 Ribbon 宽度与粒子尺寸，不改变物体自身变换/Attach Offset。 */
    float trail_scale = kObjectTrailScaleDefault;
};

/*! \~chinese 一帧的物体采样结果（供集成层和测试检查发射点、速度与方向）。 */
struct ObjectTrailSample
{
    bool            target_valid = false;
    bool            emitting     = false;
    Eigen::Vector3f position         = Eigen::Vector3f::Zero();
    Eigen::Vector3f velocity         = Eigen::Vector3f::Zero();
    Eigen::Vector3f motion_direction = Eigen::Vector3f::Zero();
    float           speed            = 0.0f;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 场景物体拖尾数据源适配器。
 *
 * 只负责采样与上下文装配，不拥有 Object、不保存 Object*、不接触 OpenGL；
 * 通过 `Object::id` 每帧重新解析目标，因此对象被删除或场景清空后引用会安全失效。
 */
class ObjectTrailSource
{
public:
    ObjectTrailSource() = default;
    explicit ObjectTrailSource(const ObjectTrailSourceConfig& config);

    /*! \~chinese 设置配置；目标 ID 变化时自动清空采样历史，其他字段实时生效。 */
    void set_config(const ObjectTrailSourceConfig& config);
    const ObjectTrailSourceConfig& get_config() const;

    /*! \~chinese 清空采样历史与速度估计（保留配置），用于切换数据源/目标/重置模拟。 */
    void clear_state();

    /*! \~chinese 在场景中按 ID 查找物体；找不到时返回 nullptr。 */
    static const Object* find_object(const Scene& scene, std::size_t object_id);

    /*!
     * \~chinese
     * \brief 把物体局部坐标偏移经模型矩阵（含平移、旋转、缩放与齐次除法）转换到世界坐标。
     */
    static bool compute_emitter_position(const Object& object,
                                         const Eigen::Vector3f& local_offset,
                                         Eigen::Vector3f& world_position);

    /*! \~chinese 读取目标物体世界变换矩阵；目标不存在时返回 false。 */
    bool target_world_matrix(const Scene& scene, Eigen::Matrix4f& world_matrix) const;
    /*! \~chinese 读取目标物体中心（模型矩阵原点）世界坐标；目标不存在时返回 false。 */
    bool target_world_position(const Scene& scene, Eigen::Vector3f& world_position) const;
    /*! \~chinese 只读查询当前发射点世界坐标（不推进采样状态，供暂停时的显示使用）。 */
    bool query_emitter_position(const Scene& scene, Eigen::Vector3f& world_position) const;

    /*! \~chinese 推进一次采样并返回详细结果（目标有效性、发射状态、速度与方向估计）。 */
    ObjectTrailSample sample(float dt, const Scene& scene);

    /*! \~chinese 装配现有 TrailUpdateContext，供 RibbonTrail / ParticleTrail 直接消费。 */
    TrailUpdateContext build_context(float dt, const Scene& scene,
                                     const Eigen::Vector3f& camera_position);

    bool            target_valid() const { return target_valid_; }
    bool            is_moving() const { return emitting_; }
    std::size_t     target_object_id() const { return config_.target_object_id; }
    Eigen::Vector3f current_position() const { return last_emitter_position_; }
    Eigen::Vector3f current_velocity() const { return estimated_velocity_; }
    Eigen::Vector3f motion_direction() const { return motion_direction_; }
    float           estimated_speed() const { return speed_; }

private:
    ObjectTrailSourceConfig config_;
    bool                    has_last_sample_       = false;
    bool                    target_valid_          = false;
    bool                    emitting_              = false;
    Eigen::Vector3f         last_emitter_position_ = Eigen::Vector3f::Zero();
    Eigen::Vector3f         estimated_velocity_    = Eigen::Vector3f::Zero();
    Eigen::Vector3f         motion_direction_      = Eigen::Vector3f::Zero();
    float                   speed_                 = 0.0f;
    /*! \~chinese 运动学速度桥接剩余时间：跨越物体固定步进与拖尾固定步的相位差。 */
    float                   bridge_remaining_      = 0.0f;
};
