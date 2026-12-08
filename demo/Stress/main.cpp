#include "drz/core/Engine.hpp"
#include "drz/core/App.hpp"
#include "drz/gfx/Renderer.hpp"
#include "drz/gfx/Shader.hpp"
#include "drz/gfx/MeshPool.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_filesystem.h>
#include <glm/glm.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

static std::string res_path(const std::string& relative)
{
    const char* base = SDL_GetBasePath();
    return std::string(base) + "res/" + relative;
}

class StressApp : public drz::App
{
private:
    struct PerDraw
    {
        glm::vec2 offset_;
        float scale_;
        float pad_;
        glm::vec4 tint_;
    };
    static_assert(sizeof(PerDraw) == 32);
    static_assert(offsetof(PerDraw, tint_) == 16);

    static constexpr size_t quad_count = 5000;

    std::optional<drz::MeshPool> pool_;
    drz::MeshHandle quad_;
    std::vector<drz::Shader> shaders_;

    std::array<drz::PipelineStateId, 3> pipelines_ {};
    uint8_t pass_ = 0;

    // SoA per-quad data
    std::vector<glm::vec2> offsets_;
    std::vector<float> scales_;
    std::vector<glm::vec4> tints_;
    std::vector<uint32_t> shader_idx_;

public:
    void init(drz::Renderer& renderer) override
    {
        pool_.emplace(64, 64);

        constexpr float positions[] = {
            -0.5f,
            0.5f,
            0.0f,
            -0.5f,
            -0.5f,
            0.0f,
            0.5f,
            -0.5f,
            0.0f,
            0.5f,
            0.5f,
            0.0f,
        };
        constexpr float uvs[] = {
            0.0f,
            1.0f,
            0.0f,
            0.0f,
            1.0f,
            0.0f,
            1.0f,
            1.0f,
        };
        constexpr uint32_t indices[] = {0, 1, 2, 2, 3, 0};

        quad_ = pool_->upload({
            .positions_ = positions,
            .uvs_ = uvs,
            .indices_ = indices,
        });

        shaders_.reserve(3);
        shaders_.emplace_back(res_path("shaders/quad.vert"), res_path("shaders/solid.frag"));
        shaders_.emplace_back(res_path("shaders/quad.vert"), res_path("shaders/checker.frag"));
        shaders_.emplace_back(res_path("shaders/quad.vert"), res_path("shaders/pulse.frag"));

        // Deterministic scene rng so numbers compare across runs.
        std::mt19937 rng(0xC0FFEEu);
        std::uniform_real_distribution<float> pos(-0.95f, 0.95f);
        std::uniform_real_distribution<float> scl(0.015f, 0.05f);
        std::uniform_real_distribution<float> tint(0.2f, 1.0f);
        std::uniform_int_distribution<uint32_t> si(0, static_cast<uint32_t>(shaders_.size()) - 1);

        offsets_.reserve(quad_count);
        scales_.reserve(quad_count);
        tints_.reserve(quad_count);
        shader_idx_.reserve(quad_count);
        for (size_t i = 0; i < quad_count; ++i)
        {
            offsets_.push_back({pos(rng), pos(rng)});
            scales_.push_back(scl(rng));
            tints_.push_back({tint(rng), tint(rng), tint(rng), 1.0f});
            shader_idx_.push_back(si(rng));
        }

        for (size_t s = 0; s < shaders_.size(); ++s)
        {
            pipelines_[s] = renderer.register_state({.shader_handle_ = shaders_[s].handle()});
        }
        renderer.use_mesh_pool(*pool_);

        pass_ = renderer.declare_pass({
            .rt_ = nullptr, // default window backbuffer
            .clear_color_ = true,
            .clear_depth_ = false,
            .clear_r_ = 0.f,
            .clear_g_ = 0.f,
            .clear_b_ = 0.f,
            .clear_a_ = 1.f,
        });
    }

    void handle_event(const SDL_Event&) override {}
    void update(float, double) override {}

    void render(drz::Renderer& renderer) override
    {
        for (size_t i = 0; i < quad_count; ++i)
        {
            drz::PipelineStateId pid = pipelines_[shader_idx_[i]];

            const uint32_t index = renderer.push_draw_data(PerDraw {
                .offset_ = offsets_[i],
                .scale_ = scales_[i],
                .pad_ = 0.0f,
                .tint_ = tints_[i],
            });

            renderer.submit(drz::gen_sort_key(pass_, pid), {.mesh_ = quad_, .base_instance_ = index});
        }
    }
};

drz::App* create_app()
{
    return new StressApp();
}
