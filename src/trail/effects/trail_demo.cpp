#include "trail_demo.hpp"

#include <algorithm>
#include <cmath>

void TrailDemo::update(float time, const Eigen::Vector3f& reference)
{
    constexpr float kPi = 3.14159265358979f;
    constexpr unsigned int N = 72;
    constexpr float radius = 0.8f;
    constexpr float half_width = 0.12f;
    ribbon_.positions.clear();
    ribbon_.uvs.clear();
    ribbon_.colors.clear();
    ribbon_.indices.clear();
    ribbon_.positions.reserve(N * 2);
    ribbon_.uvs.reserve(N * 2);
    ribbon_.colors.reserve(N * 2);
    ribbon_.indices.reserve(N * 6);
    const float head = std::fmod(time * 0.2f, 1.0f);
    // 环形条带的透明度峰值沿圆周移动。
    for (unsigned int i = 0; i < N; ++i) {
        const float t = static_cast<float>(i) / N;
        const float theta = t * 2.0f * kPi;
        const Eigen::Vector3f radial(std::cos(theta), 0.0f, std::sin(theta));
        const Eigen::Vector3f center = reference + radial * radius + Eigen::Vector3f(0, 0.4f, 0);
        ribbon_.positions.push_back(center + radial * half_width);
        ribbon_.positions.push_back(center - radial * half_width);
        ribbon_.uvs.emplace_back(t, 0.0f);
        ribbon_.uvs.emplace_back(t, 1.0f);
        const Eigen::Vector3f rgb = (1.0f - t) * Eigen::Vector3f(0.95f, 0.45f, 0.20f)
                                   + t * Eigen::Vector3f(0.20f, 0.55f, 0.95f);
        const float d = std::fmin(std::fabs(t - head), 1.0f - std::fabs(t - head));
        const float alpha = std::clamp(0.75f + 0.25f * (1.0f - d * 2.5f), 0.0f, 1.0f);
        const Eigen::Vector4f color(rgb.x(), rgb.y(), rgb.z(), alpha);
        ribbon_.colors.push_back(color);
        ribbon_.colors.push_back(color);
        const unsigned int a = 2 * i, b = a + 1;
        const unsigned int c = 2 * ((i + 1) % N), next_d = c + 1;
        ribbon_.indices.insert(ribbon_.indices.end(), {a, b, c, b, next_d, c});
    }

    constexpr unsigned int P = 160;
    particles_.clear();
    particles_.reserve(P);
    for (unsigned int i = 0; i < P; ++i) {
        const float f = static_cast<float>(i) / P;
        const float theta = f * 2.0f * kPi + time * 0.5f;
        // Keep particles in a tight band hugging the ribbon (radius ~0.72, height ~0.40) so they
        // read as a dense flowing stream along the track instead of scattered separate beads.
        const float r = 0.72f + 0.10f * std::sin(3.0f * 2.0f * kPi * f + time * 0.4f);
        const float y = 0.40f + 0.06f * std::sin(time * 1.2f + 5.0f * 2.0f * kPi * f);
        const float age = std::fmod(f + time * 0.25f, 1.0f);
        ParticleInstanceData p;
        p.position = reference + Eigen::Vector3f(r * std::cos(theta), y, r * std::sin(theta));
        p.size = 0.04f + 0.06f * (1.0f - age);
        // Coordinated warm<->cool palette (not a full rainbow) so colors harmonize with the
        // ribbon while keeping per-particle variation.
        const float mix = 0.5f + 0.5f * std::sin(2.0f * kPi * f);
        const Eigen::Vector3f amber(1.00f, 0.62f, 0.25f);
        const Eigen::Vector3f cyan(0.30f, 0.85f, 1.00f);
        const Eigen::Vector3f rgb = amber * (1.0f - mix) + cyan * mix;
        p.color = Eigen::Vector4f(rgb.x(), rgb.y(), rgb.z(), 0.85f * (1.0f - age));
        p.normalized_age = age;
        particles_.push_back(p);
    }
}

const RibbonMeshData& TrailDemo::ribbon() const
{
    return ribbon_;
}

const std::vector<ParticleInstanceData>& TrailDemo::particles() const
{
    return particles_;
}
