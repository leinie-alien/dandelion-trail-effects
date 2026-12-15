#pragma once

#include <memory>
#include <vector>

#include <Eigen/Core>
#include <spdlog/spdlog.h>

#include "../common/ribbon_mesh_data.hpp"
#include "../common/particle_instance_data.hpp"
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
    void shutdown();
    /*! \~chinese 设置驱动纹理流动的模拟时间（由集成层按模拟步长推进）。 */
    void set_simulation_time(double time);

private:
    bool initialized_ = false;
    std::shared_ptr<spdlog::logger> logger_;
    std::unique_ptr<Shader> shader_;

    // Cached uniform locations (queried once in initialize()).
    GLint loc_view_projection_ = -1;
    GLint loc_disc_ = -1;
    GLint loc_scroll_ = -1;
    GLint loc_opacity_ = -1;
    GLint loc_texture_ = -1;
    double simulation_time_ = 0.0;

    // Procedural textures.
    unsigned int ribbon_texture_ = 0;
    unsigned int particle_texture_ = 0;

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
