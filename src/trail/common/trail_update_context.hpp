#pragma once

#include <Eigen/Core>

/*!
 * \ingroup trail
 * \file trail/common/trail_update_context.hpp
 * \~chinese
 * \brief 拖尾系统的每帧更新上下文。
 *
 * 由 C 维护。motion / ribbon / particle 模块在每一帧读取这个结构，
 * 以生成或更新各自的拖尾几何数据。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 每帧传给拖尾算法（A / B）的更新上下文。
 *
 * 所有坐标均为世界坐标系。字段含义、单位与生命周期约定详见
 * `docs/INTERFACE.md`。
 */
struct TrailUpdateContext
{
    /*! \~chinese 距上一帧的时长，单位：秒。 */
    float dt;

    /*! \~chinese 当前发射点（如物体中心）的世界坐标。 */
    Eigen::Vector3f emitter_position;

    /*! \~chinese 当前相机位置的世界坐标，供条带 / 粒子朝向等计算使用。 */
    Eigen::Vector3f camera_position;

    /*! \~chinese 是否处于发射状态。为 false 时停止新增样本，但已有样本继续衰减。 */
    bool emitting;
};
