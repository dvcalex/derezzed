#include "drz/gfx/Renderer.hpp"

#include "drz/gfx/MeshPool.hpp"
#include "drz/gfx/IndirectRingBuffer.hpp"
#include "drz/util/Logger.hpp"
#include "drz/util/DebugBreak.hpp"
#include "drz/gfx/FrameRingBuffer.hpp"
#include "drz/gfx/RenderTarget.hpp"

#include <glad/gl.h> // must precede <SDL3/SDL_opengl.h>

#include <SDL3/SDL_video.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

const char* gl_debug_source_str(GLenum source)
{
    switch (source)
    {
    case GL_DEBUG_SOURCE_API:
        return "API";
    case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
        return "WINDOW";
    case GL_DEBUG_SOURCE_SHADER_COMPILER:
        return "SHADER";
    case GL_DEBUG_SOURCE_THIRD_PARTY:
        return "THIRD_PARTY";
    case GL_DEBUG_SOURCE_APPLICATION:
        return "APP";
    case GL_DEBUG_SOURCE_OTHER:
        return "OTHER";
    default:
        return "?";
    }
}

const char* gl_debug_type_str(GLenum type)
{
    switch (type)
    {
    case GL_DEBUG_TYPE_ERROR:
        return "ERROR";
    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
        return "DEPRECATED";
    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
        return "UB";
    case GL_DEBUG_TYPE_PORTABILITY:
        return "PORTABILITY";
    case GL_DEBUG_TYPE_PERFORMANCE:
        return "PERF";
    case GL_DEBUG_TYPE_MARKER:
        return "MARKER";
    case GL_DEBUG_TYPE_PUSH_GROUP:
        return "PUSH";
    case GL_DEBUG_TYPE_POP_GROUP:
        return "POP";
    case GL_DEBUG_TYPE_OTHER:
        return "OTHER";
    default:
        return "?";
    }
}

static bool debugger_attached()
{
    static const bool cached = []
    {
        std::ifstream status("/proc/self/status");
        for (std::string line; std::getline(status, line);)
        {
            if (line.rfind("TracerPid:", 0) == 0)
            {
                int tracer = 0;
                std::sscanf(line.c_str(), "TracerPid: %d", &tracer);
                return tracer != 0;
            }
        }
        return false;
    }();
    return cached;
}

void GLAPIENTRY gl_debug_message(GLenum source,
                                 GLenum type,
                                 GLuint id,
                                 GLenum severity,
                                 GLsizei /*length*/,
                                 const GLchar* message,
                                 const void* /*userParam*/)
{
    // Filter out NOTIFICATION logs
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION)
    {
        return;
    }

    const char* sev = "?";
    switch (severity)
    {
    case GL_DEBUG_SEVERITY_HIGH:
        sev = "HIGH";
        break;
    case GL_DEBUG_SEVERITY_MEDIUM:
        sev = "MED";
        break;
    case GL_DEBUG_SEVERITY_LOW:
        sev = "LOW";
        break;
    default:
        break;
    }

    DRZ_LOGF("[GL][{}][{}][{}] id={} {}", sev, gl_debug_source_str(source), gl_debug_type_str(type), id, message);
    DRZ_FLUSH_LOG();

#ifndef NDEBUG
    // Trap on HIGH severity errors so debugger stops on the GL call in the stack frame
    // Outside of the debugger, the program will just exit
    if (severity == GL_DEBUG_SEVERITY_HIGH)
    {
        if (debugger_attached())
        {
            DEBUG_BREAK();
        }
        else
        {
            std::abort();
        }
    }
#endif
}

struct DrawElementsIndirectCommand
{
    uint32_t count_;          // indices count
    uint32_t instance_count_; // instances of this command to repeat
    uint32_t first_index_;    // where in the ibo to start
    int32_t base_vertex_;     // added to index values before vbo lookup
    uint32_t base_instance_;
};
static_assert(sizeof(DrawElementsIndirectCommand) == 20); // guard against accidental padding in the struct

GLenum blend_factor(drz::BlendSrcFactor f)
{
    switch (f)
    {
    case drz::BlendSrcFactor::One:
        return GL_ONE;
    case drz::BlendSrcFactor::Zero:
        return GL_ZERO;
    case drz::BlendSrcFactor::SrcAlpha:
        return GL_SRC1_ALPHA;
    case drz::BlendSrcFactor::OneMinusSrcAlpha:
        return GL_ONE_MINUS_SRC_ALPHA;
    default:
        assert(false);
        std::abort();
        return 0;
    }
}

GLenum blend_factor(drz::BlendDstFactor f)
{
    switch (f)
    {
    case drz::BlendDstFactor::One:
        return GL_ONE;
    case drz::BlendDstFactor::Zero:
        return GL_ZERO;
    case drz::BlendDstFactor::SrcAlpha:
        return GL_SRC_ALPHA;
    case drz::BlendDstFactor::OneMinusSrcAlpha:
        return GL_ONE_MINUS_SRC_ALPHA;
    default:
        assert(false);
        std::abort();
        return 0;
    }
}

GLenum blend_equation(drz::BlendEquation e)
{
    switch (e)
    {
    case drz::BlendEquation::Add:
        return GL_FUNC_ADD;
    case drz::BlendEquation::Subtract:
        return GL_FUNC_SUBTRACT;
    default:
        assert(false);
        std::abort();
        return 0;
    }
}

} // anonymous namespace

namespace drz
{

// api-specific window configuration
void Renderer::configure_window_attributes()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
#ifndef NDEBUG
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
}

SDL_WindowFlags Renderer::window_flags()
{
    return SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
}

Renderer::Renderer(SDL_Window* window)
{
    // Create OpenGL context
    context_ = SDL_GL_CreateContext(window);
    if (!context_)
    {
        throw std::runtime_error(std::string("SDL_GL_CreateContext: ") + SDL_GetError());
    }
    // Load GLAD
    if (!gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress))
    {
        throw std::runtime_error("gladLoadGL failed");
    }

    // enable debug callback if we got a debug context
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if (flags & GL_CONTEXT_FLAG_DEBUG_BIT)
    {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(&gl_debug_message, nullptr);
        glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
    }

    // Set initial viewport in pixel size
    SDL_GetWindowSizeInPixels(window, &width_, &height_);
    glViewport(0, 0, width_, height_); // set viewport to window size

    // Query ssbo alignment
    GLint ssbo_align = 0;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT, &ssbo_align);
    DRZ_LOGF("ssbo align={}", ssbo_align);
    DRZ_FLUSH_LOG();

    // Build frame ring buffer
    constexpr size_t REGION_BYTES = 128 * 1024 * 1024;
    frame_ring_buffer_ = std::make_unique<FrameRingBuffer>(REGION_BYTES, static_cast<size_t>(ssbo_align));

    // Build indirect command ring buffer
    constexpr size_t INDIRECT_BYTES_PER_FRAME = 16 * 1024 * 1024;
    indirect_ring_buffer_ = std::make_unique<IndirectRingBuffer>(INDIRECT_BYTES_PER_FRAME);
}

Renderer::~Renderer()
{
    SDL_GL_DestroyContext(context_);
}

void Renderer::use_mesh_pool(MeshPool& pool)
{
    mesh_pool_ = &pool;
}

uint8_t Renderer::declare_pass(const PassDesc& pass_desc)
{
    assert(passes_.size() <= std::numeric_limits<uint8_t>::max() && "pass id must fit in a uint8_t");
    passes_.push_back({pass_desc, false});
    return passes_.size() - 1;
}

void Renderer::bind_target(const RenderTarget* target)
{
    if (target)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer_handle());
        glViewport(0, 0, target->width(), target->height());
    }
    else
    {
        // set to default framebuffer
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width_, height_);
    }
}

PipelineStateId Renderer::register_state(const PipelineState& state_to_register)
{
    // Compare currently registered states to the state we have
    for (size_t i = 0; i < states_.size(); ++i)
    {
        // if state is already registered, dont add it since we only want unique pipeline states
        if (states_[i] == state_to_register)
        {
            return static_cast<PipelineStateId>(i);
        }
    }
    // add state
    states_.push_back(state_to_register);

    // return its index as an id
    return static_cast<PipelineStateId>(states_.size() - 1);
}

void Renderer::submit(SortKey key, const DrawPacket& packet)
{
    // add draw's sort key
    sort_keys_.push_back(key);

    // index is at end of current draws vector
    draw_indices_.push_back(static_cast<uint32_t>(draws_.size()));

    // now add actual packet
    draws_.push_back(packet);

    ++frame_stats_.submits_;
}

void Renderer::flush()
{
    // early exit since nothing to flush
    if (sort_keys_.empty())
        return;

    auto t0 = std::chrono::steady_clock::now(); // starting time

    assert(mesh_pool_ && "Renderer::flush called before use_mesh_pool");
    mesh_pool_->bind();            // one-time vao bind for mesh pool
    indirect_ring_buffer_->bind(); // one-time bind for indirect draw commands buffer

    // bind whole ssbo once for the frame
    frame_ring_buffer_->bind();
    ++frame_stats_.ssbo_binds_;

    // make space in the "sort-key index" permutation array
    perm_.resize(sort_keys_.size());

    // fill with 0,1,2, ... n
    std::iota(perm_.begin(), perm_.end(), 0u);

    // sort indices based on their keys
    std::sort(perm_.begin(), perm_.end(), [&](uint32_t a, uint32_t b) { return sort_keys_[a] < sort_keys_[b]; });

    // loop through draw commands
    const size_t N = perm_.size();
    uint8_t current_pass_id = 255; // sentinel
    for (uint32_t run_start = 0; run_start < N;)
    {
        // get head sort key
        const SortKey head_key = sort_keys_[perm_[run_start]];

        // extract pass and state ids from generated sort key (refer to gen_sort_key())
        const uint8_t head_pass_id = static_cast<uint8_t>(head_key >> 56);
        const PipelineStateId head_state_id =
            static_cast<PipelineStateId>((head_key >> 32) & 0b111111111111111111111111);

        // Get range of draw commands that have the same pipeline state as our current one.
        // Skip order bits (by bit shifting >> 32) since order isnt something that requires a state change in this case,
        // its just for ordering draw calls.
        size_t run_end = run_start + 1;
        while (run_end < N && (sort_keys_[perm_[run_end]] >> 32) == (head_key >> 32))
        {
            ++run_end;
        }
        const size_t run_count = run_end - run_start; // range of draw commands with the same state


        // handle binding rt for the first pass...
        assert(head_pass_id < passes_.size() && "draw submitted without a declared pass");
        PassRecord& head_pass_record = passes_[head_pass_id];
        // check if we've already set it
        if (current_pass_id != head_pass_id)
        {
            // bind initial pass' rt
            bind_target(head_pass_record.desc_.rt_);
            current_pass_id = head_pass_id;
        }

        // handle clearing pass
        // if the pass was not cleared and our flags tell us to clear
        if (!head_pass_record.was_cleared_ &&
            (head_pass_record.desc_.clear_color_ || head_pass_record.desc_.clear_depth_))
        {
            glDisable(GL_SCISSOR_TEST); // leftover scissor from a prior pass must not clip the clear

            // enable depth and color write so that we can clear
            glDepthMask(GL_TRUE);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

            // set the clear color
            glClearColor(head_pass_record.desc_.clear_r_,
                         head_pass_record.desc_.clear_g_,
                         head_pass_record.desc_.clear_b_,
                         head_pass_record.desc_.clear_a_);

            // accumulate the opengl bit flags depending on our pass' flags
            GLbitfield bits = 0;
            if (head_pass_record.desc_.clear_color_)
            {
                bits |= GL_COLOR_BUFFER_BIT;
            }
            if (head_pass_record.desc_.clear_depth_)
            {
                bits |= GL_DEPTH_BUFFER_BIT;
            }

            // clear for whatever flags we set
            glClear(bits);

            // raw glDisable above messes with state tracking, so force reapply here
            has_applied_state_ = false;
        }
        head_pass_record.was_cleared_ = true;


        const PipelineState& cur_pipeline = states_[head_state_id];

        if (!has_applied_state_ || last_applied_state_ != cur_pipeline) // TODO: do we need this check?
        {
            apply_pipeline_state(cur_pipeline); // make api calls to change some type of gpu state
            last_applied_state_ = cur_pipeline;
            has_applied_state_ = true;
            ++frame_stats_.state_changes_;
        }

        // Allocate space for our draw commands (DrawElementsIndirectCommand)
        IndirectRingBuffer::Allocation alloc =
            indirect_ring_buffer_->allocate(static_cast<uint32_t>(run_count * sizeof(DrawElementsIndirectCommand)));

        // get ptr to draw command
        DrawElementsIndirectCommand* commands_ptr = static_cast<DrawElementsIndirectCommand*>(alloc.ptr_);

        // loop through this set of draw commands
        for (size_t i = 0; i < run_count; ++i)
        {
            // draw command packet for this draw
            const DrawPacket& packet = draws_[draw_indices_[perm_[run_start + i]]];

            // get mesh out of mesh pool by id
            const MeshSlice mesh = mesh_pool_->slice(packet.mesh_);

            // populate the draw commands allocation we made earlier
            commands_ptr[i] = DrawElementsIndirectCommand {
                .count_ = mesh.index_count_,
                .instance_count_ = packet.instance_count_,
                .first_index_ = mesh.first_index_,
                .base_vertex_ = static_cast<int32_t>(mesh.base_vertex_),
                .base_instance_ = packet.base_instance_,
            };
        }

        // indirect multi draw opengl call
        glMultiDrawElementsIndirect(GL_TRIANGLES,
                                    GL_UNSIGNED_INT,
                                    reinterpret_cast<const void*>(static_cast<uintptr_t>(
                                        alloc.byte_offset_)), // expects a void ptr; TODO: is there a better way to do
                                                              // this? Integer to pointer cast pessimizes optimization
                                                              // opportunities (clang-tidy performance-no-int-to-ptr)
                                    static_cast<GLsizei>(run_count),
                                    0);
        ++frame_stats_.draw_calls_;

        run_start = run_end;
    }

    // clear related state after it's been sent off to gpu
    sort_keys_.clear();
    draw_indices_.clear();
    draws_.clear();

    // ending time
    auto t1 = std::chrono::steady_clock::now();
    frame_stats_.cpu_flush_ms_ += std::chrono::duration<float, std::milli>(t1 - t0).count();
}

void Renderer::end_frame()
{
    // rotate to next frame's region/frame and reset it
    frame_ring_buffer_->next_frame();
    indirect_ring_buffer_->next_frame();

    // handle pass records
    for (PassRecord& record : passes_)
        record.was_cleared_ = false;
}

void Renderer::apply_pipeline_state(const PipelineState& state) const
{
    // TODO: look into seeing if its worth it to apply state per-field diffs rather always reapplying entire state

    glUseProgram(state.shader_handle_);

    for (size_t slot = 0; slot < state.texture_handles_.size(); slot++)
    {
        glBindTextureUnit(static_cast<uint32_t>(slot), state.texture_handles_[slot]);
    }

    if (state.enable_blend_)
        glEnable(GL_BLEND);
    else
        glDisable(GL_BLEND);

    glBlendEquation(blend_equation(state.blend_equation_));

    glBlendFunc(blend_factor(state.blend_src_factor_), blend_factor(state.blend_dst_factor_));

    if (state.enable_depth_test_)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);

    if (state.enable_depth_write_)
        glDepthMask(GL_TRUE);
    else
        glDepthMask(GL_FALSE);

    if (state.enable_cull_face_)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);

    if (state.cull_mode_ == drz::CullMode::Back)
        glCullFace(GL_BACK);
    else
        glCullFace(GL_FRONT);

    // TODO
    if (state.enable_stencil_test_)
        glEnable(GL_STENCIL_TEST);
    else
        glDisable(GL_STENCIL_TEST);

    if (state.enable_scissor_test_)
        glEnable(GL_SCISSOR_TEST);
    else
        glDisable(GL_SCISSOR_TEST);

    glScissor(state.scissor_x_, state.scissor_y_, state.scissor_width_, state.scissor_height_);
}

void Renderer::blit_to_screen(const RenderTarget& source)
{
    // point render target fb to copy to window fb
    glBindFramebuffer(GL_READ_FRAMEBUFFER, source.framebuffer_handle());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); // 0 is default framebuffer, so window

    // copy
    glBlitFramebuffer(0,
                      0,
                      source.width(),
                      source.height(), // read region
                      0,
                      0,
                      width_,
                      height_,             // write region
                      GL_COLOR_BUFFER_BIT, // copy only color TODO: depth?
                      GL_NEAREST);

    // state cleanup
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_, height_);
}

void Renderer::set_viewport(int width, int height)
{
    glViewport(0, 0, width, height);
    width_ = width;
    height_ = height;
}
} // namespace drz
