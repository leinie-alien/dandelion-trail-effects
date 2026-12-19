#include "ribbon_trail.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#include <Eigen/Geometry>

/*!
 * \file trail/ribbon/ribbon_trail.cpp
 * \ingroup trail
 * \~chinese
 * \brief 条带拖尾生成器的实现。
 *
 * 本文件只做 CPU 端的数据生成，不包含任何 OpenGL / 纹理 / Shader 调用。
 * 每帧的数据流：
 *   update(context)
 *     ├─ ① 推进所有样本年龄
 *     ├─ ② 删除超过寿命的样本（从最老的队首删）
 *     ├─ ③ emitting 时按距离 / 转角条件追加新样本
 *     ├─ ④ 限制样本总数
 *     └─ ⑤ rebuild_mesh() 把样本变成三角形带（positions / uvs / colors / indices）
 *
 * 所有可调参数集中在 RibbonConfig 中，本文件不出现散落的“魔法数字”。
 */

namespace
{
/*! \~chinese 把数值夹到 [0, 1]。 */
float clamp01(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

/*! \~chinese 判断 float 是否为有限值（排除 NaN / ±inf）。 */
bool is_finite(float value)
{
    return std::isfinite(value);
}

/*!
 * \~chinese
 * \brief Catmull-Rom 样条求值：曲线经过 p1、p2 两点，u ∈ [0, 1]。
 *
 * 这是标准的 Catmull-Rom 公式：
 *   C(u) = 0.5 * ( 2p1
 *                + (-p0 + p2) u
 *                + (2p0 - 5p1 + 4p2 - p3) u²
 *                + (-p0 + 3p1 - 3p2 + p3) u³ )
 * p0 / p3 只用来决定切线方向，曲线本身只经过 p1 → p2。
 */
Eigen::Vector3f catmull_rom(
    const Eigen::Vector3f& p0, const Eigen::Vector3f& p1, const Eigen::Vector3f& p2,
    const Eigen::Vector3f& p3, float u
)
{
    const float    u2    = u * u;
    const float    u3    = u2 * u;
    const Eigen::Vector3f term0 = 2.0f * p1;
    const Eigen::Vector3f term1 = -p0 + p2;
    const Eigen::Vector3f term2 = 2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3;
    const Eigen::Vector3f term3 = -p0 + 3.0f * p1 - 3.0f * p2 + p3;
    return 0.5f * (term0 + term1 * u + term2 * u2 + term3 * u3);
}

/*! \~chinese 把颜色夹到 [0,1]；非法（NaN/inf）时回退到默认颜色。 */
Eigen::Vector3f sanitize_color(const Eigen::Vector3f& color, const Eigen::Vector3f& fallback)
{
    if (!color.allFinite())
        return fallback;
    return color.cwiseMax(0.0f).cwiseMin(1.0f);
}
} // namespace

// -----------------------------------------------------------------------------
// 构造 / 配置
// -----------------------------------------------------------------------------

RibbonTrail::RibbonTrail() : RibbonTrail(RibbonConfig{})
{
    // 委托构造：默认值只写在 RibbonConfig 一处，避免两处不一致。
}

RibbonTrail::RibbonTrail(const RibbonConfig& config) : config_(config)
{
    // 入口统一做一次安全夹取，保证后续所有逻辑面对的都是合法配置。
    sanitize_config();

    // 预留输出数组容量，避免每帧重建时反复扩容：
    // 每个样本贡献 2 个顶点，相邻样本贡献 2 个三角形（6 个索引）。
    const std::size_t max_vertices = config_.max_samples * 2;
    mesh_.positions.reserve(max_vertices);
    mesh_.uvs.reserve(max_vertices);
    mesh_.colors.reserve(max_vertices);
    mesh_.indices.reserve((config_.max_samples > 0 ? config_.max_samples - 1 : 0) * 6);
}

void RibbonTrail::set_config(const RibbonConfig& config)
{
    config_ = config;
    sanitize_config();

    // 只做参数替换；已有样本继续按新寿命在下一帧 update 中老化/淘汰。
    // 若上限被调小，下一帧 update 的“④ 限制样本总数”会把多余的从队首删掉。
}

const RibbonConfig& RibbonTrail::get_config() const
{
    return config_;
}

std::size_t RibbonTrail::raw_sample_count() const noexcept
{
    return samples_.size();
}

std::size_t RibbonTrail::centerline_point_count() const noexcept
{
    if (samples_.empty())
        return 0;
    const int subdivisions = std::clamp(config_.smoothing_subdivisions, 0, 32);
    if (subdivisions <= 0 || samples_.size() < 2)
        return samples_.size();
    return (samples_.size() - 1) * static_cast<std::size_t>(subdivisions) + 1;
}

std::vector<Eigen::Vector3f> RibbonTrail::debug_raw_samples() const
{
    std::vector<Eigen::Vector3f> points;
    points.reserve(samples_.size());
    for (const Sample& sample: samples_)
        points.push_back(sample.position);
    return points;
}

std::vector<Eigen::Vector3f> RibbonTrail::debug_centerline() const
{
    const std::vector<Sample> line = build_centerline();
    std::vector<Eigen::Vector3f> points;
    points.reserve(line.size());
    for (const Sample& sample: line)
        points.push_back(sample.position);
    return points;
}

void RibbonTrail::sanitize_config()
{
    // ---- 寿命：必须为正的有限值，否则回退默认（它是所有年龄判断的分母/阈值） ----
    if (!is_finite(config_.lifetime) || config_.lifetime <= 0.0f)
        config_.lifetime = 1.5f;

    // ---- 样本上限：至少 2 个点才能连成条带 ----
    if (config_.max_samples < 2u)
        config_.max_samples = 2u;

    // ---- 采样距离：不能为负/NaN；为 0 时钳到一个极小正值，避免静止时每帧塞重复点 ----
    if (!is_finite(config_.sample_distance) || config_.sample_distance < 0.0f)
        config_.sample_distance = 0.02f;
    config_.sample_distance = std::max(config_.sample_distance, 0.0001f);

    // ---- 采样转角：必须在 (0, π] 内，否则回退默认 ----
    if (!is_finite(config_.sample_angle) || config_.sample_angle <= 0.0f)
        config_.sample_angle = 0.12f;
    config_.sample_angle = std::min(config_.sample_angle, std::numbers::pi_v<float>);

    // ---- 宽度：不能为负/NaN；形状幂次必须为正 ----
    if (!is_finite(config_.width_start) || config_.width_start < 0.0f)
        config_.width_start = 0.12f;
    if (!is_finite(config_.width_end) || config_.width_end < 0.0f)
        config_.width_end = 0.0f;
    if (!is_finite(config_.width_power) || config_.width_power <= 0.0f)
        config_.width_power = 1.0f;

    // ---- 淡出 / 淡入时长：非负且不超过寿命 ----
    if (!is_finite(config_.fade_time) || config_.fade_time < 0.0f)
        config_.fade_time = 0.0f;
    config_.fade_time = std::min(config_.fade_time, config_.lifetime);
    if (!is_finite(config_.fade_in_time) || config_.fade_in_time < 0.0f)
        config_.fade_in_time = 0.0f;
    config_.fade_in_time = std::min(config_.fade_in_time, config_.lifetime);

    // ---- 不透明度与颜色：统一夹到 [0,1] ----
    config_.opacity = is_finite(config_.opacity) ? clamp01(config_.opacity) : 1.0f;
    config_.head_color = sanitize_color(config_.head_color, Eigen::Vector3f(0.35f, 0.80f, 1.00f));
    config_.tail_color = sanitize_color(config_.tail_color, Eigen::Vector3f(0.15f, 0.25f, 0.95f));

    // ---- 上方向：不能是零向量（否则叉乘没有意义） ----
    if (!config_.up.allFinite() || config_.up.squaredNorm() < 1e-10f)
        config_.up = Eigen::Vector3f(0.0f, 1.0f, 0.0f);

    // ---- 样条细分数：夹到合理范围，防止误操作导致顶点爆炸 ----
    config_.smoothing_subdivisions = std::clamp(config_.smoothing_subdivisions, 0, 32);

    // ---- 弧长 UV 的周期长度：必须为正的有限值 ----
    if (!is_finite(config_.uv_repeat_length) || config_.uv_repeat_length <= 0.0001f)
        config_.uv_repeat_length = 0.4f;
}

const RibbonMeshData& RibbonTrail::get_mesh_data() const
{
    // 直接返回内部网格的只读引用；内容在下一次 update/clear 之前有效。
    // 无样本时四个数组为空（见 clear / rebuild_mesh 的提前返回）。
    return mesh_;
}

// -----------------------------------------------------------------------------
// 清空
// -----------------------------------------------------------------------------

void RibbonTrail::clear()
{
    // 清空历史样本和对外网格；配置保留，可继续使用。函数可重复调用（幂等）。
    samples_.clear();
    mesh_.positions.clear();
    mesh_.uvs.clear();
    mesh_.colors.clear();
    mesh_.indices.clear();
}

// -----------------------------------------------------------------------------
// 每帧更新
// -----------------------------------------------------------------------------

void RibbonTrail::update(const TrailUpdateContext& context)
{
    // 非有限或负时间无效；零时间只重建面向相机的网格，不推进寿命或采样。
    if (!is_finite(context.dt) || context.dt < 0.0f)
        return;
    if (context.dt == 0.0f) {
        if (config_.camera_facing) rebuild_mesh(context.camera_position);
        return;
    }

    // ② 所有已有样本的年龄同步推进。
    for (Sample& sample: samples_)
        sample.age += context.dt;

    // ③ 生命周期：队首是最老的样本，年龄达到寿命就从队首移除（销毁）。
    //    注意：这里只删队首；因为样本按加入顺序排列，年龄也单调递减。
    while (!samples_.empty() && samples_.front().age >= config_.lifetime)
        samples_.pop_front();

    // ④ 采样：只有 emitting=true 才记录新样本；
    //    emitting=false 时不新增，但上面的年龄推进照常进行 → 已有拖尾继续衰减。
    if (context.emitting)
        append_sample(context);

    // ⑤ 样本数上限：超出后从队首（最老的）删，保证输出顶点数有上界。
    if (samples_.size() > config_.max_samples) {
        const std::size_t excess = samples_.size() - config_.max_samples;
        samples_.erase(
            samples_.begin(), samples_.begin() + static_cast<std::ptrdiff_t>(excess)
        );
    }

    // ⑥ 用当前样本重建网格。注意：即使不发射、甚至样本在变老，也要重建，
    //    因为透明度随年龄变化、且相机可能在动（billboard 朝向要跟着相机更新）。
    rebuild_mesh(context.camera_position);
}

// -----------------------------------------------------------------------------
// 采样
// -----------------------------------------------------------------------------

void RibbonTrail::append_sample(const TrailUpdateContext& context)
{
    // 第一个样本无条件记录（没有“上一个点”可以比较）。
    if (samples_.empty()) {
        Sample first;
        first.position = context.emitter_position;
        samples_.push_back(first);
        return;
    }

    // 计算当前发射点与“最近一个样本”的位移和距离。
    const Sample&            last     = samples_.back();
    const Eigen::Vector3f    delta    = context.emitter_position - last.position;
    const float              distance = delta.norm();

    // 发射点位置非法（NaN/inf）时直接放弃本次采样，避免污染整条轨迹。
    if (!is_finite(distance))
        return;

    // 条件 A：移动得足够远 → 记录新点。这是最基础的“按距离采样”。
    bool append = distance >= config_.sample_distance;

    // 条件 B（加分项：曲率自适应采样）：
    // 即使距离没到阈值，如果轨迹在这里急转弯（相邻两段方向夹角 >= sample_angle），
    // 也强制插入一个样本，这样弯道处不会因为点太稀而被“拉直/切角”。
    if (!append && config_.adaptive_sampling && samples_.size() >= 2 && distance > 1e-6f) {
        const Eigen::Vector3f previous = samples_[samples_.size() - 2].position;
        const Eigen::Vector3f d0       = last.position - previous;
        if (d0.squaredNorm() > 1e-10f) {
            // 两个方向向量的夹角：acos(cosθ)，cosθ 先夹到 [-1,1] 防止浮点误差超出定义域。
            const float cosine =
                std::clamp(d0.normalized().dot(delta.normalized()), -1.0f, 1.0f);
            append = std::acos(cosine) >= config_.sample_angle;
        }
    }

    if (!append)
        return;

    // 记录新样本：年龄为 0（本帧刚出生），位置就是当前发射点。
    Sample sample;
    sample.position = context.emitter_position;
    samples_.push_back(sample);
}

// -----------------------------------------------------------------------------
// 网格重建
// -----------------------------------------------------------------------------

std::vector<RibbonTrail::Sample> RibbonTrail::build_centerline() const
{
    // 先拷贝一份样本（不修改内部队列）。不开启平滑时直接返回这份拷贝。
    std::vector<Sample> line(samples_.begin(), samples_.end());
    const int           subdivisions = config_.smoothing_subdivisions;
    if (subdivisions <= 0 || line.size() < 2)
        return line;

    // 开启平滑（加分项：Catmull-Rom 样条）：把每一段细分成 subdivisions 份，
    // 用 p0/p1/p2/p3 四点计算中间点；年龄也按同一参数 u 线性插值（用于淡出）。
    std::vector<Sample> out;
    out.reserve((line.size() - 1) * static_cast<std::size_t>(subdivisions) + 1);
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
        // 首端/末端没有相邻点时，用端点自己充当“虚拟控制点”。
        const Sample& s0 = line[i == 0 ? 0 : i - 1];
        const Sample& s1 = line[i];
        const Sample& s2 = line[i + 1];
        const Sample& s3 = line[i + 2 < line.size() ? i + 2 : line.size() - 1];
        for (int k = 0; k < subdivisions; ++k) {
            const float u = static_cast<float>(k) / static_cast<float>(subdivisions);
            Sample      s;
            s.position = catmull_rom(s0.position, s1.position, s2.position, s3.position, u);
            s.age      = s1.age + (s2.age - s1.age) * u;
            out.push_back(s);
        }
    }
    // 把最后一个原始样本补上（否则末尾会缺一段）。
    out.push_back(line.back());
    return out;
}

void RibbonTrail::rebuild_mesh(const Eigen::Vector3f& camera_position)
{
    // 第一步：清空上一帧的输出（保留容量，不释放内存）。
    mesh_.positions.clear();
    mesh_.uvs.clear();
    mesh_.colors.clear();
    mesh_.indices.clear();

    // 第二步：取得中心线（可能是原始样本，也可能是 Catmull-Rom 加密后的折线）。
    const std::vector<Sample> line = build_centerline();
    const std::size_t         n    = line.size();

    // 少于 2 个点连不成三角形带：保持空网格（符合 INTERFACE.md 的“允许为空”）。
    if (n < 2)
        return;

    // 第三步：为每个样本计算切线（轨迹前进方向）。
    // 中间点用中心差分 (P[i+1]-P[i-1])，首尾用单边差分；这样切线更平滑、不会偏向一侧。
    std::vector<Eigen::Vector3f> tangents(n);
    for (std::size_t i = 0; i < n; ++i) {
        Eigen::Vector3f direction;
        if (i == 0)
            direction = line[1].position - line[0].position;
        else if (i + 1 == n)
            direction = line[n - 1].position - line[n - 2].position;
        else
            direction = line[i + 1].position - line[i - 1].position;

        // 两个点重合时方向向量长度为 0，normalize 会得到 NaN；
        // 这里给一个默认方向 (0,0,1) 作为回退。
        tangents[i] = direction.squaredNorm() > 1e-10f ? direction.normalized()
                                                       : Eigen::Vector3f(0.0f, 0.0f, 1.0f);
    }

    // 第四步：累加弧长（用于弧长 UV，也为宽度/颜色插值提供参照）。
    std::vector<float> arc_length(n, 0.0f);
    for (std::size_t i = 1; i < n; ++i)
        arc_length[i] =
            arc_length[i - 1] + (line[i].position - line[i - 1].position).norm();

    // 第五步：为每个样本生成“左、右”两个顶点。
    // 顶点总数 = 2n，三角形数 = 2(n-1)。
    for (std::size_t i = 0; i < n; ++i) {
        // head_t：0 = 尾端（最老样本，line[0]），1 = 头端（最新样本，line[n-1]）。
        // 用它来插值宽度、颜色和（非弧长模式的）UV。
        const float head_t = static_cast<float>(i) / static_cast<float>(n - 1);
        const float tail_s = 1.0f - head_t;

        // 第六步：计算侧向量 side（条带宽度方向）。
        // 面向相机（billboard）时：side = 切线 × (相机位置 - 样本位置)。
        //   - side 同时垂直于切线和视线方向，所以条带总是“正对”相机；
        //   - 相机恰好在切线延长线上时叉乘为 0，此时回退到世界 up 方向。
        // 非 billboard 模式：side = 切线 × up，像一条固定朝向的带子。
        const Eigen::Vector3f to_camera = camera_position - line[i].position;
        Eigen::Vector3f       side;
        if (config_.camera_facing)
            side = tangents[i].cross(to_camera);
        else
            side = tangents[i].cross(config_.up);

        if (!side.allFinite() || side.squaredNorm() < 1e-8f)
            side = tangents[i].cross(config_.up);
        if (side.squaredNorm() < 1e-8f)
            side = Eigen::Vector3f(1.0f, 0.0f, 0.0f);
        side.normalize();

        // 第七步：计算该样本处的宽度。
        // 头端宽 width_start、尾端宽 width_end，中间线性插值；再乘形状曲线。
        const float base_width =
            config_.width_end + (config_.width_start - config_.width_end) * head_t;
        const float width = base_width * width_factor(tail_s);
        const float half  = 0.5f * width;

        // 第八步：计算透明度 alpha（生命周期淡出 / 淡入）。
        //   - 剩余寿命不足 fade_time 时线性淡出：alpha = (lifetime - age) / fade_time；
        //   - 开启了 fade_in_time 时，刚生成的头部样本 alpha 从 0 升到 1；
        //   - 最后再乘整体 opacity。所有结果夹在 [0,1]。
        float alpha = config_.opacity;
        if (config_.fade_time > 1e-6f) {
            const float remaining = config_.lifetime - line[i].age;
            if (remaining < config_.fade_time)
                alpha *= clamp01(remaining / config_.fade_time);
        }
        if (config_.fade_in_time > 1e-6f)
            alpha *= clamp01(line[i].age / config_.fade_in_time);
        alpha = clamp01(alpha);

        // 第九步：颜色沿条带从头端到尾端渐变（尾端 tail_color → 头端 head_color）。
        const Eigen::Vector3f rgb =
            config_.tail_color + (config_.head_color - config_.tail_color) * head_t;

        // 第十步：UV。
        //   u：横跨宽度方向，左 0 右 1；
        //   v：默认用沿条带的归一化位置（尾 0 → 头 1）；
        //      开启弧长 UV 后改成 v = 累计弧长 / uv_repeat_length（纹理不随速度拉伸）。
        const float v =
            config_.arc_length_uv ? arc_length[i] / config_.uv_repeat_length : head_t;

        // 第十一步：写出左右两个顶点（位置、UV、颜色一起 push，保证三个数组严格等长）。
        const Eigen::Vector3f center = line[i].position;
        mesh_.positions.push_back(center - side * half); // 左顶点
        mesh_.positions.push_back(center + side * half); // 右顶点
        mesh_.uvs.emplace_back(0.0f, v);
        mesh_.uvs.emplace_back(1.0f, v);
        const Eigen::Vector4f color(rgb.x(), rgb.y(), rgb.z(), alpha);
        mesh_.colors.push_back(color);
        mesh_.colors.push_back(color);
    }

    // 第十二步：生成三角形索引。
    // 第 i 段连接样本 i 与 i+1，它们对应 4 个顶点：
    //   a = 左(i), a+1 = 右(i), a+2 = 左(i+1), a+3 = 右(i+1)
    // 两个三角形：(a, a+1, a+2) 与 (a+1, a+3, a+2)，按 GL_TRIANGLES 绘制。
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const unsigned int base = static_cast<unsigned int>(2 * i);
        mesh_.indices.push_back(base);
        mesh_.indices.push_back(base + 1);
        mesh_.indices.push_back(base + 2);
        mesh_.indices.push_back(base + 1);
        mesh_.indices.push_back(base + 3);
        mesh_.indices.push_back(base + 2);
    }
}

float RibbonTrail::width_factor(float tail_s) const
{
    // 形状函数：输入 tail_s = 0（头端）→ 1（尾端），返回 [0, 1] 的系数。
    float shape = 1.0f;
    switch (config_.width_curve) {
    case RibbonWidthCurve::Linear: shape = 1.0f; break;
    case RibbonWidthCurve::Sine:
        shape = std::sin(std::numbers::pi_v<float> * (0.5f + 0.5f * tail_s));
        break;
    case RibbonWidthCurve::EaseIn: shape = (1.0f - tail_s) * (1.0f - tail_s); break;
    case RibbonWidthCurve::EaseOut: shape = std::sqrt(std::max(0.0f, 1.0f - tail_s)); break;
    case RibbonWidthCurve::Triangle: shape = 1.0f - tail_s; break;
    }
    // 形状不能为负；再整体取 width_power 次幂。
    return std::pow(std::max(shape, 0.0f), config_.width_power);
}
