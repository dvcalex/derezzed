#pragma once

#include "drz/util/BumpAllocator.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace drz
{

/**
 * @brief Per draw data allocator for GPU consumption
 */
class FrameRingBuffer
{
public:
    struct Slot
    {
        std::byte* ptr_;  // CPU pointer to write into
        uint32_t offset_; // global byte offset into the SSBO
        uint32_t bytes_;  // size of the slot
    };

    struct SlotIndex
    {
        std::byte* ptr_;
        uint32_t index_; // index into a slot rather than a byte offset
    };

    FrameRingBuffer(size_t per_region_bytes, size_t alignment, uint32_t binding_point = 0);
    ~FrameRingBuffer();

    // Delete copy
    FrameRingBuffer(const FrameRingBuffer&) = delete;
    FrameRingBuffer& operator=(const FrameRingBuffer&) = delete;

    FrameRingBuffer(FrameRingBuffer&&) = default;
    FrameRingBuffer& operator=(FrameRingBuffer&&) = default;


    Slot allocate(size_t bytes, size_t align);

    SlotIndex allocate_slot(uint32_t stride);

    void bind() const;

    void next_frame(); // rotates to next region, resets it

    uint32_t handle() const
    {
        return ssbo_;
    }

private:
    static constexpr size_t REGIONS = 3;
    uint32_t ssbo_ = 0;
    size_t ssbo_align_ = 0;
    std::byte* mapped_ = nullptr; // persistently mapped pointer to entire buffer
    size_t region_bytes_;
    size_t current_ = 0;
    uint32_t binding_point_ = 0;
    std::array<BumpAllocator, REGIONS> regions_;
};
} // namespace drz
