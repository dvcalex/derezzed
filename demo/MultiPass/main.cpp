#include "SDL3/SDL_events.h"
#include "drz/core/Engine.hpp"
#include "drz/core/App.hpp"
#include "drz/core/Camera.hpp"
#include "drz/gfx/Format.hpp"
#include "drz/gfx/Renderer.hpp"
#include "drz/gfx/Shader.hpp"
#include "drz/gfx/MeshPool.hpp"
#include "drz/gfx/ModelLoader.hpp"
#include "drz/gfx/Texture.hpp"
#include "drz/gfx/RenderTarget.hpp"
#include "drz/common/CameraController.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <glm/gtc/matrix_transform.hpp>

#include <array>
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

    struct BlurDraw
    {
        glm::vec2 texel_step_;
        glm::vec2 pad_;
    };

public:
    void init(drz::Renderer& renderer) override
    {
        auto [fb_width, fb_height] = engine_->framebuffer_size();

        rt_.emplace(fb_width, fb_height, true, true, drz::TextureFormat::Rgba16F);
        rt_blur_h_.emplace(fb_width, fb_height, true, false, drz::TextureFormat::Rgba16F);
        rt_blur_v_.emplace(fb_width, fb_height, true, false, drz::TextureFormat::Rgba16F);
        rt_coc_.emplace(fb_width, fb_height, true, false);
        rt_comp_.emplace(fb_width, fb_height, true, false, drz::TextureFormat::Rgba16F);

        engine_->set_mouse_grabbed(true);

        pool_.emplace(1000000, 3000000);

        const std::string path = res_path("coffee.glb");
        model_ = drz::model_loader::load_mesh_gltf(path, *pool_);
        if (!model_.is_valid())
        {
            throw std::runtime_error("model load failed");
        }

        // setup material system components
        shader_.emplace(res_path("shaders/lit_cube.vert"), res_path("shaders/lit_cube.frag"));
        shader_->set_uniform("u_column_spacing", column_spacing_);
        for (int row = -max_grid_radius_; row < initial_rows_ + max_grid_radius_; ++row)
        {
            mat4 transform = glm::translate(mat4(1.f), vec3(0.f, 2.f, -2.f - row * 8.f));
            transform = glm::rotate(transform, glm::radians(35.f * row), vec3(0.f, 0.f, 1.f));
            row_transforms_[row + max_grid_radius_] = glm::scale(transform, vec3(1.5f));
        }
        albedo_tex_.emplace(res_path("coffee_atlas.png"), drz::TextureFormat::Rgba8Srgb);
        shader_->set_texture_slot("u_albedo", 0);

        camera_.emplace(vec3(0.f, 4.5f, 12.f), 0.f, -26.f);
        camera_cont_.emplace(*camera_, *engine_, 0.005f, 0.05f);

        // Renderer registration
        pipeline_ = renderer.register_state({.shader_handle_ = shader_->handle(),
                                             .texture_handles_ = {albedo_tex_->handle()},
                                             .enable_depth_test_ = true,
                                             .enable_depth_write_ = true,
                                             .enable_cull_face_ = true});
        renderer.use_mesh_pool(*pool_);

        // ### fullscreen post process setup ###

        // fullscreen triangle
        constexpr float tri_pos[] = {
            -1.f,
            -1.f,
            0.f,
            3.f,
            -1.f,
            0.f,
            -1.f,
            3.f,
            0.f,
        };
        constexpr float tri_normals[] = {
            0.f,
            0.f,
            1.f,
            0.f,
            0.f,
            1.f,
            0.f,
            0.f,
            1.f,
        };
        constexpr float tri_uvs[] = {
            0.f,
            0.f,
            2.f,
            0.f,
            0.f,
            2.f,
        };
        constexpr uint32_t tri_indices[] = {0, 1, 2};

        fullscreen_quad_ = pool_->upload({
            .positions_ = tri_pos,
            .normals_ = tri_normals,
            .uvs_ = tri_uvs,
            .indices_ = tri_indices,
        });

        composite_shader_.emplace(res_path("shaders/fullscreen.vert"), res_path("shaders/composite.frag"));
        composite_shader_->set_texture_slot("u_scene", 0);
        composite_shader_->set_texture_slot("u_blur", 1);
        composite_shader_->set_texture_slot("u_coc", 2);

        composite_pipeline_ = renderer.register_state(
            {.shader_handle_ = composite_shader_->handle(),
             .texture_handles_ = {rt_->color_tex_handle(), rt_blur_v_->color_tex_handle(), rt_coc_->color_tex_handle()},
             .enable_depth_test_ = false,
             .enable_depth_write_ = false,
             .enable_cull_face_ = true});

        // ### CoC setup ###

        coc_shader_.emplace(res_path("shaders/fullscreen.vert"), res_path("shaders/coc.frag"));
        coc_shader_->set_texture_slot("u_depth", 0);

        coc_pipeline_ = renderer.register_state({.shader_handle_ = coc_shader_->handle(),
                                                 .texture_handles_ = {rt_->depth_tex_handle()},
                                                 .enable_depth_test_ = false,
                                                 .enable_depth_write_ = false,
                                                 .enable_cull_face_ = true});

        // ### blur setup ###

        blur_shader_.emplace(res_path("shaders/blur.vert"), res_path("shaders/blur.frag"));
        blur_shader_->set_texture_slot("u_rt", 0);

        blur_h_pipeline_ = renderer.register_state({.shader_handle_ = blur_shader_->handle(),
                                                    .texture_handles_ = {rt_->color_tex_handle()},
                                                    .enable_depth_test_ = false,
                                                    .enable_depth_write_ = false,
                                                    .enable_cull_face_ = true});

        blur_v_pipeline_ = renderer.register_state({.shader_handle_ = blur_shader_->handle(),
                                                    .texture_handles_ = {rt_blur_h_->color_tex_handle()},
                                                    .enable_depth_test_ = false,
                                                    .enable_depth_write_ = false,
                                                    .enable_cull_face_ = true});

        // ### tonemap setup ###

        tonemap_shader_.emplace(res_path("shaders/fullscreen.vert"), res_path("shaders/tonemap.frag"));
        tonemap_shader_->set_texture_slot("u_hdr", 0);

        tonemap_pipeline_ = renderer.register_state({.shader_handle_ = tonemap_shader_->handle(),
                                                     .texture_handles_ = {rt_comp_->color_tex_handle()},
                                                     .enable_depth_test_ = false,
                                                     .enable_depth_write_ = false,
                                                     .enable_cull_face_ = false});

        // ### declare passes ###
        pass_ = renderer.declare_pass({
            .rt_ = &*rt_,
            .clear_color_ = true,
            .clear_depth_ = true,
            .clear_r_ = 0.05f,
            .clear_g_ = 0.06f,
            .clear_b_ = 0.08f,
            .clear_a_ = 1.0f,
        });
        blur_h_pass_ = renderer.declare_pass({.rt_ = &*rt_blur_h_});
        blur_v_pass_ = renderer.declare_pass({.rt_ = &*rt_blur_v_});
        coc_pass_ = renderer.declare_pass({.rt_ = &*rt_coc_});
        composite_pass_ = renderer.declare_pass({.rt_ = &*rt_comp_});
        tonemap_pass_ = renderer.declare_pass({.rt_ = nullptr});
    }

    void handle_event(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
        {
            auto [w, h] = engine_->framebuffer_size();
            rt_->resize(w, h);
            rt_blur_h_->resize(w, h);
            rt_blur_v_->resize(w, h);
            rt_coc_->resize(w, h);
            rt_comp_->resize(w, h);
        }
    }

    void update(float dt_ms, double elapsed_ms) override
    {
        camera_cont_->update(dt_ms);
    }

    void debug_ui() override
    {
        ImVec2 origin = ImGui::GetMainViewport()->WorkPos;
        ImGui::SetNextWindowPos({origin.x, origin.y}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(320.f, 0.f), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("MultiPass"))
        {
            ImGui::SliderInt("Grid radius",
                             &grid_radius_,
                             0,
                             max_grid_radius_,
                             "%d",
                             ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
            ImGui::Checkbox("Instance models", &instance_models_);
            ImGui::Text("Models: %d", grid_width() * (initial_rows_ + 2 * grid_radius_));
            ImGui::Separator();
            ImGui::SliderFloat("Focus distance", &focus_distance_, camera_->near(), 100.f);
            ImGui::SliderFloat("Blur sample step multiplier", &blur_k_, 1.f, 5.f);
            ImGui::SliderFloat("Exposure Value", &exposure_value_, -4.f, 4.f);
        }

        ImGui::End();
    }

    void render(drz::Renderer& renderer) override
    {
        // ### scene pass ###
        shader_->set_uniform("u_view", camera_->view());
        auto [w, h] = engine_->framebuffer_size();
        shader_->set_uniform("u_proj", camera_->proj(static_cast<float>(w) / static_cast<float>(h)));
        shader_->set_uniform("u_camera_pos", camera_->position());
        shader_->set_uniform("u_light_pos", vec3(0.5f, 3.f, 2.f));
        shader_->set_uniform("u_light_color", vec3(1.f, 0.95f, 0.9f));

        const auto scene_key = drz::gen_sort_key(pass_, pipeline_);
        const int columns_per_packet = instance_models_ ? grid_width() : 1;
        for (int row = -grid_radius_; row < initial_rows_ + grid_radius_; ++row)
        {
            for (int column = -grid_radius_; column <= grid_radius_; column += columns_per_packet)
            {
                mat4 transform = row_transforms_[row + max_grid_radius_];
                transform[3].x += column * column_spacing_;
                const uint32_t slot = renderer.push_draw_data(PerDraw {.model_ = transform});
                for (const auto& prim : model_.mesh_primatives_)
                {
                    renderer.submit(scene_key,
                                    {.mesh_ = prim.mesh_handle_,
                                     .base_instance_ = slot,
                                     .instance_count_ = static_cast<uint32_t>(columns_per_packet)});
                }
            }
        }

        // ### blur passes ###

        const float w_f = static_cast<float>(w);
        const float h_f = static_cast<float>(h);

        const uint32_t blur_h_slot =
            renderer.push_draw_data(BlurDraw {.texel_step_ = vec2(1.f / w_f * blur_k_, 0.f), .pad_ = vec2(0.f)});

        renderer.submit(drz::gen_sort_key(blur_h_pass_, blur_h_pipeline_),
                        {.mesh_ = fullscreen_quad_, .base_instance_ = blur_h_slot});

        const uint32_t blur_v_slot =
            renderer.push_draw_data(BlurDraw {.texel_step_ = vec2(0.f, 1.f / h_f * blur_k_), .pad_ = vec2(0.f)});

        renderer.submit(drz::gen_sort_key(blur_v_pass_, blur_v_pipeline_),
                        {.mesh_ = fullscreen_quad_, .base_instance_ = blur_v_slot});

        // ### CoC pass ###

        coc_shader_->set_uniform("u_near", camera_->near());
        coc_shader_->set_uniform("u_far", camera_->far());
        coc_shader_->set_uniform("u_focus", focus_distance_);

        renderer.submit(drz::gen_sort_key(coc_pass_, coc_pipeline_), {.mesh_ = fullscreen_quad_});

        renderer.submit(drz::gen_sort_key(composite_pass_, composite_pipeline_), {.mesh_ = fullscreen_quad_});

        // ### tonemap pass ###

        tonemap_shader_->set_uniform("u_exposure", std::exp2(exposure_value_));

        renderer.submit(drz::gen_sort_key(tonemap_pass_, tonemap_pipeline_), {.mesh_ = fullscreen_quad_});
    }

private:
    std::optional<drz::Camera> camera_;
    std::optional<drz::FPSCameraController> camera_cont_;

    std::optional<drz::MeshPool> pool_;
    drz::model_loader::Model model_;
    static constexpr int initial_rows_ = 8;
    static constexpr int max_grid_radius_ = 256;
    std::array<mat4, initial_rows_ + 2 * max_grid_radius_> row_transforms_;
    static constexpr float column_spacing_ = 6.f;
    int grid_radius_ = 0;
    bool instance_models_ = true;

    int grid_width() const
    {
        return 2 * grid_radius_ + 1;
    }

    std::optional<drz::Shader> shader_;
    std::optional<drz::Texture> albedo_tex_;
    drz::PipelineStateId pipeline_ = 0;
    uint8_t pass_ = 0;

    drz::MeshHandle fullscreen_quad_;
    std::optional<drz::Shader> composite_shader_;
    std::optional<drz::RenderTarget> rt_;
    drz::PipelineStateId composite_pipeline_ = 0;
    uint8_t composite_pass_ = 0;

    std::optional<drz::RenderTarget> rt_blur_h_;
    std::optional<drz::RenderTarget> rt_blur_v_;
    std::optional<drz::Shader> blur_shader_;
    drz::PipelineStateId blur_h_pipeline_ = 0;
    drz::PipelineStateId blur_v_pipeline_ = 0;
    uint8_t blur_h_pass_ = 0;
    uint8_t blur_v_pass_ = 0;

    std::optional<drz::RenderTarget> rt_coc_;
    std::optional<drz::Shader> coc_shader_;
    drz::PipelineStateId coc_pipeline_ = 0;
    uint8_t coc_pass_ = 0;
    float focus_distance_ = 8.f;
    float blur_k_ = 1.f;

    std::optional<drz::RenderTarget> rt_comp_;
    std::optional<drz::Shader> tonemap_shader_;
    drz::PipelineStateId tonemap_pipeline_ = 0;
    uint8_t tonemap_pass_ = 0;
    float exposure_value_ = 0.f;
};

drz::App* create_app()
{
    return new MultiPass();
}
