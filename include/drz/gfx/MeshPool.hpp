#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace drz
{

struct MeshHandle
{
    uint32_t id_ = 0; // 0 is invalid
};

struct MeshDesc
{
    std::span<const float> positions_; // 3 floats per vert
    std::span<const float> normals_;   // 3 floats per vert
    std::span<const float> uvs_;       // 2 floats per vert
    std::span<const uint32_t> indices_;
};

struct MeshSlice
{
    uint32_t first_index_;
    uint32_t index_count_;
    uint32_t base_vertex_;
};

// One shared vao, vbo, and ibo holding many meshed packed together
// All meshes share the format: pos(3) + normal(3) + uv(2)
class MeshPool
{
public:
    MeshPool(size_t max_vertices, size_t max_indices);
    ~MeshPool();

    MeshPool(const MeshPool&) = delete;
    MeshPool& operator=(const MeshPool&) = delete;
    MeshPool(MeshPool&&) = delete;
    MeshPool& operator=(MeshPool&&) = delete;

    MeshHandle upload(const MeshDesc& desc);
    MeshSlice slice(MeshHandle h) const;
    void bind(); // binds the pool's vertex layout / vao

private:
    uint32_t vertex_layout_handle_ = 0;
    uint32_t vertex_buffer_handle_ = 0;
    uint32_t index_buffer_handle_ = 0;

    size_t vertex_capacity_ = 0;
    size_t index_capacity_ = 0;
    size_t vertex_head_ = 0;
    size_t index_head_ = 0;

    std::vector<MeshSlice> slices_;
};

} // namespace drz
