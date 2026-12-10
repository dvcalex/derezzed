#pragma once

#include "drz/gfx/MeshPool.hpp"
#include "drz/gfx/FrameRingBuffer.hpp"
#include "drz/gfx/IndirectRingBuffer.hpp"
#include <SDL3/SDL_video.h>
#include <vector>
#include <cstdint>
#include <cstring>
#include <memory>

namespace drz
{
struct FrameStats
{
    uint32_t submits_ = 0;    // total draw commands submitted this frame
    uint32_t draw_calls_ = 0; // actual glDraws issues
    uint32_t ssbo_binds_ = 0;
    uint32_t state_changes_ = 0;
    float cpu_flush_ms_ = 0.0f; // elapsed time inside flush() this frame
};

using PipelineStateId = uint32_t;
using SortKey = uint64_t;

enum class BlendSrcFactor : uint8_t
{
    Zero,
    One,
    SrcAlpha,
    OneMinusSrcAlpha
};

enum class BlendDstFactor : uint8_t
{
    Zero,
    One,
    SrcAlpha,
    OneMinusSrcAlpha
};

enum class BlendEquation : uint8_t
{
    Add,
    Subtract
};

enum class CullMode : uint8_t
{
    Back,
    Front
};


struct PipelineState
{
    // object handles
    uint32_t shader_handle_ = 0;
    std::vector<uint32_t> texture_handles_ {};

    // blend state
    bool enable_blend_ = false;
    BlendSrcFactor blend_src_factor_ = BlendSrcFactor::One;
    BlendDstFactor blend_dst_factor_ = BlendDstFactor::Zero;
    BlendEquation blend_equation_ = BlendEquation::Add;

    // depth buffer flags
    bool enable_depth_test_ = false;
    bool enable_depth_write_ = false;

    // face culling
    bool enable_cull_face_ = false;
    CullMode cull_mode_ = CullMode::Back;

    // stencil buffer flags
    bool enable_stencil_test_ = false;
    // TODO

    // scissor test
    bool enable_scissor_test_ = false;
    int scissor_x_ = 0;
    int scissor_y_ = 0;
    int scissor_width_ = 0;
    int scissor_height_ = 0;
};

inline bool operator==(const PipelineState& lhs, const PipelineState& rhs)
{
    return lhs.shader_handle_ == rhs.shader_handle_ && lhs.texture_handles_ == rhs.texture_handles_ &&
        lhs.enable_blend_ == rhs.enable_blend_ && lhs.blend_src_factor_ == rhs.blend_src_factor_ &&
        lhs.blend_dst_factor_ == rhs.blend_dst_factor_ && lhs.blend_equation_ == rhs.blend_equation_ &&
        lhs.enable_depth_test_ == rhs.enable_depth_test_ && lhs.enable_depth_write_ == rhs.enable_depth_write_ &&
        lhs.enable_cull_face_ == rhs.enable_cull_face_ && lhs.cull_mode_ == rhs.cull_mode_ &&
        lhs.enable_stencil_test_ == rhs.enable_stencil_test_ && lhs.enable_scissor_test_ == rhs.enable_scissor_test_ &&
        lhs.scissor_x_ == rhs.scissor_x_ && lhs.scissor_y_ == rhs.scissor_y_ &&
        lhs.scissor_width_ == rhs.scissor_width_ && lhs.scissor_height_ == rhs.scissor_height_;
}

inline bool operator!=(const PipelineState& lhs, const PipelineState& rhs)
{
    return !(lhs == rhs);
}

class RenderTarget;

struct PassDesc
{
    const RenderTarget* rt_ = nullptr;
    bool clear_color_ = false;
    bool clear_depth_ = false;
    float clear_r_ = 0.f;
    float clear_g_ = 0.f;
    float clear_b_ = 0.f;
    float clear_a_ = 1.f;
};

struct PassRecord
{
    PassDesc desc_;
    bool was_cleared_ = false;
};

struct DrawPacket
{
    MeshHandle mesh_;
    uint32_t base_instance_ = 0; // element index
    uint32_t instance_count_ = 1;
};

inline SortKey gen_sort_key(uint8_t pass, PipelineStateId state, uint32_t order = 0)
{
    // Idea: pack a pass #, unique state id, and order for optional explicit depth/transparency ordering
    // - pass is uint8_t (range 0-255) and is shifted all the way left.
    // - state is uint32_t but is masked by 0b111111111111111111111111 so its width becomes 24 bits and shift left 32
    // bits (64 - 8 - 24 = 32 bit shift)
    // - order is uint32_t at the very end.
    return (uint64_t(pass) << 56) | ((uint64_t(state) & 0b111111111111111111111111) << 32) | uint64_t(order);
}


class Renderer
{
public:
    /**
     * @brief For handling graphics api-specific setup called by Engine before window creation.
     *  ex. Configure SDL/GL.
     */
    static void configure_window_attributes();

    static SDL_WindowFlags window_flags();

    Renderer(SDL_Window* window);

    ~Renderer();

    // Delete copy
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void use_mesh_pool(MeshPool& pool);

    // Declare a new persistent render pass. Call once like an init function.
    uint8_t declare_pass(const PassDesc& pass_desc);

    // Add a new pipeline state to the states list. Returns an id to that state.
    PipelineStateId register_state(const PipelineState& state);

    template <typename T> uint32_t push_draw_data(const T& data)
    {
        constexpr uint32_t stride = (sizeof(T) + 15u) & ~15u; // round up to what would be std430 boundary

        auto slot = frame_ring_buffer_->allocate_slot(stride);
        std::memcpy(slot.ptr_, &data, sizeof(T));
        return slot.index_;
    }

    void submit(SortKey key, const DrawPacket& packet);

    // Flush current draw commands buffer and make draw calls.
    void flush();

    // Rotates current frame buffer and resets the new one.
    void end_frame();

    // "Blit", or block image transfer, pixels from source to screen.
    void blit_to_screen(const RenderTarget& source);

    // Called by Engine on window resize.
    void set_viewport(int width, int height);


    void reset_frame_stats()
    {
        frame_stats_ = {};
    }

    const FrameStats& last_frame_stats() const
    {
        return frame_stats_;
    }

private:
    // Tell the renderer where to render to. If nullptr, render to window's backbuffer.
    void bind_target(const RenderTarget* target);

    void apply_pipeline_state(const PipelineState& state) const;

    int width_ = 0;
    int height_ = 0;

    SDL_GLContext context_ = nullptr;
    FrameStats frame_stats_;

    MeshPool* mesh_pool_ = nullptr;

    std::vector<PipelineState> states_; // all pipeline states where the index is PipelineStateId
    PipelineState last_applied_state_;
    bool has_applied_state_ = false;

    std::vector<PassRecord> passes_;

    std::unique_ptr<FrameRingBuffer> frame_ring_buffer_; // manages per-frame SSBO for draw data

    std::unique_ptr<IndirectRingBuffer> indirect_ring_buffer_; // manages indirect draw commands

    // ### Per-frame buffers cleared in flush() ###

    std::vector<SortKey> sort_keys_;     // used to sort the draw call orders
    std::vector<uint32_t> perm_;         // a permutation of draw_indices sorted by sort_keys
    std::vector<uint32_t> draw_indices_; // index into draws
    std::vector<DrawPacket> draws_;      // draw data
};
} // namespace drz
