#include "drz/common/CameraController.hpp"

namespace drz
{

void FPSCameraController::update(float dt_ms)
{
    vec3 move_input {0.f};
    if (engine_.key_down(SDL_SCANCODE_W))
        move_input.z += dt_ms * move_speed_;
    if (engine_.key_down(SDL_SCANCODE_S))
        move_input.z -= dt_ms * move_speed_;
    if (engine_.key_down(SDL_SCANCODE_A))
        move_input.x -= dt_ms * move_speed_;
    if (engine_.key_down(SDL_SCANCODE_D))
        move_input.x += dt_ms * move_speed_;
    if (engine_.key_down(SDL_SCANCODE_Q))
        move_input.y -= dt_ms * move_speed_;
    if (engine_.key_down(SDL_SCANCODE_E))
        move_input.y += dt_ms * move_speed_;
    camera_.translate_local(move_input.x, move_input.y, move_input.z);

    auto [x, y] = engine_.mouse_delta();
    camera_.rotate(x * rotate_speed_, -y * rotate_speed_);
}
} // namespace drz
