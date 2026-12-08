#include "SDL3/SDL_events.h"
#include "drz/core/Engine.hpp"
#include "drz/core/App.hpp"
#include "drz/core/Camera.hpp"
#include "drz/gfx/Renderer.hpp"
#include "drz/gfx/Shader.hpp"
#include "drz/gfx/MeshPool.hpp"
#include "drz/gfx/ModelLoader.hpp"
#include "drz/gfx/Texture.hpp"
#include "drz/gfx/RenderTarget.hpp"
#include "drz/common/CameraController.hpp"

#include <SDL3/SDL.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <optional>
#include <string>

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

static std::string res_path(const std::string& relative)
{
    const char* base = SDL_GetBasePath();
    return std::string(base) + "res/" + relative;
}

class MultiPass : public drz::App
{
    struct PerDraw
    {
        mat4 model_;
    };

public:
    void init(drz::Renderer& renderer) override
    {
        auto [fb_width, fb_height] = engine_->framebuffer_size();

        rt_.emplace(fb_width, fb_height, true);

        engine_->set_mouse_grabbed(true);

        pool_.emplace(200000, 600000);

        const std::string path = res_path("cube.glb");
        mesh_ = drz::model_loader::load_mesh_gltf(path, *pool_);
        if (mesh_.id_ == 0)
        {
            throw std::runtime_error("mesh load failed");
        }

        // setup material system components
        shader_.emplace(res_path("shaders/lit_cube.vert"), res_path("shaders/lit_cube.frag"));
        albedo_tex_.emplace(res_path("cereal.png"));
        shader_->set_texture_slot("u_albedo", 0);

        camera_.emplace(vec3(0.f, 2.f, 13.f), 0.f, -15.f); // setup camera
        camera_cont_.emplace(*camera_, *engine_, 0.04f, 0.15f);

        // Renderer registration
        pipeline_ = renderer.register_state({.shader_handle_ = shader_->handle(),
                                             .texture_handles_ = {albedo_tex_->handle()},
                                             .enable_depth_test_ = true,
                                             .enable_depth_write_ = true,
                                             .enable_cull_face_ = true});
        renderer.use_mesh_pool(*pool_);

        pass_ = renderer.declare_pass({
            .rt_ = &*rt_,
            .clear_color_ = true,
            .clear_depth_ = true,
            .clear_r_ = 0.05f,
            .clear_g_ = 0.06f,
            .clear_b_ = 0.08f,
            .clear_a_ = 1.0f,
        });
    }

    void handle_event(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_WINDOW_RESIZED)
        {
            auto [w, h] = engine_->framebuffer_size();
            rt_->resize(w, h);
        }
    }

    void update(float dt_ms, double elapsed_ms) override
    {
        camera_cont_->update(dt_ms);
    }

    void render(drz::Renderer& renderer) override
    {
        // copy last frame's contents to screen
        renderer.blit_to_screen(*rt_);

        auto [w, h] = engine_->framebuffer_size();
        shader_->set_uniform("u_view", camera_->view());
        shader_->set_uniform("u_proj", camera_->proj(static_cast<float>(w) / static_cast<float>(h)));
        shader_->set_uniform("u_camera_pos", camera_->position());
        shader_->set_uniform("u_light_pos", vec3(2.f, 3.f, 2.f));
        shader_->set_uniform("u_light_color", vec3(1.f, 0.95f, 0.9f));

        const uint32_t base_instance_index = renderer.push_draw_data(PerDraw {.model_ = mat4(1.f)});
        renderer.submit(drz::gen_sort_key(pass_, pipeline_), {.mesh_ = mesh_, .base_instance_ = base_instance_index});
    }

private:
    std::optional<drz::MeshPool> pool_;
    drz::MeshHandle mesh_;
    std::optional<drz::Shader> shader_;
    std::optional<drz::Texture> albedo_tex_;

    drz::PipelineStateId pipeline_ = 0;
    uint8_t pass_ = 0;

    std::optional<drz::RenderTarget> rt_;

    std::optional<drz::Camera> camera_;
    std::optional<drz::FPSCameraController> camera_cont_;
};

drz::App* create_app()
{
    return new MultiPass();
}
