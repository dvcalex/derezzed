#include "drz/core/Camera.hpp"
#include "drz/util/MathUtils.hpp"
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace drz
{
using drz::math::deg_to_rad;
using std::cos;
using std::sin;

void Camera::set_position(const vec3& pos)
{
    pos_ = pos;
}

void Camera::set_yaw(float yaw_deg)
{
    yaw_deg_ = std::fmod(yaw_deg, 360.f);
}

void Camera::set_pitch(float pitch_deg)
{
    pitch_deg_ = std::clamp(pitch_deg, -89.0f, 89.0f);
}

void Camera::rotate(float yaw_delta_deg, float pitch_delta_deg)
{
    set_yaw(yaw_deg_ + yaw_delta_deg);
    set_pitch(pitch_deg_ + pitch_delta_deg);
}

void Camera::translate_local(float x, float y, float z)
{
    pos_ += forward() * z + right() * x + up() * y;
}

void Camera::translate_local_world_aligned(float x, float y, float z)
{
    vec3 r = right();
    // right vector rotated 90deg about y-axis points towards the forward vector in the xz plane
    vec3 xz_proj_f {r.z, 0.f, -r.x};
    pos_ += xz_proj_f * z + r * x + vec3(0.f, 1.f, 0.f) * y; // ignore xz components so y moves along world y axis
}

vec3 Camera::forward() const
{
    float yaw_rad = yaw_deg_ * deg_to_rad<float>;
    float pitch_rad = pitch_deg_ * deg_to_rad<float>;
    return vec3(sin(yaw_rad) * cos(pitch_rad), sin(pitch_rad), -cos(yaw_rad) * cos(pitch_rad));
}

vec3 Camera::up() const
{
    return glm::cross(this->right(), this->forward());
}

vec3 Camera::right() const
{
    float yaw_rad = yaw_deg_ * deg_to_rad<float>;
    return vec3(cos(yaw_rad), 0.f, sin(yaw_rad));
}

mat4 Camera::view() const
{
    return glm::lookAt(pos_, pos_ + forward(), vec3(0.f, 1.f, 0.f));
}

mat4 Camera::proj(float aspect) const
{
    return glm::perspective(fov_y_deg_ * deg_to_rad<float>, aspect, near_, far_);
}
} // namespace drz
