#pragma once

#include "drz/gfx/MeshPool.hpp"

#include <vector>
#include <string>

namespace drz::model_loader
{
struct MeshPrimative
{
    MeshHandle mesh_handle_;
    int material_index_ = -1;
};

struct Model
{
    std::vector<MeshPrimative> mesh_primatives_;

    bool is_valid() const
    {
        return !mesh_primatives_.empty();
    }
};

Model load_mesh_gltf(const std::string& path, MeshPool& pool);
} // namespace drz::model_loader
