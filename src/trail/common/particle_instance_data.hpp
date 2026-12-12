#pragma once

#include <Eigen/Core>

/*!
 * \ingroup trail
 * \file trail/common/particle_instance_data.hpp
 * \~chinese
 * \brief 单个粒子的实例数据。
 *
 * 由 C 维护，B 负责填充。渲染时整个粒子数组以 GL_POINTS 直接上传 GPU，
 * 不需要索引。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 一个粒子的实例数据。
 *
 * 坐标为世界坐标系。字段含义、单位与生命周期约定详见
 * `docs/INTERFACE.md`。
 *
 * 约定：
 * - `color` 各通道取值 [0, 1]（0 最小、1 最大），A 通道用于透明度渐隐。
 * - `normalized_age`：0 = 刚生成，1 = 寿命结束；达到 1 的粒子由 B 移除，
 *   读取方 C 不应再渲染 `normalized_age >= 1` 的粒子。
 * - `size` 为世界空间尺寸；到屏幕像素的换算由 C 的 effects 阶段决定。
 */
struct ParticleInstanceData
{
    /*! \~chinese 粒子在世界坐标系中的位置。 */
    Eigen::Vector3f position;
    /*! \~chinese 粒子大小（世界空间尺寸；到屏幕像素的换算由 C 的 effects 阶段决定）。 */
    float           size;
    /*! \~chinese 粒子颜色，RGBA（A 通道用于透明度渐隐）。 */
    Eigen::Vector4f color;
    /*! \~chinese 归一化年龄：0 = 刚生成，1 = 寿命结束（应被淘汰）。 */
    float           normalized_age;
};
