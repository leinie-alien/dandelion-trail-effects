#include "trail_texture.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace trail_texture {

namespace {
constexpr float kPi = 3.14159265358979f;

float smoothstep(float edge0, float edge1, float x)
{
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
} // namespace

std::vector<unsigned char> generate_ribbon(int width, int height)
{
    std::vector<unsigned char> rgba(static_cast<std::size_t>(width) * height * 4);
    for (int y = 0; y < height; ++y) {
        const float v = (height <= 1) ? 0.5f
                                      : static_cast<float>(y) / static_cast<float>(height - 1);
        const float d = std::fabs(2.0f * v - 1.0f); // 0 center, 1 edge across width
        // Transverse profile: opaque body in the middle with a soft fade only near the two edges
        // (a "plateau"), so the strip keeps a clearly defined width instead of dissolving into a
        // faint glow across its whole width.
        const float edge = 1.0f - smoothstep(0.60f, 0.92f, d);
        for (int x = 0; x < width; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(width);
            // Longer-wavelength streaks carry the flow; a finer secondary wave adds detail.
            // Integer numbers of cycles keep the pattern seamless under REPEAT (no seam/flicker).
            const float streak = 0.5f + 0.5f * std::sin(u * 5.0f * 2.0f * kPi);
            const float wave = 0.5f + 0.5f * std::sin(u * 11.0f * 2.0f * kPi);
            const float detail = 0.6f * streak + 0.4f * wave;
            // Grayscale brightness in [0.55, 1.0]: stronger contrast than before so the flow reads
            // as real texture detail, without covering the vertex-color gradient.
            const float brightness = 0.55f + 0.45f * detail;
            // Slightly brighter center line (across V) gives the strip an "energy core".
            const float core = 1.0f - 0.25f * d;
            const float alpha = edge * (0.70f + 0.30f * streak);
            const std::size_t idx = (static_cast<std::size_t>(y) * width + x) * 4;
            const float lum = std::clamp(brightness * core, 0.0f, 1.0f);
            rgba[idx + 0] = static_cast<unsigned char>(lum * 255.0f);
            rgba[idx + 1] = static_cast<unsigned char>(lum * 255.0f);
            rgba[idx + 2] = static_cast<unsigned char>(lum * 255.0f);
            rgba[idx + 3] = static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        }
    }
    return rgba;
}

std::vector<unsigned char> generate_particle(int width, int height)
{
    std::vector<unsigned char> rgba(static_cast<std::size_t>(width) * height * 4);
    const float cx = static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(height) * 0.5f;
    const float half = std::min(cx, cy);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float nx = (static_cast<float>(x) + 0.5f - cx) / half;
            const float ny = (static_cast<float>(y) + 0.5f - cy) / half;
            const float dist = std::sqrt(nx * nx + ny * ny); // 0 center, 1 at inscribed circle
            // Gaussian falloff: no flat "hard core" (which made particles read as solid beads),
            // fading smoothly from a bright center to transparent at the quad edge.
            const float alpha = std::exp(-3.0f * dist * dist);
            const std::size_t idx = (static_cast<std::size_t>(y) * width + x) * 4;
            rgba[idx + 0] = 255; // white RGB preserves per-particle vertex color under modulation
            rgba[idx + 1] = 255;
            rgba[idx + 2] = 255;
            rgba[idx + 3] = static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        }
    }
    return rgba;
}

} // namespace trail_texture
