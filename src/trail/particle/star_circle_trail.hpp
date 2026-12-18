#pragma once

#include <cstddef>
#include <random>
#include <vector>

#include <Eigen/Core>

#include "../common/trail_update_context.hpp"

/*!
 * \file trail/particle/star_circle_trail.hpp
 * \ingroup trail
 * \~chinese
 * \brief 粒子拖尾「第二种例子」——黄色星星 + 白色圆点的混合发光拖尾（成员 B 数据层）。
 *
 * 本模块与第一种例子（particle_trail.hpp 的白色圆点 ParticleTrail）并列，仍然只负责
 * **CPU 端粒子数据生成**，不写任何渲染代码：
 *   - 每帧根据 TrailUpdateContext 发射两种粒子（Star 星形 / Circle 圆点），推进物理、淘汰死亡粒子；
 *   - 通过 get_particles() 输出 GlowParticleInstance 数组，附带每颗粒子的"种类"，交成员 C 渲染。
 *
 * 相比第一种例子，本例子额外需要的数据（这些是"混合/发光"效果所需，均属数据层信息）：
 *   - kind：区分星星与圆点（渲染时选不同纹理）；
 *   - 每颗粒子独立的随机尺寸（星星大、圆点明显更小，上限不超过星星下限的 70%）；
 *   - 圆点每颗独立的随机透明度（星星保持稳定，圆点做闪烁点缀）。
 *
 * 边界（务必牢记，与第一种例子一致）：
 *   - 不写渲染：纹理加载、Billboard、外发光 Shader、加法混合、GPU 上传全部由 C 的渲染侧负责。
 *   - 不修改公共结构：src/trail/common/ 的字段由 C 维护，本模块只读 TrailUpdateContext。
 *   - 本模块自定义的输出结构 GlowParticleInstance 放在本头文件里（B 自己的数据），不进 common。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 粒子种类：决定渲染时采样哪张纹理。
 */
enum class SpriteKind
{
    /*! \~chinese 黄色星星（resources/trail/textures/yellow star.png）：拖尾主体，较大、明亮。 */
    Star,
    /*! \~chinese 白色圆点（resources/trail/textures/white circle.png）：细小、随机透明度、做闪烁点缀。 */
    Circle
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 单颗粒子的对外输出数据（成员 B 自定义，含渲染所需的"种类"信息）。
 *
 * 坐标均为世界坐标系。渲染方按 kind 选择纹理，用 position/size 生成面向相机的 Billboard，
 * 用 color（含 alpha）着色，normalized_age 仅作调试/统计参考。
 */
struct GlowParticleInstance
{
    /*! \~chinese 世界坐标位置。 */
    Eigen::Vector3f position;
    /*! \~chinese 世界空间边长（Billboard 四边形/点精灵的尺寸）。 */
    float           size;
    /*! \~chinese 颜色 RGBA；A 通道已包含"随机基础透明度 × 生命淡出"，渲染方直接叠加即可。 */
    Eigen::Vector4f color;
    /*! \~chinese 归一化年龄：0 刚生成，1 寿命结束（达到 1 的粒子已被移除，不会出现在输出里）。 */
    float           normalized_age;
    /*! \~chinese 粒子种类，决定纹理。 */
    SpriteKind      kind;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 混合发光拖尾的全部可调参数（集中一处，便于 GUI 面板读写）。
 *
 * 尺寸关系是本例子的关键约束：圆点整体要明显小于星星（上限不超过星星最小的 70%）。
 * 默认值已满足该关系（circle_size_max=0.105 ≤ star_size_min*0.70=0.3*0.7=0.21），
 * 构造时 sanitize_config() 也会强制夹取，避免使用者把圆点调得比星星还大。
 */
struct StarCircleConfig
{
    // ---- 星星（主体，明亮、较大）----
    /*! \~chinese 星星发射速率（颗/秒）。不宜过大，否则太稠密看不清星形；默认较稀疏。 */
    float           star_emit_rate = 16.0f;
    /*! \~chinese 星星寿命（秒）。 */
    float           star_lifetime  = 1.4f;
    /*! \~chinese 星星尺寸随机区间下限（世界边长）。 */
    float           star_size_min  = 0.3f;
    /*! \~chinese 星星尺寸随机区间上限（世界边长）。 */
    float           star_size_max  = 0.60f;
    /*! \~chinese 星星基础不透明度（星形纹理本身不透明，通常取 1）。 */
    float           star_alpha     = 1.0f;
    /*! \~chinese 星星颜色 tint（白色 = 直接用纹理原色黄色）。 */
    Eigen::Vector3f star_color     = Eigen::Vector3f(1.0f, 1.0f, 1.0f);

    // ---- 圆点（点缀，细小、随机透明度）----
    /*! \~chinese 圆点发射速率（颗/秒）。 */
    float           circle_emit_rate = 10.0f;
    /*! \~chinese 圆点寿命（秒）。 */
    float           circle_lifetime  = 1.1f;
    /*! \~chinese 圆点尺寸随机区间下限（世界边长），应远小于星星。 */
    float           circle_size_min  = 0.070f;
    /*! \~chinese 圆点尺寸随机区间上限（世界边长），默认约为星星下限的 35%。 */
    float           circle_size_max  = 0.105f;
    /*! \~chinese 圆点随机基础透明度下限（0~1）。 */
    float           circle_alpha_min = 0.25f;
    /*! \~chinese 圆点随机基础透明度上限（0~1）。 */
    float           circle_alpha_max = 0.85f;
    /*! \~chinese 圆点颜色 tint（略带暖白，配合外发光呈浅黄）。 */
    Eigen::Vector3f circle_color     = Eigen::Vector3f(1.0f, 0.96f, 0.78f);

    // ---- 两类粒子共享的物理参数 ----
    /*! \~chinese 初速度大小：让粒子从发射点向外散开，形成有体积的拖尾（也避免在发射点堆叠过曝）。 */
    float           initial_speed = 0.75f;
    /*! \~chinese 初速度随机幅度：在 initial_speed 基础上再加 [0, speed_spread] 的随机。 */
    float           speed_spread  = 1.15f;
    /*! \~chinese 重力加速度；默认轻微向上飘 (+0.4)，让粒子呈缓缓升起的光尘感。 */
    Eigen::Vector3f gravity       = Eigen::Vector3f(0.0f, 0.4f, 0.0f);

    // ---- 容量与安全 ----
    /*! \~chinese 同时存活粒子上限。 */
    std::size_t     max_particles       = 600;
    /*! \~chinese 单帧最大生成数，防止卡顿后一帧爆量。 */
    int             max_spawn_per_frame = 80;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 混合发光拖尾生成器（星星 + 圆点）。
 *
 * 每帧由集成方调用 update(context)；内部完成"发射 → 物理推进 → 淘汰 → 重建输出"。
 * 输出通过 get_particles() 以只读引用暴露，下一次 update/clear 之前有效。
 */
class StarCircleTrail
{
public:
    /*! \~chinese 用默认 StarCircleConfig 构造。 */
    StarCircleTrail();

    /*! \~chinese 用自定义配置构造（构造时对配置做安全夹取）。 */
    explicit StarCircleTrail(const StarCircleConfig& config);

    /*!
     * \~chinese
     * \brief 每帧推进一次。
     *
     * 顺序：dt 守卫 → 推进已存在粒子 → 淘汰死亡粒子 → 发射新粒子 → 重建输出。
     */
    void update(const TrailUpdateContext& context);

    /*! \~chinese 返回当前存活粒子的只读引用（下次 update/clear 前有效）。 */
    const std::vector<GlowParticleInstance>& get_particles() const;

    /*! \~chinese 清空所有粒子与发射累积器，但保留配置。 */
    void clear();

    /*! \~chinese 设置配置（安全夹取；不清空已存活粒子）。 */
    void set_config(const StarCircleConfig& config);

    /*! \~chinese 返回当前配置的只读引用（供 GUI 回显）。 */
    const StarCircleConfig& get_config() const;

private:
    /*! \~chinese 内部粒子状态：出生时锁定 size / lifetime / color(含随机 alpha)，之后改配置不追溯。 */
    struct Particle
    {
        Eigen::Vector3f position;
        Eigen::Vector3f velocity;
        float           age      = 0.0f;
        float           lifetime = 1.0f;
        float           size     = 0.0f;
        Eigen::Vector4f color    = Eigen::Vector4f::Ones(); // RGB + 锁定基础 A
        SpriteKind      kind     = SpriteKind::Star;
    };

    /*! \~chinese 按速率发射两类粒子（受单帧上限与总量上限双重约束）。 */
    void emit(const TrailUpdateContext& context, float dt);
    /*! \~chinese 以给定参数生成一颗粒子压入池中（kind 决定尺寸/颜色/寿命来源）。 */
    void spawn_one(const TrailUpdateContext& context, SpriteKind kind);
    /*! \~chinese 推进单颗粒子一步（年龄 + 前向欧拉物理）。 */
    void advance(Particle& particle, float dt);
    /*! \~chinese 把内部粒子压平成对外输出数组，透明通道乘上生命淡出。 */
    void rebuild();
    /*! \~chinese 对配置做安全检查（负值/非有限值夹取，并限制圆点尺寸不超过星星下限的 70%）。 */
    void sanitize_config();

    /*! \~chinese 返回 [0,1) 均匀随机数。 */
    float rand01();
    /*! \~chinese 返回一个随机单位方向向量（用于初速度散射）。 */
    Eigen::Vector3f random_unit_vector();

    StarCircleConfig                  m_config;            // 当前配置
    std::vector<Particle>             m_pool;              // 存活粒子
    std::vector<GlowParticleInstance> m_out;               // 对外输出
    float                             m_star_accum   = 0.0f; // 星星发射累积器（保留不足 1 颗的余量）
    float                             m_circle_accum = 0.0f; // 圆点发射累积器
    std::mt19937                      m_rng;                 // 随机数发生器
};
