#pragma once

#include "drz/gfx/MeshPool.hpp"

#include <glm/mat4x4.hpp>

#include <vector>
#include <string>

namespace drz::model_loader
{
struct MeshPrimative
{
    MeshHandle mesh_handle_;
    int material_index_ = -1;
};

struct MeshInstance
{
    MeshHandle mesh_handle_;
    glm::mat4 transform_ = glm::mat4(1.f);
};

struct Model
{
    std::vector<MeshPrimative> mesh_primatives_; // unique mesh primative uploads
    std::vector<MeshInstance> mesh_instances_;   // instances of primatives and their transforms

    bool is_valid() const
    {
        return !mesh_primatives_.empty();
    }
};

Model load_mesh_gltf(const std::string& path, MeshPool& pool);
} // namespace drz::model_loader
