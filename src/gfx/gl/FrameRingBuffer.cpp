#include "drz/gfx/FrameRingBuffer.hpp"

#include "drz/util/BumpAllocator.hpp"

#include <glad/gl.h>
#include <stdexcept>
#include <cassert>

namespace drz
{
FrameRingBuffer::FrameRingBuffer(size_t per_region_bytes, size_t alignment, uint32_t binding_point)
    : region_bytes_(per_region_bytes), ssbo_align_(alignment), binding_point_(binding_point)
{
    if (region_bytes_ % ssbo_align_ != 0)
    {
        throw std::runtime_error("FrameRingBuffer region size must be multiple of alignment");
    }
    size_t total = region_bytes_ * REGIONS;

    glCreateBuffers(1, &ssbo_);
    GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
    glNamedBufferStorage(ssbo_, total, nullptr, flags);
    mapped_ = static_cast<std::byte*>(glMapNamedBufferRange(ssbo_, 0, total, flags));
    if (!mapped_)
    {
        throw std::runtime_error("SSBO map failed");
    }

    for (size_t i = 0; i < REGIONS; ++i)
    {
        regions_[i] = BumpAllocator(mapped_ + i * region_bytes_, region_bytes_);
    }
}

FrameRingBuffer::~FrameRingBuffer()
{
    if (ssbo_)
    {
        glUnmapNamedBuffer(ssbo_);
        glDeleteBuffers(1, &ssbo_);
    }
}

FrameRingBuffer::Slot FrameRingBuffer::allocate(size_t bytes, size_t align)
{
    size_t effective_align = std::max(align, ssbo_align_);
    std::byte* ptr = regions_[current_].allocate(bytes, effective_align);
    if (!ptr)
    {
        throw std::runtime_error("FrameRingBuffer region overflow");
    }
    uint32_t offset = static_cast<uint32_t>(ptr - mapped_);
    return {ptr, offset, static_cast<uint32_t>(bytes)};
}

FrameRingBuffer::SlotIndex FrameRingBuffer::allocate_slot(uint32_t stride)
{
    assert(stride % 16 == 0);

    // compute how far the next global byte is from a stride boundary and use that many bytes as padding
    size_t global_next = current_ * region_bytes_ + regions_[current_].bytes_used();
    size_t pad = (stride - (global_next % stride)) % stride;

    auto _ = allocate(pad, 1);                                                  // burn some space as padding
    Slot slot = allocate(stride, 1);                                            // allocate stride-sized slot
    assert(slot.offset_ % stride == 0 && "slot is not on a slot-size boundary"); // sanity check

    // when converting byte position into an element index, this division should now alwyas come out as a whole #
    return {slot.ptr_, slot.offset_ / stride};
}

void FrameRingBuffer::bind() const
{
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding_point_, ssbo_);
};

void FrameRingBuffer::next_frame()
{
    current_ = (current_ + 1) % REGIONS;
    regions_[current_].reset();
}

} // namespace drz
