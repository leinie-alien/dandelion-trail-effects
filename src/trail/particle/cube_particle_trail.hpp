#pragma once

#include <cstddef>
#include <random>
#include <vector>

#include <Eigen/Core>

#include "../common/trail_update_context.hpp"

/*!
 * \file trail/particle/cube_particle_trail.hpp
 * \ingroup trail
 * \~chinese
 * \brief 粒子拖尾「第三种例子」——三维立方体粒子拖尾（成员 B 数据层）。
 *
 * 与第一种例子（ParticleTrail，白色圆点 Billboard）思路一致，区别在于每个粒子不是一张
 * 平面贴图，而是一个**三维立方体**：因此除位置外，还需要每颗粒子独立的
 *   - 大小（世界边长，随机）；
 *   - 朝向（欧拉角，随机，出生时锁定）；
 * 以及随生命淡出（末尾淡出）所需的透明度。
 *
 * 本模块仍然只负责 **CPU 端粒子数据生成**，不写任何渲染代码：
 *   - 每帧根据 TrailUpdateContext 发射、推进、淘汰粒子；
 *   - 通过 get_particles() 输出 CubeParticleInstance 数组，交渲染侧（成员 C 或隔离 demo）绘制。
 *
 * 边界（与前两种例子一致）：
 *   - 不写渲染：立方体网格加载、实例化绘制、光照、GPU 上传由渲染侧负责。
 *   - 不修改公共结构：只读 TrailUpdateContext 的 dt / emitter_position / emitting 等字段。
 *   - 自定义输出结构 CubeParticleInstance 放在本头文件（B 自己的数据），不进 common。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 单颗立方体粒子的对外输出数据（世界坐标系）。
 *
 * 渲染侧按 position 平移、按 euler 旋转、按 size 缩放出立方体，用 color（含 alpha）着色。
 */
struct CubeParticleInstance
{
    /*! \~chinese 世界坐标位置（立方体中心）。 */
    Eigen::Vector3f position;
    /*! \~chinese 立方体世界边长（最终边长；渲染时据网格本身的尺寸换算缩放）。 */
    float           size;
    /*! \~chinese 随机朝向：绕 X/Y/Z 的欧拉角（弧度），出生时锁定，不随时间变化。 */
    Eigen::Vector3f euler;
    /*! \~chinese 颜色 RGBA；A 通道已包含“末尾淡出”，渲染侧直接用作透明度。 */
    Eigen::Vector4f color;
    /*! \~chinese 归一化年龄：0 刚生成，1 寿命结束（达到 1 的已被移除，不会出现在输出里）。 */
    float           normalized_age;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 立方体粒子拖尾的全部可调参数。
 */
struct CubeTrailConfig
{
    /*! \~chinese 发射速率（颗/秒）。 */
    float           emit_rate = 55.0f;
    /*! \~chinese 寿命（秒）。 */
    float           lifetime  = 1.7f;

    // ---- 大小（世界边长）随机区间 ----
    /*! \~chinese 立方体边长下限。 */
    float           size_min  = 0.12f;
    /*! \~chinese 立方体边长上限。 */
    float           size_max  = 0.32f;

    /*! \~chinese 出生时不透明度（之后按 life 末尾淡出）。 */
    float           start_alpha = 1.0f;
    /*! \~chinese 立方体基础颜色（白色/浅灰）。 */
    Eigen::Vector3f color       = Eigen::Vector3f(0.92f, 0.92f, 0.95f);

    // ---- 物理 ----
    /*! \~chinese 初速度大小：让粒子从发射点轻微散开。 */
    float           initial_speed = 0.35f;
    /*! \~chinese 初速度随机幅度。 */
    float           speed_spread  = 0.75f;
    /*! \~chinese 重力加速度。 */
    Eigen::Vector3f gravity       = Eigen::Vector3f(0.0f, -2.5f, 0.0f);

    // ---- 末尾淡出 ----
    /*! \~chinese 淡出起点（归一化年龄）：t < fade_start 时几乎不透明，t 在 [fade_start,1] 内平滑淡出到 0。 */
    float           fade_start = 0.6f;

    // ---- 容量与安全 ----
    /*! \~chinese 同时存活粒子上限。 */
    std::size_t     max_particles       = 900;
    /*! \~chinese 单帧最大生成数。 */
    int             max_spawn_per_frame = 120;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 立方体粒子拖尾生成器（随机大小 / 随机朝向 / 末尾淡出）。
 *
 * 每帧 update(context)：推进 → 淘汰 → 发射 → 重建输出。输出通过 get_particles() 只读获取。
 */
class CubeParticleTrail
{
public:
    /*! \~chinese 用默认配置构造。 */
    CubeParticleTrail();
    /*! \~chinese 用自定义配置构造（构造时安全夹取）。 */
    explicit CubeParticleTrail(const CubeTrailConfig& config);

    /*! \~chinese 每帧推进一次（dt 守卫 → 物理 → 淘汰 → 发射 → 重建输出）。 */
    void update(const TrailUpdateContext& context);

    /*! \~chinese 返回当前存活粒子的只读引用（下次 update/clear 前有效）。 */
    const std::vector<CubeParticleInstance>& get_particles() const;

    /*! \~chinese 清空粒子与发射累积器，保留配置。 */
    void clear();

    /*! \~chinese 设置配置（安全夹取，不清空已存活粒子）。 */
    void set_config(const CubeTrailConfig& config);

    /*! \~chinese 返回当前配置的只读引用（供 GUI 回显）。 */
    const CubeTrailConfig& get_config() const;

private:
    /*! \~chinese 内部粒子状态：出生时锁定 size / euler / lifetime / color。 */
    struct Particle
    {
        Eigen::Vector3f position;
        Eigen::Vector3f velocity;
        Eigen::Vector3f euler;   // 随机朝向（弧度）
        float           age      = 0.0f;
        float           lifetime = 1.0f;
        float           size     = 0.0f;
        Eigen::Vector4f color    = Eigen::Vector4f::Ones(); // RGB + 基础 A
    };

    /*! \~chinese 按速率发射一批粒子（受单帧上限与总量上限约束）。 */
    void emit(const TrailUpdateContext& context, float dt);
    /*! \~chinese 生成一颗粒子（随机大小/朝向）。 */
    void spawn_one(const TrailUpdateContext& context);
    /*! \~chinese 推进单颗粒子（年龄 + 前向欧拉物理）。 */
    void advance(Particle& particle, float dt);
    /*! \~chinese 压平输出，并施加“末尾淡出”。 */
    void rebuild();
    /*! \~chinese 配置安全夹取。 */
    void sanitize_config();

    /*! \~chinese [0,1) 均匀随机数。 */
    float rand01();
    /*! \~chinese 随机单位方向向量。 */
    Eigen::Vector3f random_unit_vector();

    CubeTrailConfig                    m_config;
    std::vector<Particle>              m_pool;
    std::vector<CubeParticleInstance>  m_out;
    float                              m_accum = 0.0f; // 发射累积器（保留不足 1 颗的余量）
    std::mt19937                       m_rng;
};
