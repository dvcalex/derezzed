#include "drz/gfx/IndirectRingBuffer.hpp"

#include <glad/gl.h>

#include <cassert>
#include <cstdint>
#include <stdexcept>

namespace drz
{

IndirectRingBuffer::IndirectRingBuffer(uint32_t bytes_per_frame)
{
    this->bytes_per_frame_ = bytes_per_frame;

    glCreateBuffers(1, &buffer_handle_);
    glNamedBufferStorage(buffer_handle_,
                         bytes_per_frame * NUM_FRAMES,
                         nullptr,
                         GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT);
    mapped_ =
        static_cast<uint8_t*>(glMapNamedBufferRange(buffer_handle_,
                                                    0,
                                                    bytes_per_frame * NUM_FRAMES,
                                                    GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT));
    if (!mapped_)
    {
        throw std::runtime_error("Indirect buffer map failed");
    }
}

IndirectRingBuffer::~IndirectRingBuffer()
{
    if (buffer_handle_)
    {
        glUnmapNamedBuffer(buffer_handle_);
        glDeleteBuffers(1, &buffer_handle_);
    }
}

void IndirectRingBuffer::next_frame()
{
    cur_frame_ = (cur_frame_ + 1) % NUM_FRAMES;
    cur_frame_offset_ = 0; // reset bump cursor
}

IndirectRingBuffer::Allocation IndirectRingBuffer::allocate(uint32_t bytes)
{
    assert(cur_frame_offset_ + bytes <= bytes_per_frame_ && "indirect ring overflow");
    uint32_t frame_base = cur_frame_ * bytes_per_frame_;
    Allocation a {
        .ptr_ = mapped_ + frame_base + cur_frame_offset_,
        .byte_offset_ = frame_base + cur_frame_offset_,
    };
    cur_frame_offset_ += bytes;
    return a;
}

uint32_t IndirectRingBuffer::handle() const
{
    return buffer_handle_;
}

void IndirectRingBuffer::bind() const
{
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, buffer_handle_);
}

} // namespace drz
