#include "trail_renderer.hpp"

#include "../../platform/shader.hpp"

#include <Eigen/Geometry>
#include <stb/stb_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace {

float bounded(float value, float minimum, float maximum, float fallback)
{
    return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
}

// 新增绘制路径只改变下列状态；离开作用域时还原给 Dandelion 场景渲染。
class ModeStateGuard
{
public:
    ModeStateGuard()
    {
        blend_ = glIsEnabled(GL_BLEND);
        depth_ = glIsEnabled(GL_DEPTH_TEST);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask_);
        glGetIntegerv(GL_BLEND_SRC_RGB, &src_rgb_);
        glGetIntegerv(GL_BLEND_DST_RGB, &dst_rgb_);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &src_alpha_);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &dst_alpha_);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program_);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao_);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer_);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active_texture_);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture_);
        glActiveTexture(static_cast<GLenum>(active_texture_));
    }
    ~ModeStateGuard()
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture_));
        glActiveTexture(static_cast<GLenum>(active_texture_));
        if (blend_) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        if (depth_) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        glBlendFuncSeparate(static_cast<GLenum>(src_rgb_), static_cast<GLenum>(dst_rgb_),
                            static_cast<GLenum>(src_alpha_), static_cast<GLenum>(dst_alpha_));
        glDepthMask(depth_mask_);
        glUseProgram(static_cast<GLuint>(program_));
        glBindVertexArray(static_cast<GLuint>(vao_));
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(array_buffer_));
    }
    ModeStateGuard(const ModeStateGuard&) = delete;
    ModeStateGuard& operator=(const ModeStateGuard&) = delete;
private:
    GLboolean blend_ = GL_FALSE, depth_ = GL_FALSE, depth_mask_ = GL_TRUE;
    GLint src_rgb_ = GL_ONE, dst_rgb_ = GL_ZERO, src_alpha_ = GL_ONE, dst_alpha_ = GL_ZERO;
    GLint program_ = 0, vao_ = 0, array_buffer_ = 0, active_texture_ = GL_TEXTURE0, texture_ = 0;
};

std::unique_ptr<Shader> load_shader(const std::shared_ptr<spdlog::logger>& logger,
                                    const char* vertex, const char* fragment)
{
    auto shader = std::make_unique<Shader>(logger);
    shader->id = 0;
    if (!shader->load_vertex_shader(vertex) || !shader->load_fragment_shader(fragment) ||
        !shader->compile()) {
        logger->error("Trail shader unavailable: {} / {}", vertex, fragment);
        return {};
    }
    return shader;
}

// 每面两三角形，顶点同时带面法线；单位立方体只上传一次。
std::vector<float> make_cube_vertices()
{
    struct Face { Eigen::Vector3f normal, u, v; };
    const std::array<Face, 6> faces = {{
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}
    }};
    std::vector<float> vertices;
    vertices.reserve(36 * 6);
    for (const Face& face : faces) {
        const Eigen::Vector3f center = 0.5f * face.normal;
        const Eigen::Vector3f corners[4] = {
            center - 0.5f * face.u - 0.5f * face.v,
            center + 0.5f * face.u - 0.5f * face.v,
            center + 0.5f * face.u + 0.5f * face.v,
            center - 0.5f * face.u + 0.5f * face.v
        };
        for (int index : {0, 1, 2, 0, 2, 3}) {
            const auto& p = corners[index];
            vertices.insert(vertices.end(), {p.x(), p.y(), p.z(),
                                             face.normal.x(), face.normal.y(), face.normal.z()});
        }
    }
    return vertices;
}

} // namespace

void TrailRenderer::initialize_modes()
{
    ModeStateGuard state;
    int width = 0, height = 0, channels = 0;
    unsigned char* pixels = stbi_load("resources/trail/textures/yellow star.png",
                                      &width, &height, &channels, 4);
    if (pixels && width > 0 && height > 0) {
        glGenTextures(1, &star_texture_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, star_texture_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        logger_->error("Missing or invalid trail texture: resources/trail/textures/yellow star.png");
    }
    stbi_image_free(pixels);
    star_core_shader_ = load_shader(logger_, "resources/trail/shaders/trail.vert",
                                    "resources/trail/shaders/star_core.frag");
    star_glow_shader_ = load_shader(logger_, "resources/trail/shaders/trail.vert",
                                    "resources/trail/shaders/star_glow.frag");
    cube_shader_ = load_shader(logger_, "resources/trail/shaders/cube_particle.vert",
                                 "resources/trail/shaders/cube_particle.frag");

    const std::vector<float> vertices = make_cube_vertices();
    glGenVertexArrays(1, &cube_vao_);
    glGenBuffers(1, &cube_mesh_vbo_);
    glGenBuffers(1, &cube_instance_vbo_);
    if (!cube_vao_ || !cube_mesh_vbo_ || !cube_instance_vbo_) {
        logger_->error("Failed to create instanced cube trail buffers");
        return;
    }
    glBindVertexArray(cube_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, cube_mesh_vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
                 vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, cube_instance_vbo_);
    for (GLuint column = 0; column < 4; ++column) {
        glVertexAttribPointer(2 + column, 4, GL_FLOAT, GL_FALSE, 21 * sizeof(float),
                              reinterpret_cast<void*>(column * 4 * sizeof(float)));
        glEnableVertexAttribArray(2 + column);
        glVertexAttribDivisor(2 + column, 1);
    }
    glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, 21 * sizeof(float),
                          reinterpret_cast<void*>(16 * sizeof(float)));
    glEnableVertexAttribArray(6);
    glVertexAttribDivisor(6, 1);
    glVertexAttribPointer(7, 1, GL_FLOAT, GL_FALSE, 21 * sizeof(float),
                          reinterpret_cast<void*>(20 * sizeof(float)));
    glEnableVertexAttribArray(7);
    glVertexAttribDivisor(7, 1);
}

void TrailRenderer::shutdown_modes()
{
    if (star_texture_) glDeleteTextures(1, &star_texture_);
    if (cube_instance_vbo_) glDeleteBuffers(1, &cube_instance_vbo_);
    if (cube_mesh_vbo_) glDeleteBuffers(1, &cube_mesh_vbo_);
    if (cube_vao_) glDeleteVertexArrays(1, &cube_vao_);
    star_texture_ = cube_instance_vbo_ = cube_mesh_vbo_ = cube_vao_ = 0;
    star_core_shader_.reset();
    star_glow_shader_.reset();
    cube_shader_.reset();
    cube_instances_.clear();
}

void TrailRenderer::render_star_circle(const std::vector<GlowParticleInstance>& particles,
                                       const Eigen::Matrix4f& view_projection,
                                       const Eigen::Vector3f& camera_right,
                                       const Eigen::Vector3f& camera_up,
                                       const TrailRenderingParameters& parameters)
{
    if (!initialized_ || particles.empty()) return;
    if (!star_texture_ || !particle_texture_ || !star_core_shader_ || !star_glow_shader_) {
        logger_->error("Star & Glow resources unavailable; cannot render particles");
        return;
    }
    const float size_scale = bounded(parameters.particle_size_scale, 0.1f, 3.0f, 1.0f);
    const float opacity = bounded(parameters.particle_opacity, 0.0f, 1.0f, 1.0f);
    const float near_strength = bounded(parameters.glow_near_intensity, 0.0f, 1.0f, 0.12f);
    const float far_strength = bounded(parameters.glow_far_intensity, 0.0f, 1.0f, 0.035f);
    particle_positions_->data.clear(); particle_uvs_->data.clear();
    particle_colors_->data.clear(); particle_lives_->data.clear(); particle_indices_->data.clear();
    std::array<GLsizei, 6> counts{};
    for (int group = 0; group < 6; ++group) {
        const SpriteKind kind = group % 2 == 0 ? SpriteKind::Star : SpriteKind::Circle;
        const int layer = group / 2;
        for (const auto& p : particles) {
            if (p.kind != kind || p.normalized_age >= 1.0f || !p.position.allFinite() ||
                !std::isfinite(p.size) || p.size <= 0.0f) continue;
            const float multiplier = layer == 0 ? 1.0f : (layer == 1 ? 1.8f : 2.6f);
            // 保留 B2 的近远层尺寸倍率；略缩放以适配 Dandelion 的近景相机。
            const float half = p.size * size_scale * multiplier * 0.5f * 0.82f;
            const Eigen::Vector3f right = camera_right * half, up = camera_up * half;
            const Eigen::Vector3f corners[4] = {
                p.position - right - up, p.position + right - up,
                p.position + right + up, p.position - right + up
            };
            const float uv[4][2] = {{0,0}, {1,0}, {1,1}, {0,1}};
            const float strength = layer == 0 ? 0.95f : (layer == 1 ? near_strength : far_strength);
            const float alpha = std::clamp(p.color.w() * opacity * strength, 0.0f, 1.0f);
            const Eigen::Vector3f color = layer == 0 ? p.color.head<3>() : Eigen::Vector3f(1.0f, 0.95f, 0.62f);
            const unsigned int base = static_cast<unsigned int>(particle_positions_->data.size() / 3);
            for (int i = 0; i < 4; ++i) {
                particle_positions_->data.insert(particle_positions_->data.end(),
                                                  {corners[i].x(), corners[i].y(), corners[i].z()});
                particle_uvs_->data.insert(particle_uvs_->data.end(), {uv[i][0], uv[i][1]});
                particle_colors_->data.insert(particle_colors_->data.end(),
                                               {color.x(), color.y(), color.z(), alpha});
                particle_lives_->data.push_back(p.normalized_age);
            }
            particle_indices_->data.insert(particle_indices_->data.end(),
                                            {base, base+1, base+2, base, base+2, base+3});
            counts[group] += 6;
        }
    }
    if (particle_indices_->data.empty()) return;
    ModeStateGuard state;
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    particle_vao_->bind();
    particle_positions_->to_gpu(); particle_uvs_->to_gpu();
    particle_colors_->to_gpu(); particle_lives_->to_gpu(); particle_indices_->to_gpu();
    GLsizei offset = 0;
    for (int group = 0; group < 6; ++group) {
        const GLsizei count = counts[group];
        if (count == 0) continue;
        Shader* program = group < 2 ? star_core_shader_.get() : star_glow_shader_.get();
        program->use();
        glUniformMatrix4fv(glGetUniformLocation(program->id, "view_projection"), 1, GL_FALSE,
                           view_projection.data());
        glUniform1i(glGetUniformLocation(program->id, "u_texture"), 0);
        glUniform1f(glGetUniformLocation(program->id, "u_stardust_blend"),
                    bounded(parameters.stardust_blend, 0.0f, 1.0f, 0.0f));
        glBindTexture(GL_TEXTURE_2D, group % 2 == 0 ? star_texture_ : particle_texture_);
        glBlendFunc(GL_SRC_ALPHA, group < 2 ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT,
                       reinterpret_cast<void*>(static_cast<std::size_t>(offset) * sizeof(unsigned int)));
        offset += count;
    }
}

void TrailRenderer::render_cubes(const std::vector<CubeParticleInstance>& particles,
                                 const Eigen::Matrix4f& view_projection,
                                 const Eigen::Vector3f& camera_position,
                                 const TrailRenderingParameters& parameters)
{
    if (!initialized_ || particles.empty()) return;
    if (!cube_shader_ || !cube_vao_ || !cube_instance_vbo_) {
        logger_->error("3D Cube resources unavailable; cannot render particles");
        return;
    }
    const float size_scale = bounded(parameters.particle_size_scale, 0.1f, 3.0f, 1.0f);
    const float opacity = bounded(parameters.particle_opacity, 0.0f, 1.0f, 1.0f);
    cube_instances_.clear();
    cube_instances_.reserve(particles.size() * 21);
    std::vector<const CubeParticleInstance*> ordered;
    ordered.reserve(particles.size());
    for (const auto& p : particles)
        if (p.position.allFinite()) ordered.push_back(&p);
    std::stable_sort(ordered.begin(), ordered.end(), [&](const auto* a, const auto* b) {
        return (a->position - camera_position).squaredNorm() >
               (b->position - camera_position).squaredNorm();
    });
    for (const CubeParticleInstance* instance : ordered) {
        const auto& p = *instance;
        if (p.normalized_age >= 1.0f || !p.position.allFinite() || !p.euler.allFinite() ||
            !std::isfinite(p.size) || p.size <= 0.0f) continue;
        Eigen::Matrix4f model = Eigen::Matrix4f::Identity();
        const Eigen::Matrix3f rotation = (Eigen::AngleAxisf(p.euler.z(), Eigen::Vector3f::UnitZ()) *
                                          Eigen::AngleAxisf(p.euler.y(), Eigen::Vector3f::UnitY()) *
                                          Eigen::AngleAxisf(p.euler.x(), Eigen::Vector3f::UnitX())).toRotationMatrix();
        // 与近距离的 Trail Lab 相机匹配，避免默认发射率下方块互相遮蔽。
        model.block<3, 3>(0, 0) = rotation * (p.size * size_scale * 0.55f);
        model.block<3, 1>(0, 3) = p.position;
        cube_instances_.insert(cube_instances_.end(), model.data(), model.data() + 16);
        cube_instances_.insert(cube_instances_.end(), {p.color.x(), p.color.y(), p.color.z(),
                                                        std::clamp(p.color.w() * opacity, 0.0f, 1.0f),
                                                        std::clamp(p.normalized_age, 0.0f, 1.0f)});
    }
    if (cube_instances_.empty()) return;
    ModeStateGuard state;
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    cube_shader_->use();
    glUniformMatrix4fv(glGetUniformLocation(cube_shader_->id, "view_projection"), 1,
                       GL_FALSE, view_projection.data());
    glUniform3f(glGetUniformLocation(cube_shader_->id, "u_light_direction"), 0.4f, 0.9f, 0.5f);
    glUniform1f(glGetUniformLocation(cube_shader_->id, "u_light_intensity"),
                bounded(parameters.cube_light_intensity, 0.0f, 2.0f, 0.8f));
    glUniform3fv(glGetUniformLocation(cube_shader_->id, "u_camera_position"), 1, camera_position.data());
    glUniform1f(glGetUniformLocation(cube_shader_->id, "u_material_strength"),
                bounded(parameters.cube_material, 0.0f, 1.0f, 0.0f));
    glBindVertexArray(cube_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, cube_instance_vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cube_instances_.size() * sizeof(float)),
                 cube_instances_.data(), GL_DYNAMIC_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 36, static_cast<GLsizei>(cube_instances_.size() / 21));
}
