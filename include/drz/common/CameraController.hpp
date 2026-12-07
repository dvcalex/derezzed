#pragma once

#include "drz/core/Camera.hpp"
#include "drz/core/Engine.hpp"

namespace drz
{
class CameraController
{
public:
    virtual ~CameraController() = default;
    CameraController(Camera& camera, Engine& engine) : camera_(camera), engine_(engine) {}
    virtual void update(float dt_ms) = 0;

protected:
    // non-owning refs
    Camera& camera_;
    Engine& engine_;
};

class FPSCameraController : public CameraController
{
public:
    FPSCameraController(Camera& camera, Engine& engine, float move_speed, float rotate_speed)
        : CameraController(camera, engine), move_speed_(move_speed), rotate_speed_(rotate_speed)
    {
    }

    void update(float dt_ms) override;

private:
    float move_speed_ = 0;
    float rotate_speed_ = 0;
};
} // namespace drz
