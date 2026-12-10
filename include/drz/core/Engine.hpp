#pragma once

#include "drz/gfx/Renderer.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_scancode.h>

#include <string_view>
#include <memory>
#include <array>

namespace drz
{

class App;

class Engine
{
public:
    Engine(int width, int height, std::string_view title);
    ~Engine();

    // Handles ticking the engine forward one time
    void tick();

    SDL_AppResult handle_event(const SDL_Event& event);

    void set_title(std::string_view title);

    std::pair<int, int> framebuffer_size() const;

    void request_quit();

    // ### input API ###

    // Check the most recent key down state
    bool key_down(SDL_Scancode scancode) const;
    // Check if a key was pressed this frame
    bool key_pressed(SDL_Scancode scancode) const;
    // Check if a key was released this frame
    bool key_released(SDL_Scancode scancode) const;
    // Sum of motion since last frame
    std::pair<float, float> mouse_delta() const;
    std::pair<float, float> mouse_position() const;
    void set_mouse_grabbed(bool mouse_grabbed);

private:
    SDL_Window* window_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    uint64_t last_stats_log_ms_ = 0;
    uint64_t last_time_ms_ = 0;
    bool debug_ui_open_ = false;
    bool mouse_grab_requested_ = false;
    bool quit_requested_ = false;

    // input handling
    std::array<bool, SDL_SCANCODE_COUNT> keys_down_ {false};
    std::array<bool, SDL_SCANCODE_COUNT> keys_pressed_ {false};
    std::array<bool, SDL_SCANCODE_COUNT> keys_released_ {false};
    std::pair<float, float> mouse_pos_ {0.f, 0.f};
    std::pair<float, float> mouse_delta_ {0.f, 0.f};

    std::unique_ptr<App> app_;
    std::unique_ptr<Renderer> renderer_;
};

} // namespace drz
