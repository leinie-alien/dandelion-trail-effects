#pragma once

#include <cstddef>
#include <random>
#include <vector>

#include <Eigen/Core>

#include "../common/particle_instance_data.hpp"
#include "../common/trail_update_context.hpp"

/*!
 * \file trail/particle/particle_trail.hpp
 * \ingroup trail
 * \~chinese
 * \brief 粒子拖尾（Particle Trail）——成员 B 的实现头文件。
 *
 * 本模块只负责 **CPU 端粒子数据生成**：
 *   - 根据每帧的 TrailUpdateContext 发射/推进/淘汰粒子；
 *   - 通过 get_particles() 把存活粒子整理成 std::vector<ParticleInstanceData> 交给成员 C 渲染。
 *
 * 边界（务必牢记）：
 *   - **不写任何渲染代码**：Billboard 朝向、UV、纹理采样、Shader、混合/深度、GPU 上传全部由 C 的
 *     TrailRenderer 负责。本类只产出 position / size / color / normalized_age 四个字段。
 *   - **不修改公共结构**：src/trail/common/ 的字段由 C 维护，本模块只读引用。
 *   - 圆形外观由 C 用 resources/trail/textures/white circle.png 呈现，本模块不加载任何贴图。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 粒子系统的全部可调参数（集中在此，避免魔法数字散落，便于 C 的 GUI 面板读写）。
 *
 * 所有默认值都带有“为什么是这个值”的说明。构造 ParticleTrail 时这些参数会被 sanitize_config()
 * 做一次安全检查（负值/零/非有限值会被夹取或回退默认），保证后续逻辑永不除零、永不为负。
 */
struct ParticleConfig
{
    /*! \~chinese 发射速率（个/秒）：每秒期望生成的新粒子数量。200 在 60FPS 下约每帧 3~4 个，
     *  拖尾密度适中、既不太稀疏也不至于过密。 */
    float emit_rate = 200.0f;

    /*! \~chinese 粒子寿命（秒）：单个粒子从生成到被淘汰经历的时间。1.5s 足以形成明显的拖尾尾巴。 */
    float lifetime = 1.5f;

    /*! \~chinese 初始尺寸（世界空间中的 Billboard 四边形边长）。0.05 对默认场景尺度是合适的点大小，
     *  实际使用时可按场景尺度微调。 */
    float size0 = 0.05f;

    /*! \~chinese 尺寸末端系数：normalized_age=1 时 size = size0 * end_scale。
     *  默认 1.0 表示尺寸保持不变；设为 >1（如 1.5）会让粒子“先扩散后淡出”，观感更丰富。 */
    float end_scale = 1.0f;

    /*! \~chinese 初始透明度（color.a 的起点）。1.0 表示刚生成时完全不透明，随后随年龄线性淡出到 0。 */
    float start_alpha = 1.0f;

    /*! \~chinese 基础颜色（RGB）。第一版固定为白色 (1,1,1)；圆形形状由 C 用圆形 alpha 贴图呈现，
     *  本模块只决定颜色，不决定形状。 */
    Eigen::Vector3f base_color = Eigen::Vector3f::Ones();

    /*! \~chinese 同时存活粒子数上限。达到后不再生成新粒子，保证性能与稳定。 */
    std::size_t max_particles = 2000;

    /*! \~chinese 初始速度大小（世界单位/秒）。默认 0 时新粒子从发射点原地“冒出”，随重力自然下落；
     *  设成正值再配合 initial_direction 可以让粒子喷射出去。 */
    float initial_speed = 0.0f;

    /*! \~chinese 初始速度方向（内部会被归一化为单位向量，长度无需为 1）。默认朝上 (0,1,0)。 */
    Eigen::Vector3f initial_direction = Eigen::Vector3f(0.0f, 1.0f, 0.0f);

    /*! \~chinese 重力加速度（世界单位/秒²）。默认 (0,-9.8,0) 让粒子受重力下落；设为 (0,0,0)
     *  则退化为匀速直线运动。 */
    Eigen::Vector3f gravity = Eigen::Vector3f(0.0f, -9.8f, 0.0f);

    /*! \~chinese 初速度随机扩散幅度（各轴在 [-1,1] 均匀扰动后乘以该系数）。默认 0 关闭，
     *  开启后拖尾更有体积感（可选特性 REQ-CFG-003）。 */
    float speed_spread = 0.0f;

    /*! \~chinese 单帧最大生成数：防止卡顿后出现一个超大 dt 导致单帧生成上千粒子（REQ-NFR-004）。 */
    int max_spawn_per_frame = 200;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 粒子拖尾生成器。
 *
 * 每帧由集成方（或运动源）调用 update(context)；update 内部完成“发射 → 推进 → 淘汰 → 重建输出”。
 * 渲染所需的数据通过 get_particles() 以只读引用形式暴露，下一次 update/clear 之前有效。
 *
 * 内部状态（Particle 容器、发射累积器、随机数发生器等）均为私有，外部只能通过公开方法与
 * get_particles() 访问，符合 REQ-IF-005。
 */
class ParticleTrail
{
public:
    /*! \~chinese 用默认 ParticleConfig 构造。 */
    ParticleTrail();

    /*! \~chinese 用自定义配置构造（构造时会对配置做安全夹取）。 */
    explicit ParticleTrail(const ParticleConfig& config);

    /*!
     * \~chinese
     * \brief 每帧推进一次。
     *
     * 执行顺序固定为：
     *   1) dt 守卫（dt<=0 或非有限则直接返回，既不改年龄也不发射）；
     *   2) 推进所有已存在粒子（年龄 + 物理）；
     *   3) 淘汰 normalized_age>=1（即 age>=lifetime）的死亡粒子；
     *   4) 若 emitting 则发射新粒子（放在推进/淘汰之后，保证新粒子本帧 age=0）；
     *   5) 重建对外输出数组。
     */
    void update(const TrailUpdateContext& context);

    /*! \~chinese 返回当前存活粒子的只读引用（下一次 update/clear 前有效；无粒子时为空数组）。 */
    const std::vector<ParticleInstanceData>& get_particles() const;

    /*! \~chinese 清空所有粒子与发射累积器，但保留配置（可继续发射）。幂等。 */
    void clear();

    /*! \~chinese 设置配置（会对配置做安全夹取；不清空已存活粒子，其出生契约在生成时已锁定）。 */
    void set_config(const ParticleConfig& config);

    /*! \~chinese 返回当前配置的只读引用（供 GUI 回显）。 */
    const ParticleConfig& get_config() const;

private:
    /*!
     * \~chinese
     * \brief 单个粒子的内部状态（私有，C 不可触达）。
     *
     * 关键点：lifetime / size0 / base_color 在“出生”时从配置拷贝并锁定，之后改用配置也不会影响
     * 已存活粒子——避免运行中改参数导致 normalized_age 跳变或除零（见 tasks Q3）。
     */
    struct Particle
    {
        Eigen::Vector3f position;                          // 世界坐标位置
        Eigen::Vector3f velocity;                          // 世界坐标速度
        float           age = 0.0f;                        // 已存活时间（秒），从 0 单调递增
        float           lifetime = 1.0f;                    // 出生时锁定的寿命（秒），恒 > 0
        float           size0 = 0.0f;                      // 出生时锁定的初始尺寸
        Eigen::Vector4f base_color = Eigen::Vector4f::Ones(); // 出生时锁定的基础颜色（含 alpha 起点）
    };

    /*! \~chinese 根据累积器按速率发射新粒子（受单帧上限与总量上限双重约束）。 */
    void emit_particles(const TrailUpdateContext& context, float dt);

    /*! \~chinese 推进单个粒子一步（年龄推进 + 前向欧拉物理积分）。 */
    void advance_particle(Particle& particle, float dt);

    /*! \~chinese 把内部粒子状态压平为对外 ParticleInstanceData 数组，并保证字段合法。 */
    void rebuild_instance_buffer();

    /*! \~chinese 对配置做安全检查（负值/零/非有限值夹取或回退默认）。 */
    void sanitize_config();

    /*! \~chinese 生成初速度的随机扩散向量（默认关闭时返回零向量）。 */
    Eigen::Vector3f random_spread();

    /*! \~chinese 透明度随归一化年龄 t 的变化曲线（线性淡出）。 */
    static float evaluate_alpha(float t, const ParticleConfig& config);

    /*! \~chinese 尺寸随归一化年龄 t 的变化曲线（线性插值 size0→size0*end_scale）。 */
    static float evaluate_size(float t, const ParticleConfig& config);

    ParticleConfig                    m_config;              // 当前配置
    std::vector<Particle>             m_pool;                // 内部真实粒子状态（存活粒子）
    std::vector<ParticleInstanceData> m_buffer;              // 每帧重建的对外输出数组
    float                             m_emit_accumulator = 0.0f; // 发射累积器（不足 1 个的余量跨帧保留）
    std::mt19937                      m_rng;                 // 初速度随机扩散用的随机数发生器
};
