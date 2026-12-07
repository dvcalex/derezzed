#include "drz/gfx/MeshPool.hpp"

#include <glad/gl.h>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace drz
{

namespace
{
struct Vertex
{
    float x_, y_, z_;
    float nx_, ny_, nz_;
    float u_, v_;
};
static_assert(sizeof(Vertex) == 32);
} // namespace

MeshPool::MeshPool(size_t max_vertices, size_t max_indices)
    : vertex_capacity_(max_vertices), index_capacity_(max_indices)
{

    glCreateBuffers(1, &vertex_buffer_handle_);
    glCreateBuffers(1, &index_buffer_handle_);
    glNamedBufferStorage(vertex_buffer_handle_, max_vertices * sizeof(Vertex), nullptr, GL_DYNAMIC_STORAGE_BIT);
    glNamedBufferStorage(index_buffer_handle_, max_indices * sizeof(uint32_t), nullptr, GL_DYNAMIC_STORAGE_BIT);

    glCreateVertexArrays(1, &vertex_layout_handle_);
    glVertexArrayVertexBuffer(vertex_layout_handle_, 0, vertex_buffer_handle_, 0, sizeof(Vertex));
    glVertexArrayElementBuffer(vertex_layout_handle_, index_buffer_handle_);

    glEnableVertexArrayAttrib(vertex_layout_handle_, 0);
    glVertexArrayAttribFormat(vertex_layout_handle_, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, x_));
    glVertexArrayAttribBinding(vertex_layout_handle_, 0, 0);

    glEnableVertexArrayAttrib(vertex_layout_handle_, 1);
    glVertexArrayAttribFormat(vertex_layout_handle_, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, nx_));
    glVertexArrayAttribBinding(vertex_layout_handle_, 1, 0);

    glEnableVertexArrayAttrib(vertex_layout_handle_, 2);
    glVertexArrayAttribFormat(vertex_layout_handle_, 2, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, u_));
    glVertexArrayAttribBinding(vertex_layout_handle_, 2, 0);
}

MeshPool::~MeshPool()
{
    glDeleteVertexArrays(1, &vertex_layout_handle_);
    glDeleteBuffers(1, &vertex_buffer_handle_);
    glDeleteBuffers(1, &index_buffer_handle_);
}

MeshHandle MeshPool::upload(const MeshDesc& desc)
{
    const size_t vert_count = desc.positions_.size() / 3;
    const size_t index_count = desc.indices_.size();

    assert(desc.positions_.size() % 3 == 0);
    assert(desc.normals_.empty() || desc.normals_.size() == vert_count * 3);
    assert(desc.uvs_.empty() || desc.uvs_.size() == vert_count * 2);

    if (vertex_head_ + vert_count > vertex_capacity_)
    {
        return {};
    }
    if (index_head_ + index_count > index_capacity_)
    {
        return {};
    }

    std::vector<Vertex> verts(vert_count);
    for (size_t i = 0; i < vert_count; ++i)
    {
        verts[i].x_ = desc.positions_[i * 3 + 0];
        verts[i].y_ = desc.positions_[i * 3 + 1];
        verts[i].z_ = desc.positions_[i * 3 + 2];

        if (!desc.normals_.empty())
        {
            verts[i].nx_ = desc.normals_[i * 3 + 0];
            verts[i].ny_ = desc.normals_[i * 3 + 1];
            verts[i].nz_ = desc.normals_[i * 3 + 2];
        }
        if (!desc.uvs_.empty())
        {
            verts[i].u_ = desc.uvs_[i * 2 + 0];
            verts[i].v_ = desc.uvs_[i * 2 + 1];
        }
    }

    glNamedBufferSubData(
        vertex_buffer_handle_, vertex_head_ * sizeof(Vertex), verts.size() * sizeof(Vertex), verts.data());

    glNamedBufferSubData(
        index_buffer_handle_, index_head_ * sizeof(uint32_t), desc.indices_.size_bytes(), desc.indices_.data());

    slices_.push_back({
        .first_index_ = static_cast<uint32_t>(index_head_),
        .index_count_ = static_cast<uint32_t>(index_count),
        .base_vertex_ = static_cast<uint32_t>(vertex_head_),
    });

    vertex_head_ += vert_count;
    index_head_ += index_count;

    return MeshHandle {static_cast<uint32_t>(slices_.size())};
}

MeshSlice MeshPool::slice(MeshHandle h) const
{
    return slices_[h.id_ - 1];
}

void MeshPool::bind()
{
    glBindVertexArray(vertex_layout_handle_);
}

} // namespace drz
