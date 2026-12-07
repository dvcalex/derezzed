#include "drz/core/Engine.hpp"
#include "drz/core/App.hpp"
#include "drz/gfx/Renderer.hpp"
#include "drz/gfx/Shader.hpp"
#include "drz/gfx/MeshPool.hpp"
#include "drz/gfx/Texture.hpp"

#include <SDL3/SDL.h>

#include <optional>
#include <string>

static std::string res_path(const std::string& relative)
{
    const char* base = SDL_GetBasePath();
    return std::string(base) + "res/" + relative;
}

class HelloApp : public drz::App
{
public:
    void init(drz::Renderer& renderer) override
    {
        pool_.emplace(64, 64);

        constexpr float positions[] = {0.5f, 0.5f, 0.0f, 0.5f, -0.5f, 0.0f, -0.5f, -0.5f, 0.0f, -0.5f, 0.5f, 0.0f};
        constexpr float uvs[] = {1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
        constexpr uint32_t indices[] = {0, 1, 2, 2, 3, 0};

        triangle_ = pool_->upload({
            .positions_ = positions,
            .uvs_ = uvs,
            .indices_ = indices,
        });

        shader_.emplace(res_path("shaders/hello.vert"), res_path("shaders/hello.frag"));
        albedo_tex_.emplace(res_path("cereal.png"));

        uint32_t albedo_slot = 0;
        shader_->set_texture_slot("u_albedo", albedo_slot);
        albedo_tex_->bind(albedo_slot);

        pipeline_ = renderer.register_state({.shader_ = shader_->handle()});
        renderer.use_mesh_pool(*pool_);
    }

    void handle_event(const SDL_Event&) override {}
    void update(float, double) override {}

    void render(drz::Renderer& renderer) override
    {
        renderer.clear(0.1f, 0.1f, 0.1f, 1.0f);
        renderer.submit(drz::gen_sort_key(0, pipeline_), {.state_id_ = pipeline_, .mesh_ = triangle_});
    }

private:
    std::optional<drz::MeshPool> pool_;
    drz::MeshHandle triangle_;
    std::optional<drz::Shader> shader_;
    std::optional<drz::Texture> albedo_tex_;

    drz::PipelineStateId pipeline_ = 0;
};

drz::App* create_app()
{
    return new HelloApp();
}
