#include "trail_renderer.hpp"

#include "../../platform/gl.hpp"
#include "../../platform/shader.hpp"
#include "../../utils/logger.h"
#include "trail_texture.hpp"

#include <cstddef>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <stb/stb_image.h>

namespace {

float bounded_parameter(float value, float minimum, float maximum, float fallback)
{
    return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
}

Eigen::Vector3f fire_ribbon_color(float head_fraction)
{
    const float t = std::clamp(head_fraction, 0.0f, 1.0f);
    return Eigen::Vector3f(0.55f, 0.08f, 0.02f) * (1.0f - t) +
           Eigen::Vector3f(1.0f, 0.82f, 0.18f) * t;
}

Eigen::Vector3f fire_particle_color(float age)
{
    const float t = std::clamp(age, 0.0f, 1.0f);
    return Eigen::Vector3f(1.0f, 0.88f, 0.22f) * (1.0f - t) +
           Eigen::Vector3f(0.70f, 0.08f, 0.02f) * t;
}

// Upload an RGBA8 buffer as a 2D texture with the given wrap modes and linear filtering.
// Returns 0 on failure. Caller owns the returned GL texture name.
unsigned int upload_texture(const unsigned char* rgba, int width, int height, GLint wrap_s, GLint wrap_t)
{
    unsigned int id = 0;
    glGenTextures(1, &id);
    if (id == 0) return 0;
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_s);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

// Saves the OpenGL state modified while drawing trails and restores it exactly
// on destruction, so trail rendering does not disturb the caller's rendering state.
class GlStateGuard
{
public:
    GlStateGuard() { save(); }
    ~GlStateGuard() { restore(); }
    GlStateGuard(const GlStateGuard&) = delete;
    GlStateGuard& operator=(const GlStateGuard&) = delete;

private:
    void save();
    void restore() const;

    GLboolean blend_enabled_ = GL_FALSE;
    GLboolean depth_test_enabled_ = GL_FALSE;
    GLint blend_src_rgb_ = GL_ONE;
    GLint blend_dst_rgb_ = GL_ZERO;
    GLint blend_src_alpha_ = GL_ONE;
    GLint blend_dst_alpha_ = GL_ZERO;
    GLboolean depth_write_mask_ = GL_TRUE;
    GLint active_texture_ = GL_TEXTURE0;
    GLint texture_binding_2d_ = 0;
    GLint current_program_ = 0;
    GLint vertex_array_ = 0;
    GLint array_buffer_ = 0;
};

void GlStateGuard::save()
{
    blend_enabled_ = glIsEnabled(GL_BLEND);
    depth_test_enabled_ = glIsEnabled(GL_DEPTH_TEST);
    glGetIntegerv(GL_BLEND_SRC_RGB, &blend_src_rgb_);
    glGetIntegerv(GL_BLEND_DST_RGB, &blend_dst_rgb_);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &blend_src_alpha_);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &blend_dst_alpha_);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_write_mask_);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active_texture_);
    glGetIntegerv(GL_CURRENT_PROGRAM, &current_program_);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertex_array_);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer_);
    // Capture the 2D texture bound to unit 0 (the unit trail drawing uses), then
    // return to the previously active texture unit.
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture_binding_2d_);
    glActiveTexture(static_cast<GLenum>(active_texture_));
}

void GlStateGuard::restore() const
{
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture_binding_2d_));
    glActiveTexture(static_cast<GLenum>(active_texture_));

    if (blend_enabled_ != GL_FALSE) {
        glEnable(GL_BLEND);
    } else {
        glDisable(GL_BLEND);
    }
    if (depth_test_enabled_ != GL_FALSE) glEnable(GL_DEPTH_TEST);
    else glDisable(GL_DEPTH_TEST);
    glBlendFuncSeparate(
        static_cast<GLenum>(blend_src_rgb_), static_cast<GLenum>(blend_dst_rgb_),
        static_cast<GLenum>(blend_src_alpha_), static_cast<GLenum>(blend_dst_alpha_));
    glDepthMask(depth_write_mask_);
    glUseProgram(static_cast<GLuint>(current_program_));
    glBindVertexArray(static_cast<GLuint>(vertex_array_));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(array_buffer_));
}

} // namespace

TrailRenderer::TrailRenderer()
{
    initialized_ = false;
    logger_ = get_logger("TrailRenderer");
}

TrailRenderer::~TrailRenderer()
{
    shutdown();
}

void TrailRenderer::set_simulation_time(double time)
{
    simulation_time_ = time;
}

void TrailRenderer::set_visual_style(TrailVisualStyle style)
{
    visual_style_ = style;
}

void TrailRenderer::set_particle_representation(ParticleRepresentation representation)
{
    particle_representation_ = representation;
}

void TrailRenderer::initialize()
{
    if (initialized_) return;
    GlStateGuard state_guard;

    shader_ = std::make_unique<Shader>(logger_);
    shader_->id = 0;
    if (!shader_->load_vertex_shader("resources/trail/shaders/trail.vert") ||
        !shader_->load_fragment_shader("resources/trail/shaders/trail.frag")) {
        logger_->error("Failed to load trail shaders");
        shader_.reset();
        return;
    }
    if (!shader_->compile()) {
        logger_->error("Failed to compile trail shaders");
        shader_->id = 0;
        shader_.reset();
        return;
    }

    // Cache uniform locations once and bind the sampler to texture unit 0.
    loc_view_projection_ = glGetUniformLocation(shader_->id, "view_projection");
    loc_disc_ = glGetUniformLocation(shader_->id, "u_disc");
    loc_scroll_ = glGetUniformLocation(shader_->id, "u_scroll");
    loc_opacity_ = glGetUniformLocation(shader_->id, "u_opacity");
    loc_texture_ = glGetUniformLocation(shader_->id, "u_texture");
    loc_time_ = glGetUniformLocation(shader_->id, "u_time");
    loc_flow_speed_ = glGetUniformLocation(shader_->id, "u_flow_speed");
    loc_style_ = glGetUniformLocation(shader_->id, "u_style");
    loc_particle_representation_ = glGetUniformLocation(shader_->id, "u_particle_representation");
    loc_smoke_detail_ = glGetUniformLocation(shader_->id, "u_smoke_detail");
    loc_stardust_blend_ = glGetUniformLocation(shader_->id, "u_stardust_blend");
    if (loc_style_ == -1) logger_->error("Trail shader is missing u_style; visual style cannot reach trail fragments");
    shader_->use();
    if (loc_texture_ != -1) glUniform1i(loc_texture_, 0);

    // Create procedural textures (uploaded once, never recreated per frame).
    {
        const std::vector<unsigned char> ribbon_rgba = trail_texture::generate_ribbon(256, 64);
        ribbon_texture_ = upload_texture(ribbon_rgba.data(), 256, 64, GL_REPEAT, GL_CLAMP_TO_EDGE);
        if (ribbon_texture_ == 0) logger_->error("Failed to create ribbon texture");
    }
    {
        int width = 0, height = 0, channels = 0;
        unsigned char* pixels = stbi_load("resources/trail/textures/white circle.png",
                                          &width, &height, &channels, 4);
        if (pixels && width > 0 && height > 0) {
            particle_texture_ = upload_texture(pixels, width, height, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);
        } else {
            logger_->error("Failed to load resources/trail/textures/white circle.png");
        }
        stbi_image_free(pixels);
    }

    if (ribbon_texture_ == 0 || particle_texture_ == 0) {
        logger_->error("Trail renderer initialization aborted: required texture is unavailable");
        if (ribbon_texture_ != 0) { glDeleteTextures(1, &ribbon_texture_); ribbon_texture_ = 0; }
        if (particle_texture_ != 0) { glDeleteTextures(1, &particle_texture_); particle_texture_ = 0; }
        shader_.reset();
        return;
    }

    // Ribbon buffers.
    ribbon_vao_ = std::make_unique<GL::VertexArrayObject>();
    ribbon_positions_ = std::make_unique<GL::ArrayBuffer<float, 3>>(GL_DYNAMIC_DRAW, 0);
    ribbon_uvs_ = std::make_unique<GL::ArrayBuffer<float, 2>>(GL_DYNAMIC_DRAW, 1);
    ribbon_colors_ = std::make_unique<GL::ArrayBuffer<float, 4>>(GL_DYNAMIC_DRAW, 2);
    ribbon_indices_ = std::make_unique<GL::ElementArrayBuffer<3>>(GL_DYNAMIC_DRAW);
    ribbon_vao_->bind();
    ribbon_positions_->bind();
    ribbon_positions_->specify_vertex_attribute();
    ribbon_uvs_->bind();
    ribbon_uvs_->specify_vertex_attribute();
    ribbon_colors_->bind();
    ribbon_colors_->specify_vertex_attribute();
    ribbon_vao_->release();

    // Particle buffers.
    particle_vao_ = std::make_unique<GL::VertexArrayObject>();
    particle_positions_ = std::make_unique<GL::ArrayBuffer<float, 3>>(GL_DYNAMIC_DRAW, 0);
    particle_uvs_ = std::make_unique<GL::ArrayBuffer<float, 2>>(GL_DYNAMIC_DRAW, 1);
    particle_colors_ = std::make_unique<GL::ArrayBuffer<float, 4>>(GL_DYNAMIC_DRAW, 2);
    particle_lives_ = std::make_unique<GL::ArrayBuffer<float, 1>>(GL_DYNAMIC_DRAW, 3);
    particle_indices_ = std::make_unique<GL::ElementArrayBuffer<3>>(GL_DYNAMIC_DRAW);
    particle_vao_->bind();
    particle_positions_->bind();
    particle_positions_->specify_vertex_attribute();
    particle_uvs_->bind();
    particle_uvs_->specify_vertex_attribute();
    particle_colors_->bind();
    particle_colors_->specify_vertex_attribute();
    particle_lives_->bind();
    particle_lives_->specify_vertex_attribute();
    particle_vao_->release();

    initialized_ = true;
    initialize_modes();
}

void TrailRenderer::render_ribbon(const RibbonMeshData& data, const Eigen::Matrix4f& view_projection,
                                  const TrailRenderingParameters& parameters)
{
    if (!initialized_) return;
    if (data.positions.empty()) return;
    if (data.uvs.size() != data.positions.size() || data.colors.size() != data.positions.size() ||
        data.indices.size() % 3 != 0) {
        logger_->warn("Invalid ribbon attribute or triangle index count");
        return;
    }
    for (unsigned int index : data.indices) {
        if (index >= data.positions.size()) {
            logger_->warn("Ribbon index is outside the vertex array");
            return;
        }
    }
    const std::size_t n = data.positions.size();
    ribbon_positions_->data.resize(n * 3);
    std::memcpy(ribbon_positions_->data.data(), data.positions.data(), n * sizeof(Eigen::Vector3f));
    ribbon_uvs_->data.resize(n * 2);
    // A: U 横跨宽度、V 沿轨迹；C 的纹理和滚动 Shader 使用 U 沿轨迹、V 横跨宽度。
    for (std::size_t i = 0; i < n; ++i) {
        ribbon_uvs_->data[i * 2] = data.uvs[i].y();
        ribbon_uvs_->data[i * 2 + 1] = data.uvs[i].x();
    }
    ribbon_colors_->data.resize(n * 4);
    std::memcpy(ribbon_colors_->data.data(), data.colors.data(), n * sizeof(Eigen::Vector4f));
    if (visual_style_ == TrailVisualStyle::Fire) {
        // Recolor only the upload buffer: A's blue mesh and its lifetime alpha stay untouched.
        const std::size_t sample_count = n / 2;
        for (std::size_t i = 0; i < n; ++i) {
            const float head = sample_count > 1
                ? static_cast<float>(i / 2) / static_cast<float>(sample_count - 1) : 1.0f;
            const Eigen::Vector3f warm = fire_ribbon_color(head);
            ribbon_colors_->data[i * 4] = warm.x();
            ribbon_colors_->data[i * 4 + 1] = warm.y();
            ribbon_colors_->data[i * 4 + 2] = warm.z();
            ribbon_colors_->data[i * 4 + 3] *= 0.35f + 0.65f * head;
        }
    }
    ribbon_indices_->data = data.indices;

    // 只调整渲染输入，保留原始条带颜色和模拟时间。
    const float flow_speed = bounded_parameter(parameters.ribbon_flow_speed, 0.0f, 1.0f, 0.15f);
    const float opacity = bounded_parameter(parameters.ribbon_opacity, 0.0f, 1.0f, 1.0f);
    const float scroll = static_cast<float>(std::fmod(simulation_time_ * flow_speed, 1.0));

    // Save the GL state we modify, then restore it exactly when this scope exits.
    GlStateGuard state_guard;
    shader_->use();
    glUniformMatrix4fv(loc_view_projection_, 1, GL_FALSE, view_projection.data());
    glUniform1f(loc_disc_, 0.0f);
    glUniform1f(loc_scroll_, scroll);
    glUniform1f(loc_opacity_, opacity);
    glUniform1f(loc_time_, static_cast<float>(simulation_time_));
    glUniform1f(loc_flow_speed_, flow_speed);
    glUniform1i(loc_style_, static_cast<int>(visual_style_));
    glUniform1i(loc_particle_representation_, 0);
    glUniform1f(loc_stardust_blend_, bounded_parameter(parameters.stardust_blend, 0.0f, 1.0f, 0.0f));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, ribbon_texture_);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    ribbon_vao_->bind();
    ribbon_positions_->to_gpu();
    ribbon_uvs_->to_gpu();
    ribbon_colors_->to_gpu();
    ribbon_indices_->to_gpu();
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(ribbon_indices_->data.size()), GL_UNSIGNED_INT, (void*)0);
    ribbon_indices_->release();
    ribbon_vao_->release();
}

void TrailRenderer::render_particles(const std::vector<ParticleInstanceData>& particles,
                                     const Eigen::Matrix4f& view_projection,
                                     const Eigen::Vector3f& camera_right,
                                     const Eigen::Vector3f& camera_up,
                                     const TrailRenderingParameters& parameters)
{
    if (!initialized_) return;
    if (particles.empty()) return;
    const float size_scale = bounded_parameter(parameters.particle_size_scale, 0.1f, 3.0f, 1.0f);
    const float opacity = bounded_parameter(parameters.particle_opacity, 0.0f, 1.0f, 1.0f);
    particle_positions_->data.clear();
    particle_uvs_->data.clear();
    particle_colors_->data.clear();
    particle_lives_->data.clear();
    particle_indices_->data.clear();
    particle_positions_->data.reserve(particles.size() * 12);
    particle_uvs_->data.reserve(particles.size() * 8);
    particle_colors_->data.reserve(particles.size() * 16);
    particle_lives_->data.reserve(particles.size() * 4);
    particle_indices_->data.reserve(particles.size() * 6);
    // Transparent smoke is batched back to front; its data-layer order stays untouched.
    std::vector<std::size_t> draw_order(particles.size());
    for (std::size_t i = 0; i < particles.size(); ++i) draw_order[i] = i;
    if (visual_style_ == TrailVisualStyle::Natural) {
        std::stable_sort(draw_order.begin(), draw_order.end(), [&](std::size_t a, std::size_t b) {
            const auto& pa = particles[a].position;
            const auto& pb = particles[b].position;
            const Eigen::Vector4f ca = view_projection * Eigen::Vector4f(pa.x(), pa.y(), pa.z(), 1.0f);
            const Eigen::Vector4f cb = view_projection * Eigen::Vector4f(pb.x(), pb.y(), pb.z(), 1.0f);
            const float da = ca.w() != 0.0f ? ca.z() / ca.w() : -1.0f;
            const float db = cb.w() != 0.0f ? cb.z() / cb.w() : -1.0f;
            return da > db;
        });
    }
    unsigned int emitted = 0;
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const auto& p = particles[draw_order[i]];
        if (p.normalized_age >= 1.0f) continue; // skip dead particles
        // 缩放 Billboard，不修改 B 提供的粒子尺寸。
        // Glow 的额外面积只用于容纳光晕；不改变 B 输出的粒子尺寸。
        const float representation_scale = particle_representation_ == ParticleRepresentation::GlowSprite ? 1.8f : 1.0f;
        const float half = p.size * (0.5f * size_scale * representation_scale);
        const Eigen::Vector3f r = camera_right * half;
        const Eigen::Vector3f u = camera_up * half;
        const Eigen::Vector3f corners[] = {
            p.position - r - u, p.position + r - u,
            p.position + r + u, p.position - r + u
        };
        const float uvs[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        for (int j = 0; j < 4; ++j) {
            for (int k = 0; k < 3; ++k) particle_positions_->data.push_back(corners[j][k]);
            for (int k = 0; k < 2; ++k) particle_uvs_->data.push_back(uvs[j][k]);
            if (visual_style_ == TrailVisualStyle::Fire) {
                // Retain B's birth alpha and age; only the GPU color changes with style.
                const Eigen::Vector3f warm = fire_particle_color(p.normalized_age);
                particle_colors_->data.insert(particle_colors_->data.end(),
                                              {warm.x(), warm.y(), warm.z(), p.color.w()});
            } else {
                for (int k = 0; k < 4; ++k) particle_colors_->data.push_back(p.color[k]);
            }
            particle_lives_->data.push_back(p.normalized_age);
        }
        const unsigned int base = emitted * 4;
        for (unsigned int index : {base, base + 1, base + 2, base, base + 2, base + 3}) {
            particle_indices_->data.push_back(index);
        }
        ++emitted;
    }
    if (emitted == 0) return; // all particles are dead

    // Save the GL state we modify, then restore it exactly when this scope exits.
    GlStateGuard state_guard;
    shader_->use();
    glUniformMatrix4fv(loc_view_projection_, 1, GL_FALSE, view_projection.data());
    glUniform1f(loc_disc_, 1.0f);
    glUniform1f(loc_scroll_, 0.0f);
    glUniform1f(loc_opacity_, opacity);
    glUniform1f(loc_time_, static_cast<float>(simulation_time_));
    glUniform1f(loc_flow_speed_, bounded_parameter(parameters.ribbon_flow_speed, 0.0f, 1.0f, 0.15f));
    glUniform1i(loc_style_, static_cast<int>(visual_style_));
    glUniform1i(loc_particle_representation_, particle_representation_ == ParticleRepresentation::GlowSprite ? 1 : 0);
    glUniform1f(loc_smoke_detail_, bounded_parameter(parameters.smoke_detail, 0.0f, 1.0f, 0.0f));
    glUniform1f(loc_stardust_blend_, 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, particle_texture_);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    particle_vao_->bind();
    particle_positions_->to_gpu();
    particle_uvs_->to_gpu();
    particle_colors_->to_gpu();
    particle_lives_->to_gpu();
    particle_indices_->to_gpu();
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(particle_indices_->data.size()), GL_UNSIGNED_INT, (void*)0);
    particle_indices_->release();
    particle_vao_->release();
}

void TrailRenderer::shutdown()
{
    shutdown_modes();
    if (!initialized_) return;
    if (ribbon_texture_) { glDeleteTextures(1, &ribbon_texture_); ribbon_texture_ = 0; }
    if (particle_texture_) { glDeleteTextures(1, &particle_texture_); particle_texture_ = 0; }
    ribbon_indices_.reset();
    ribbon_colors_.reset();
    ribbon_uvs_.reset();
    ribbon_positions_.reset();
    ribbon_vao_.reset();
    particle_indices_.reset();
    particle_lives_.reset();
    particle_colors_.reset();
    particle_uvs_.reset();
    particle_positions_.reset();
    particle_vao_.reset();
    shader_.reset();
    initialized_ = false;
}
