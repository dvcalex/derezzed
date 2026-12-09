#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace drz
{
using glm::mat4;
using glm::vec3;

// Assume right handed y-up coordinate system
class Camera
{
public:
    Camera() = default;
    inline Camera(vec3 pos, float yaw_deg, float pitch_deg) : pos_(pos), yaw_deg_(yaw_deg), pitch_deg_(pitch_deg) {}

    void set_position(const vec3& pos);
    void set_yaw(float yaw_deg);
    void set_pitch(float pitch_deg);

    // Rotate by mouse delta scaled degrees
    void rotate(float yaw_delta_deg, float pitch_delta_deg);

    // Move along camera's local axes
    void translate_local(float x, float y, float z);

    // Move along camera's world-aligned local axes
    void translate_local_world_aligned(float x, float y, float z);

    constexpr const vec3& position() const
    {
        return pos_;
    }
    constexpr float yaw() const
    {
        return yaw_deg_;
    }
    constexpr float pitch() const
    {
        return pitch_deg_;
    }
    constexpr float near() const
    {
        return near_;
    }
    constexpr float far() const
    {
        return far_;
    }


    // calculate forward vector from yaw/pitch
    vec3 forward() const;

    // calculate right vector from forward and world up
    vec3 right() const;

    vec3 up() const;

    // build view matrix by transforming world -> camera space
    mat4 view() const;

    // build projection matrix by transforming camera -> clip space
    mat4 proj(float aspect) const;

private:
    vec3 pos_;
    float yaw_deg_ = 0.0f;
    float pitch_deg_ = 0.0f;
    float fov_y_deg_ = 45.0f;
    float near_ = 0.1f;
    float far_ = 1000.0f;
};
} // namespace drz
