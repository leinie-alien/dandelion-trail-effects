// Auxiliary offline analysis for the Wave adaptive-sampling comparison.
// Uses the actual RibbonTrail implementation and the same analytic Wave formula
// as MotionEmitter; fixed step 1/60 s; Silk Ribbon settings with Sample Distance
// 0.10, Sample Angle 0.05, Smoothing 0, Lifetime 3.9 s.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

#include <Eigen/Geometry>

#include "trail/ribbon/ribbon_trail.hpp"

namespace {
constexpr float dt = 1.0f / 60.0f;
constexpr float span = 1.25f;
constexpr float amp = 0.55f;
constexpr float depth = 0.35f;
constexpr float omega = 1.5f;
const Eigen::Vector3f start(0.0f, 0.25f, 0.0f);

Eigen::Vector3f wave_pos(float t)
{
    const float a = omega * t;
    return start + Eigen::Vector3f(span * std::sin(a),
                                   amp * std::sin(2.0f * a),
                                   depth * (std::cos(a) - 1.0f));
}

float curvature(float t)
{
    const float a = omega * t;
    const Eigen::Vector3f d1(span * std::cos(a), 2.0f * amp * std::cos(2.0f * a), -depth * std::sin(a));
    const Eigen::Vector3f d2(-span * std::sin(a), -4.0f * amp * std::sin(2.0f * a), -depth * std::cos(a));
    return d1.cross(d2).norm() / std::pow(d1.norm(), 3.0f);
}

float seg_point_dist(const Eigen::Vector3f& p, const Eigen::Vector3f& a, const Eigen::Vector3f& b)
{
    const Eigen::Vector3f ab = b - a;
    const float den = ab.squaredNorm();
    float u = 0.0f;
    if (den > 1e-18f) u = std::clamp((p - a).dot(ab) / den, 0.0f, 1.0f);
    return (p - (a + u * ab)).norm();
}

float polyline_dist(const Eigen::Vector3f& p, const std::vector<Eigen::Vector3f>& line)
{
    float best = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i + 1 < line.size(); ++i)
        best = std::min(best, seg_point_dist(p, line[i], line[i + 1]));
    return best;
}

RibbonTrail run(int steps, bool adaptive)
{
    RibbonConfig config;
    config.lifetime = 3.9f;
    config.max_samples = 512;
    config.sample_distance = 0.10f;
    config.sample_angle = 0.05f;
    config.adaptive_sampling = adaptive;
    config.smoothing_subdivisions = 0;
    config.camera_facing = false;
    config.up = Eigen::Vector3f(0.0f, 1.0f, 0.0f);
    config.width_start = 0.30f;
    config.width_end = 0.04f;
    config.width_curve = RibbonWidthCurve::Linear;
    config.width_power = 1.0f;
    config.arc_length_uv = true;
    config.uv_repeat_length = 0.9f;
    config.fade_time = 0.9f;
    config.fade_in_time = 0.05f;
    config.head_color = Eigen::Vector3f(0.76f, 0.66f, 0.93f);
    config.tail_color = Eigen::Vector3f(0.40f, 0.72f, 0.90f);
    config.opacity = 0.88f;

    RibbonTrail ribbon(config);
    const Eigen::Vector3f camera(0.0f, 4.0f, 6.0f);
    for (int k = 1; k <= steps; ++k) {
        TrailUpdateContext ctx;
        ctx.dt = dt;
        ctx.emitter_position = wave_pos(static_cast<float>(k) * dt);
        ctx.camera_position = camera;
        ctx.emitting = true;
        ribbon.update(ctx);
    }
    return ribbon;
}

int nearest_step(const Eigen::Vector3f& p, int steps)
{
    int best_k = 1;
    float best_d = std::numeric_limits<float>::max();
    for (int k = 1; k <= steps; ++k) {
        const float d = (p - wave_pos(static_cast<float>(k) * dt)).norm();
        if (d < best_d) { best_d = d; best_k = k; }
    }
    return best_k;
}

void report(int steps, bool adaptive)
{
    RibbonTrail ribbon = run(steps, adaptive);
    const std::vector<Eigen::Vector3f> samples = ribbon.debug_raw_samples();
    const RibbonMeshData& mesh = ribbon.get_mesh_data();
    std::vector<int> ks;
    ks.reserve(samples.size());
    for (const auto& p : samples) ks.push_back(nearest_step(p, steps));

    double low_sum = 0.0, high_sum = 0.0;
    int low_n = 0, high_n = 0;
    double all_sum = 0.0;
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        const float chord = (samples[i + 1] - samples[i]).norm();
        const float mid_t = 0.5f * static_cast<float>(ks[i] + ks[i + 1]) * dt;
        const float kappa = curvature(mid_t);
        all_sum += chord;
        if (kappa < 0.5f) { low_sum += chord; ++low_n; }
        if (kappa > 2.0f) { high_sum += chord; ++high_n; }
    }

    const float t_first = static_cast<float>(ks.front()) * dt;
    const float t_last = static_cast<float>(ks.back()) * dt;
    const int sub = 20;
    double err_all = 0.0, err_max = 0.0, err_low = 0.0, err_high = 0.0;
    double err_low_max = 0.0, err_high_max = 0.0;
    int n_all = 0, n_low = 0, n_high = 0;
    for (int j = static_cast<int>(std::lround(t_first / dt * sub));
         j <= static_cast<int>(std::lround(t_last / dt * sub)); ++j) {
        const float t = static_cast<float>(j) * dt / static_cast<float>(sub);
        const float e = polyline_dist(wave_pos(t), samples);
        const float kappa = curvature(t);
        err_all += e; ++n_all;
        err_max = std::max(err_max, static_cast<double>(e));
        if (kappa < 0.5f) { err_low += e; ++n_low; err_low_max = std::max(err_low_max, static_cast<double>(e)); }
        if (kappa > 2.0f) { err_high += e; ++n_high; err_high_max = std::max(err_high_max, static_cast<double>(e)); }
    }

    std::printf("steps=%d t=%.3f adaptive=%s\n", steps, steps * dt, adaptive ? "ON" : "OFF");
    std::printf("  Raw Samples=%zu Centerline=%zu Vertices=%zu Triangles=%zu\n",
                ribbon.raw_sample_count(), ribbon.centerline_point_count(),
                mesh.positions.size(), mesh.indices.size() / 3);
    std::printf("  chord mean all=%.4f low-kappa(<0.5) n=%d mean=%.4f density=%.2f/unit | high-kappa(>2.0) n=%d mean=%.4f density=%.2f/unit\n",
                all_sum / static_cast<double>(samples.size() - 1),
                low_n, low_n ? low_sum / low_n : 0.0, low_n ? low_n / low_sum : 0.0,
                high_n, high_n ? high_sum / high_n : 0.0, high_n ? high_n / high_sum : 0.0);
    std::printf("  polyline error: all mean=%.6f max=%.6f | low-kappa mean=%.6f max=%.6f | high-kappa mean=%.6f max=%.6f\n",
                err_all / n_all, err_max,
                n_low ? err_low / n_low : 0.0, err_low_max,
                n_high ? err_high / n_high : 0.0, err_high_max);
}
} // namespace

int main()
{
    for (int steps : {230, 231, 232}) {
        report(steps, false);
        report(steps, true);
    }
    return 0;
}
