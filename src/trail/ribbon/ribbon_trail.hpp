#pragma once

#include <cstddef>
#include <deque>
#include <vector>

#include <Eigen/Core>

#include "../common/ribbon_mesh_data.hpp"
#include "../common/trail_update_context.hpp"

/*!
 * \ingroup trail
 * \file trail/ribbon/ribbon_trail.hpp
 * \~chinese
 * \brief 条带拖尾（Ribbon Trail）——成员 A 的实现头文件。
 *
 * 本模块只负责 CPU 端的“轨迹采样 + 生命周期 + 条带网格生成”：
 *
 * \code{.unparsed}
 *   TrailUpdateContext ──update()──▶ 内部样本队列 ──rebuild_mesh()──▶ RibbonMeshData
 *                                                                          │
 *                                                          get_mesh_data() │
 *                                                                          ▼
 *                                                    C 的 TrailRenderer（GPU 渲染）
 * \endcode
 *
 * 边界（与 docs/INTERFACE.md、docs/DEVELOPMENT.md 保持一致）：
 * - 不写任何 OpenGL / Shader / 纹理代码，渲染统一交给 C 的 TrailRenderer；
 * - 不修改 src/trail/common/ 的公共结构（归 C 维护）；
 * - 输出必须满足公共数据不变量：
 *   positions / uvs / colors 三个数组长度相等；indices 是 3 的倍数且所有索引都小于顶点数；
 *   无样本时四个数组全为空（C 会跳过空数据）。
 */

/*!
 * \ingroup trail
 * \~chinese
 * \brief 条带宽度沿长度方向的附加形状曲线。
 *
 * 记 s 为“从头端（最新样本，s=0）到尾端（最旧样本，s=1）”的归一化位置。
 * 最终宽度 = 线性插值(width_start → width_end) × shape(s)^width_power。
 * 默认 Linear 表示不做额外塑形，只保留 width_start / width_end 的线性变化。
 */
enum class RibbonWidthCurve
{
    Linear,   /*!< 不额外塑形：shape(s) ≡ 1。 */
    Sine,     /*!< shape(s) = sin(π(0.5 + 0.5s))：头端 1，尾端 0，收窄平滑。 */
    EaseIn,   /*!< shape(s) = (1 - s)²：尾端收窄得更快。 */
    EaseOut,  /*!< shape(s) = sqrt(1 - s)：尾端收窄得更慢。 */
    Triangle  /*!< shape(s) = 1 - s：线性收到 0。 */
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 条带拖尾的全部可调参数。
 *
 * 风格与 B 的 ParticleConfig 一致：所有参数集中在这里，构造 / set_config 时做一次
 * 安全检查（负寿命、零宽度、非有限值会被夹取或回退到默认值），保证后续算法不会除零、
 * 不会产生 NaN。C 的 GUI 面板可以直接读写本结构。
 */
struct RibbonConfig
{
    // ------------------------------------------------------------------
    // 一、采样参数：决定“多密地记录轨迹点”
    // ------------------------------------------------------------------
    /*! \~chinese 单个样本的寿命（秒）：样本从生成到被移除的总时间。
     *  拖尾的可见长度约等于 发射点速度 × lifetime，默认 1.5s 能看到明显的尾巴。 */
    float lifetime = 1.5f;

    /*! \~chinese 样本数量上限。输出顶点数 = 2 × 样本数，三角形数 = 2 × (样本数 - 1)。
     *  默认 256 个样本 → 最多 512 个顶点、510 个三角形，开销很小。 */
    std::size_t max_samples = 256;

    /*! \~chinese 相邻样本之间的最小世界距离。
     *  发射点几乎不动时不希望每帧都塞一个重复点（会产生退化三角形），
     *  所以只有移动超过该距离（或转角超过阈值）才记录新样本。 */
    float sample_distance = 0.02f;

    /*! \~chinese 曲率自适应角度阈值（弧度）。相邻两段轨迹的夹角达到该值时，
     *  即使距离没到 sample_distance 也强制插入一个样本，保证急转弯处不“切角”。 */
    float sample_angle = 0.12f;

    /*! \~chinese 是否启用曲率自适应采样（加分项：速度/曲率自适应采样）。 */
    bool adaptive_sampling = true;

    // ------------------------------------------------------------------
    // 二、几何参数：决定“条带长什么样”
    // ------------------------------------------------------------------
    /*! \~chinese 头端（最新样本）的宽度。 */
    float width_start = 0.12f;

    /*! \~chinese 尾端（最旧样本）的宽度。默认 0 表示尾巴逐渐收成尖。 */
    float width_end = 0.0f;

    /*! \~chinese 宽度形状曲线（加分项：自定义宽度曲线）。 */
    RibbonWidthCurve width_curve = RibbonWidthCurve::Linear;

    /*! \~chinese 形状曲线的幂次，>1 时收窄更剧烈，<1 时更平缓。 */
    float width_power = 1.0f;

    /*! \~chinese 条带朝向方式：
     *  - true ：面向相机（billboard），从任何角度看都有宽度；
     *  - false：用固定的 up 向量构造侧向量，条带会随视角变细（像一条真实带子）。 */
    bool camera_facing = true;

    /*! \~chinese camera_facing=false 时的上方向，也用作面向相机退化的回退方向。 */
    Eigen::Vector3f up = Eigen::Vector3f(0.0f, 1.0f, 0.0f);

    /*! \~chinese Catmull-Rom 样条平滑的每段细分数：
     *  0 = 不做平滑（直接用采样点做折线）；>0 时把轨迹加密成平滑曲线。
     *  （加分项：样条平滑） */
    int smoothing_subdivisions = 0;

    /*! \~chinese 是否使用弧长 UV（加分项）：true 时 v = 累计弧长 / uv_repeat_length，
     *  纹理沿长度方向不随速度拉伸；false 时 v = 沿条带的归一化位置（尾端 0 → 头端 1）。 */
    bool arc_length_uv = false;

    /*! \~chinese 弧长 UV 模式下，一个纹理周期（v 增加 1）对应的世界长度。 */
    float uv_repeat_length = 0.4f;

    // ------------------------------------------------------------------
    // 三、生命周期与外观参数
    // ------------------------------------------------------------------
    /*! \~chinese 寿命末尾的淡出时长（秒）：样本年龄超过 lifetime - fade_time 后，
     *  alpha 从 1 线性降到 0，实现“存活 → 淡出”。 */
    float fade_time = 0.6f;

    /*! \~chinese 新样本的淡入时长（秒）。0 表示关闭；
     *  开启后新生成的头部样本 alpha 会在 fade_in_time 内从 0 升到 1，避免头部“突然出现”。 */
    float fade_in_time = 0.0f;

    /*! \~chinese 头端颜色（RGB，各分量 [0,1]）。 */
    Eigen::Vector3f head_color = Eigen::Vector3f(0.35f, 0.80f, 1.00f);

    /*! \~chinese 尾端颜色（RGB，各分量 [0,1]）。 */
    Eigen::Vector3f tail_color = Eigen::Vector3f(0.15f, 0.25f, 0.95f);

    /*! \~chinese 整体不透明度（0~1），乘在颜色 alpha 上。 */
    float opacity = 1.0f;
};

/*!
 * \ingroup trail
 * \~chinese
 * \brief 条带拖尾生成器。
 *
 * 每帧由集成方调用 update(context)；update 内部固定按以下顺序执行：
 *   1) dt 守卫（dt<=0 或非有限则直接返回，不推进年龄、不采样）；
 *   2) 所有已有样本的年龄 += dt；
 *   3) 移除队首（最老）中年龄 >= lifetime 的样本（销毁）；
 *   4) emitting=true 时按距离 / 转角条件追加新样本（生成）；
 *   5) 样本数量超过上限时从队首踢掉多余的；
 *   6) 用剩余样本重建 RibbonMeshData（含 UV、颜色与透明度、三角形索引）。
 *
 * 渲染所需的数据通过 get_mesh_data() 以只读引用暴露，在下一次 update/clear 之前有效。
 */
class RibbonTrail
{
public:
    /*! \~chinese 用默认 RibbonConfig 构造。 */
    RibbonTrail();

    /*! \~chinese 用自定义配置构造；构造时会对配置做一次安全夹取。 */
    explicit RibbonTrail(const RibbonConfig& config);

    /*! \~chinese 每帧推进：采样、推进年龄、剔除过期样本、重建网格。 */
    void update(const TrailUpdateContext& context);

    /*! \~chinese 返回当前帧的网格（下一次 update/clear 之前有效；无样本时各数组为空）。 */
    const RibbonMeshData& get_mesh_data() const;

    /*! \~chinese 清空样本历史与网格，但保留配置（幂等：可连续调用）。 */
    void clear();

    /*! \~chinese 更新配置（会做安全夹取；不立即清空已有样本，下一次 update 生效）。 */
    void set_config(const RibbonConfig& config);

    /*! \~chinese 返回当前配置的只读引用（供 GUI 回显）。 */
    const RibbonConfig& get_config() const;

    /*! \~chinese 当前原始历史样本数量（只读调试/统计接口）。 */
    std::size_t raw_sample_count() const noexcept;
    /*! \~chinese 当前经 Catmull-Rom 平滑后的中心线点数（只读调试/统计接口）。 */
    std::size_t centerline_point_count() const noexcept;
    /*! \~chinese 返回原始历史样本位置副本（从最老到最新，只读调试接口）。 */
    std::vector<Eigen::Vector3f> debug_raw_samples() const;
    /*! \~chinese 返回当前平滑中心线位置副本（从最老到最新，只读调试接口）。 */
    std::vector<Eigen::Vector3f> debug_centerline() const;

private:
    /*! \~chinese 轨迹上的一个采样点（私有状态，C 不可访问）。 */
    struct Sample
    {
        Eigen::Vector3f position = Eigen::Vector3f::Zero(); // 世界坐标位置
        float           age      = 0.0f;                    // 已存活时间（秒）
    };

    /*! \~chinese 对配置做安全检查：非法值夹取或回退默认，保证后续算法无非法输入。 */
    void sanitize_config();

    /*! \~chinese 根据发射点位置与距离/转角条件，决定是否追加一个新样本。 */
    void append_sample(const TrailUpdateContext& context);

    /*! \~chinese 按 smoothing_subdivisions 用 Catmull-Rom 样条把样本加密成平滑折线
     *  （不修改内部样本队列，只返回临时副本）。 */
    std::vector<Sample> build_centerline() const;

    /*! \~chinese 用当前样本重建 positions / uvs / colors / indices。 */
    void rebuild_mesh(const Eigen::Vector3f& camera_position);

    /*! \~chinese 宽度形状函数：输入 tail_s（0=头端，1=尾端），返回形状系数。 */
    float width_factor(float tail_s) const;

    /*! \~chinese 条带配置。 */
    RibbonConfig config_;
    /*! \~chinese 样本队列：front 最老（尾端），back 最新（头端）。 */
    std::deque<Sample> samples_;
    /*! \~chinese 对外输出的网格（每帧重建）。 */
    RibbonMeshData mesh_;
};
