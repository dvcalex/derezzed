#include "drz/core/Engine.hpp"
#include "drz/core/App.hpp"
#include "drz/gfx/Renderer.hpp"
#include "drz/gfx/Shader.hpp"
#include "drz/gfx/MeshPool.hpp"

#include <SDL3/SDL.h>
#include <glm/glm.hpp>

#include <optional>
#include <string>

static std::string res_path(const std::string& relative)
{
    const char* base = SDL_GetBasePath();
    return std::string(base) + "res/" + relative;
}

class MatrixRain : public drz::App
{
public:
    void init(drz::Renderer& renderer) override
    {
        pool_.emplace(64, 64);

        constexpr float positions[] = {
            -1.0f,
            1.0f,
            0.0f,
            -1.0f,
            -1.0f,
            0.0f,
            1.0f,
            -1.0f,
            0.0f,
            1.0f,
            1.0f,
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

        shader_.emplace(res_path("shaders/matrix.vert"), res_path("shaders/matrix.frag"));

        pipeline_ = renderer.register_state({.shader_handle_ = shader_->handle()});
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

    void update(float, double elapsed) override
    {
        time_ = static_cast<float>(elapsed);
    }

    void render(drz::Renderer& renderer) override
    {
        auto [w, h] = engine_->framebuffer_size();
        shader_->set_uniform("u_time", time_);
        shader_->set_uniform("u_resolution", glm::vec2(static_cast<float>(w), static_cast<float>(h)));

        renderer.submit(drz::gen_sort_key(pass_, pipeline_), {.mesh_ = quad_});
    }

private:
    std::optional<drz::MeshPool> pool_;
    drz::MeshHandle quad_;
    std::optional<drz::Shader> shader_;
    float time_ = 0.0f;

    drz::PipelineStateId pipeline_ = 0;
    uint8_t pass_ = 0;
};

drz::App* create_app()
{
    return new MatrixRain();
}
