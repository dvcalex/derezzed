#pragma once

#include <cstddef>

namespace drz
{

/**
 * @brief Linear allocator that can only allocate, bump, and reset. Cannot freeing individual allocations, just entire
 * buffer.
 */
class BumpAllocator
{
public:
    constexpr BumpAllocator() noexcept = default;

    constexpr BumpAllocator(std::byte* base, size_t capacity) noexcept : base_(base), capacity_(capacity) {}

    /**
     * @brief Calculates new head position based on size of allocation, rounded to the next multiple of
     * align.
     *
     * @param bytes Size in bytes to allocate.
     * @param align Byte alignment for the new head ptr.
     * @return std::byte* Returns nullptr if request doesn't fit.
     */
    constexpr std::byte* allocate(size_t bytes, size_t align) noexcept
    {
        size_t aligned_head = ((head_ + align - 1) / align) * align;

        if (aligned_head + bytes > capacity_)
        {
            return nullptr; // not enough space
        }

        std::byte* ptr = base_ + aligned_head;
        head_ = aligned_head + bytes;
        return ptr;
    }

    constexpr void reset() noexcept
    {
        head_ = 0;
    }

    constexpr size_t bytes_used() const noexcept
    {
        return head_;
    }

    constexpr size_t bytes_capacity() const noexcept
    {
        return capacity_;
    }

private:
    std::byte* base_ = nullptr;
    size_t capacity_ = 0;
    size_t head_ = 0;
};
} // namespace drz
