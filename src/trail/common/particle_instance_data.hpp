#pragma once

#include <Eigen/Core>

/*!
 * \ingroup trail
 * \file trail/common/particle_instance_data.hpp
 * \~chinese
 * \brief 单个粒子的实例数据。
 *
 * 由 C 维护，B 负责填充。渲染方案为面向相机的 Billboard 四边形：
 * 每个粒子由 C 用相机 right/up 生成两个三角形，B 不负责朝向计算。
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
 * - `size` 为粒子在世界空间中的边长；C 用相机 right/up 生成面向相机的
 *   Billboard 四边形（每个粒子两个三角形），并负责 UV、纹理与透明度。
 */
struct ParticleInstanceData
{
    /*! \~chinese 粒子在世界坐标系中的位置。 */
    Eigen::Vector3f position;
    /*! \~chinese 粒子在世界空间中的边长（Billboard 四边形的边长）。 */
    float           size;
    /*! \~chinese 粒子颜色，RGBA（A 通道用于透明度渐隐）。 */
    Eigen::Vector4f color;
    /*! \~chinese 归一化年龄：0 = 刚生成，1 = 寿命结束（应被淘汰）。 */
    float           normalized_age;
};
