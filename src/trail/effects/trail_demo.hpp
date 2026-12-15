#pragma once

#include <vector>
#include <Eigen/Core>
#include "../common/ribbon_mesh_data.hpp"
#include "../common/particle_instance_data.hpp"

class TrailDemo
{
public:
    void update(float time, const Eigen::Vector3f& reference);
    const RibbonMeshData& ribbon() const;
    const std::vector<ParticleInstanceData>& particles() const;

private:
    RibbonMeshData ribbon_;
    std::vector<ParticleInstanceData> particles_;
};
