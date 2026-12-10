#include "drz/common/CameraController.hpp"

namespace drz
{

void FPSCameraController::update(float dt_ms)
{
    constexpr float boost_multiplier = 5.f;

    const bool boost = engine_.key_down(SDL_SCANCODE_LSHIFT) || engine_.key_down(SDL_SCANCODE_RSHIFT);

    float step = dt_ms * move_speed_;
    if (boost)
    {
        step *= boost_multiplier;
    }

    vec3 move_input {0.f};
    if (engine_.key_down(SDL_SCANCODE_W))
        move_input.z += step;
    if (engine_.key_down(SDL_SCANCODE_S))
        move_input.z -= step;
    if (engine_.key_down(SDL_SCANCODE_A))
        move_input.x -= step;
    if (engine_.key_down(SDL_SCANCODE_D))
        move_input.x += step;
    if (engine_.key_down(SDL_SCANCODE_Q))
        move_input.y -= step;
    if (engine_.key_down(SDL_SCANCODE_E))
        move_input.y += step;
    camera_.translate_local(move_input.x, move_input.y, move_input.z);

    auto [x, y] = engine_.mouse_delta();
    camera_.rotate(x * rotate_speed_, -y * rotate_speed_);
}
} // namespace drz
