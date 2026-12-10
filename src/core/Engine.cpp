#define SDL_MAIN_USE_CALLBACKS // must precede <SDL3/SDL_main.h>

#include "drz/core/Engine.hpp"

#include "drz/core/App.hpp"
#include "drz/util/Logger.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_main.h>

#include <imgui.h>
#include <backends/imgui_impl_opengl3.h>
#include <backends/imgui_impl_sdl3.h>

#include <memory>
#include <stdexcept>
#include <string>

extern drz::App* create_app(); // user provides impl

namespace drz
{
Engine::Engine(int initial_width, int initial_height, std::string_view title)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
    }

    // Let the renderer backend configure SDL attributes before window creation.
    Renderer::configure_window_attributes();

    std::string title_str(title);
    window_ = SDL_CreateWindow(title_str.c_str(), initial_width, initial_height, Renderer::window_flags());
    if (!window_)
    {
        throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
    }
    SDL_GetWindowSizeInPixels(window_, &width_, &height_); // just ask SDL for size after we init it

    // ### Init Renderer ###

    renderer_ = std::make_unique<Renderer>(window_);

    // ### Init App ###

    app_.reset(create_app());
    if (!app_)
    {
        throw std::runtime_error("create_app() returned nullptr");
    }

    app_->engine_ = this; // set app's engine ptr before initializing app
    app_->init(*renderer_);

    // ### Init ImGui ###

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigDpiScaleFonts = true;
    if (!ImGui_ImplSDL3_InitForOpenGL(window_, SDL_GL_GetCurrentContext()))
    {
        ImGui::DestroyContext();
        throw std::runtime_error("ImGui SDL3 initialization failed");
    }
    if (!ImGui_ImplOpenGL3_Init())
    {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("ImGui OpenGL initialization failed");
    }

    last_time_ms_ = SDL_GetTicks();
}

Engine::~Engine()
{
    app_.reset(); // Free GPU resources user app allocated

    // shutdown imgui
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    renderer_.reset();          // Free rendering context from renderer
    SDL_DestroyWindow(window_); // Kill window
    SDL_Quit();                 // Finally, kill SDL
}

void Engine::tick()
{
    renderer_->reset_frame_stats();

    uint64_t now_time_ms = SDL_GetTicks(); // returns current time in ms
    float dt_ms = now_time_ms - last_time_ms_;

    // update with app's update func
    app_->update(dt_ms, now_time_ms);

    // render with app's render func, pass in renderer for app to submit draw calls
    app_->render(*renderer_);

    // catch all for stuff that wasnt flushed
    renderer_->flush();

    // handle imgui
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    // populate imgui engine-level debug ui
    if (debug_ui_open_)
    {
        ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos({viewport->WorkPos.x + viewport->WorkSize.x - 12.f, viewport->WorkPos.y + 12.f},
                                ImGuiCond_FirstUseEver,
                                {1.f, 0.f});

        if (ImGui::Begin("Renderer stats"))
        {
            const auto& stats = renderer_->last_frame_stats();
            ImGui::Text("Submits: %u", stats.submits_);
            ImGui::Text("Draw calls: %u", stats.draw_calls_);
            ImGui::Text("SSBO binds: %u", stats.ssbo_binds_);
            ImGui::Text("State changes: %u", stats.state_changes_);
            ImGui::Text("CPU flush: %.2f ms", stats.cpu_flush_ms_);
        }
        ImGui::End();

        app_->debug_ui();
    }
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    // finally, rotate buffer
    renderer_->end_frame();

    uint64_t now_ms = SDL_GetTicks();
    if (now_ms - last_stats_log_ms_ >= 250)
    {
        const auto& s = renderer_->last_frame_stats();
        DRZ_LOGF("[stats] submits={} draws={} ssbo_binds={} state_changes={} cpu={:.2f}ms",
                 s.submits_,
                 s.draw_calls_,
                 s.ssbo_binds_,
                 s.state_changes_,
                 s.cpu_flush_ms_);
        DRZ_FLUSH_LOG();
        last_stats_log_ms_ = now_ms;
    }

    // clear "edge event" key arrays so that they only track state for this frame
    keys_pressed_.fill(false);
    keys_released_.fill(false);
    mouse_delta_ = {0.f, 0.f};

    SDL_GL_SwapWindow(window_);  // Swap render buffers
    last_time_ms_ = now_time_ms; // Set last time for next iteration
}

SDL_AppResult Engine::handle_event(const SDL_Event& event)
{
    ImGui_ImplSDL3_ProcessEvent(&event);
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == SDL_SCANCODE_TAB)
    {
        debug_ui_open_ = !debug_ui_open_;
        set_mouse_grabbed(mouse_grab_requested_);
        keys_down_.fill(false);
        keys_pressed_.fill(false);
        keys_released_.fill(false);
        mouse_delta_ = {};
        return SDL_APP_CONTINUE;
    }
    if (debug_ui_open_ &&
        ((event.type >= SDL_EVENT_KEY_DOWN && event.type <= SDL_EVENT_TEXT_INPUT) ||
         (event.type >= SDL_EVENT_MOUSE_MOTION && event.type <= SDL_EVENT_MOUSE_WHEEL)))
        return SDL_APP_CONTINUE;

    // Handle all engine-level events
    switch (event.type)
    {
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    {
        int w = 0;
        int h = 0;
        SDL_GetWindowSizeInPixels(window_, &w, &h);
        renderer_->set_viewport(w, h); // update viewport to match new window size
        width_ = w;
        height_ = h;
        break;
    }
    case SDL_EVENT_KEY_DOWN:
    {
        auto scancode = event.key.scancode;
        if (!keys_down_[scancode])
            keys_pressed_[scancode] = true;
        keys_down_[scancode] = true;
        break;
    }
    case SDL_EVENT_KEY_UP:
    {
        auto scancode = event.key.scancode;
        if (keys_down_[scancode])
            keys_released_[scancode] = true;
        keys_down_[scancode] = false;
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
    {
        mouse_delta_.first += event.motion.xrel;
        mouse_delta_.second += event.motion.yrel;
        mouse_pos_.first = event.motion.x;
        mouse_pos_.second = event.motion.y;
        break;
    }
    default:
        break;
    }

    // Forward to user App if they want to handle more stuff
    app_->handle_event(event);

    // Handle SDL app quit event (do this at the end so that events reach Engine and App)
    if (event.type == SDL_EVENT_QUIT)
    {
        return SDL_APP_SUCCESS;
    }
    // Also do custom event quit and report to SDL
    if (quit_requested_)
    {
        return SDL_APP_SUCCESS;
    }
    return SDL_APP_CONTINUE;
}

void Engine::set_title(std::string_view title)
{
    SDL_SetWindowTitle(window_, std::string(title).c_str());
}

std::pair<int, int> Engine::framebuffer_size() const
{
    return {width_, height_};
}

void Engine::request_quit()
{
    quit_requested_ = true;
}

bool Engine::key_down(SDL_Scancode scancode) const
{
    return keys_down_[scancode];
}

bool Engine::key_pressed(SDL_Scancode scancode) const
{
    return keys_pressed_[scancode];
}

bool Engine::key_released(SDL_Scancode scancode) const
{
    return keys_released_[scancode];
}

std::pair<float, float> Engine::mouse_delta() const
{
    return mouse_delta_;
}

std::pair<float, float> Engine::mouse_position() const
{
    return mouse_pos_;
}

void Engine::set_mouse_grabbed(bool mouse_grabbed)
{
    mouse_grab_requested_ = mouse_grabbed;
    SDL_SetWindowRelativeMouseMode(window_, mouse_grabbed && !debug_ui_open_);
}

/*
static constexpr const char* sdl_event_type_to_string(Uint32 type) noexcept {
    switch (type) {
    case SDL_EVENT_QUIT:
        return "SDL_EVENT_QUIT";
    case SDL_EVENT_WINDOW_SHOWN:
        return "SDL_EVENT_WINDOW_SHOWN";
    case SDL_EVENT_WINDOW_HIDDEN:
        return "SDL_EVENT_WINDOW_HIDDEN";
    case SDL_EVENT_KEY_DOWN:
        return "SDL_EVENT_KEY_DOWN";
    case SDL_EVENT_KEY_UP:
        return "SDL_EVENT_KEY_UP";
    case SDL_EVENT_MOUSE_MOTION:
        return "SDL_EVENT_MOUSE_MOTION";
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        return "SDL_EVENT_MOUSE_BUTTON_DOWN";
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return "SDL_EVENT_MOUSE_BUTTON_UP";
    case SDL_EVENT_MOUSE_WHEEL:
        return "SDL_EVENT_MOUSE_WHEEL";
    default:
        return "UNKNOWN_EVENT";
    }
}
*/

static constexpr const char* sdl_app_result_to_string(SDL_AppResult result) noexcept
{
    switch (result)
    {
    case SDL_APP_CONTINUE:
        return "SDL_APP_CONTINUE";
    case SDL_APP_SUCCESS:
        return "SDL_APP_SUCCESS";
    case SDL_APP_FAILURE:
        return "SDL_APP_FAILURE";
    default:
        return "UNKNOWN_SDL_APP_RESULT";
    }
}

} // namespace drz

// SDL3 callbacks need to be in global scope.
// wrap with extern "C" so that C++ compiler doesnt mangle function names at link time and SDL can find them.
extern "C"
{

    SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[])
    {
        try
        {
            // make engine and pass to global SDL appstate
            *appstate = new drz::Engine(1280, 720, "Derezzed");
            return SDL_APP_CONTINUE;
        }
        catch (const std::exception& e)
        {
            SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", e.what());
            return SDL_APP_FAILURE;
        }
    }

    SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event)
    {
        // Get engine and return back whatever it returns after handling events
        return static_cast<drz::Engine*>(appstate)->handle_event(*event);
    }

    SDL_AppResult SDL_AppIterate(void* appstate)
    {
        static_cast<drz::Engine*>(appstate)->tick(); // tick once
        return SDL_APP_CONTINUE;
    }

    void SDL_AppQuit(void* appstate, SDL_AppResult result)
    {
        SDL_Log("Quitting SDL App with result: %s", drz::sdl_app_result_to_string(result));
        delete static_cast<drz::Engine*>(appstate); // cleanup engine
    }
}
