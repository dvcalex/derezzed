#pragma once

#include <cstdint>

namespace drz
{

class IndirectRingBuffer
{
public:
    explicit IndirectRingBuffer(uint32_t bytes_per_frame);
    ~IndirectRingBuffer();
    IndirectRingBuffer(const IndirectRingBuffer&) = delete;
    IndirectRingBuffer& operator=(const IndirectRingBuffer&) = delete;
    IndirectRingBuffer(IndirectRingBuffer&&) = delete;
    IndirectRingBuffer& operator=(IndirectRingBuffer&&) = delete;

    void next_frame(); // advance to next sub-region, reset bump cursor

    struct Allocation
    {
        void* ptr_; // CPU writable
        uint32_t byte_offset_;
    };
    Allocation allocate(uint32_t bytes);

    uint32_t handle() const;
    void bind() const;

private:
    static constexpr uint32_t NUM_FRAMES = 3;
    uint32_t buffer_handle_ = 0;
    uint8_t* mapped_ = nullptr;
    uint32_t bytes_per_frame_ = 0;
    uint32_t cur_frame_ = 0;
    uint32_t cur_frame_offset_ = 0;
};
} // namespace drz
