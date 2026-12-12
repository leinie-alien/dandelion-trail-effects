#pragma once

#include <vector>

#include <Eigen/Core>

/*!
 * \ingroup trail
 * \file trail/common/ribbon_mesh_data.hpp
 * \~chinese
 * \brief 条带拖尾的 CPU 端网格数据。
 *
 * 由 C 维护，A 负责填充。数据上传 GPU 由 C 的 effects 模块完成。
 * 渲染时按三角形索引（GL_TRIANGLES + GL_UNSIGNED_INT）绘制。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 一条条带拖尾的顶点数据。
 *
 * 所有坐标均为世界坐标系。字段含义、单位与生命周期约定详见
 * `docs/INTERFACE.md`。
 *
 * 不变量（由填充方 A 保证，读取方 C 依赖）：
 * - `positions` / `uvs` / `colors` 三个数组长度必须一致。
 * - `indices` 中的每个值必须小于顶点数（即 < `positions.size()`）。
 * - `indices.size()` 必须是 3 的倍数（按 GL_TRIANGLES 绘制）。
 * - 允许为空：没有任何样本时各数组均为空，读取方必须跳过绘制。
 */
struct RibbonMeshData
{
    /*! \~chinese 顶点位置（世界坐标系）。 */
    std::vector<Eigen::Vector3f> positions;
    /*! \~chinese 顶点纹理坐标。 */
    std::vector<Eigen::Vector2f> uvs;
    /*! \~chinese 顶点颜色，RGBA（A 通道用于透明度渐隐）。 */
    std::vector<Eigen::Vector4f> colors;
    /*! \~chinese 三角形索引，与 GL_UNSIGNED_INT 对应。 */
    std::vector<unsigned int>    indices;
};
