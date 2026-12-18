#pragma once

#include <memory>
#include <vector>

#include <Eigen/Core>
#include <spdlog/spdlog.h>

#include "../common/ribbon_mesh_data.hpp"
#include "../common/particle_instance_data.hpp"
#include "../particle/star_circle_trail.hpp"
#include "../particle/cube_particle_trail.hpp"
#include "../../platform/gl.hpp"
#include "../../utils/rendering.hpp"

class Shader;

class TrailRenderer
{
public:
    TrailRenderer();
    ~TrailRenderer();
    void initialize();
    void render_ribbon(const RibbonMeshData& data, const Eigen::Matrix4f& view_projection,
                       const TrailRenderingParameters& parameters);
    void render_particles(const std::vector<ParticleInstanceData>& particles,
                          const Eigen::Matrix4f& view_projection,
                          const Eigen::Vector3f& camera_right,
                          const Eigen::Vector3f& camera_up,
                          const TrailRenderingParameters& parameters);
    void render_star_circle(const std::vector<GlowParticleInstance>& particles,
                            const Eigen::Matrix4f& view_projection,
                            const Eigen::Vector3f& camera_right,
                            const Eigen::Vector3f& camera_up,
                            const TrailRenderingParameters& parameters);
    void render_cubes(const std::vector<CubeParticleInstance>& particles,
                      const Eigen::Matrix4f& view_projection,
                      const Eigen::Vector3f& camera_position,
                      const TrailRenderingParameters& parameters);
    void shutdown();
    /*! \~chinese 设置驱动纹理流动的模拟时间（由集成层按模拟步长推进）。 */
    void set_simulation_time(double time);
    void set_visual_style(TrailVisualStyle style);
    void set_particle_representation(ParticleRepresentation representation);

private:
    void initialize_modes();
    void shutdown_modes();
    bool initialized_ = false;
    std::shared_ptr<spdlog::logger> logger_;
    std::unique_ptr<Shader> shader_;

    // Cached uniform locations (queried once in initialize()).
    GLint loc_view_projection_ = -1;
    GLint loc_disc_ = -1;
    GLint loc_scroll_ = -1;
    GLint loc_opacity_ = -1;
    GLint loc_texture_ = -1;
    GLint loc_time_ = -1;
    GLint loc_flow_speed_ = -1;
    GLint loc_style_ = -1;
    GLint loc_particle_representation_ = -1;
    GLint loc_smoke_detail_ = -1;
    GLint loc_stardust_blend_ = -1;
    double simulation_time_ = 0.0;
    TrailVisualStyle visual_style_ = TrailVisualStyle::Energy;
    ParticleRepresentation particle_representation_ = ParticleRepresentation::Billboard;

    // Procedural textures.
    unsigned int ribbon_texture_ = 0;
    unsigned int particle_texture_ = 0;
    unsigned int star_texture_ = 0;
    std::unique_ptr<Shader> star_core_shader_;
    std::unique_ptr<Shader> star_glow_shader_;
    std::unique_ptr<Shader> cube_shader_;
    unsigned int cube_vao_ = 0;
    unsigned int cube_mesh_vbo_ = 0;
    unsigned int cube_instance_vbo_ = 0;
    std::vector<float> cube_instances_;

    // Ribbon buffers.
    std::unique_ptr<GL::VertexArrayObject> ribbon_vao_;
    std::unique_ptr<GL::ArrayBuffer<float, 3>> ribbon_positions_;
    std::unique_ptr<GL::ArrayBuffer<float, 2>> ribbon_uvs_;
    std::unique_ptr<GL::ArrayBuffer<float, 4>> ribbon_colors_;
    std::unique_ptr<GL::ElementArrayBuffer<3>> ribbon_indices_;

    // Particle buffers.
    std::unique_ptr<GL::VertexArrayObject> particle_vao_;
    std::unique_ptr<GL::ArrayBuffer<float, 3>> particle_positions_;
    std::unique_ptr<GL::ArrayBuffer<float, 2>> particle_uvs_;
    std::unique_ptr<GL::ArrayBuffer<float, 4>> particle_colors_;
    std::unique_ptr<GL::ArrayBuffer<float, 1>> particle_lives_;
    std::unique_ptr<GL::ElementArrayBuffer<3>> particle_indices_;
};
