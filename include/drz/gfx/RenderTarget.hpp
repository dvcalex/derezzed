#pragma once

#include "drz/gfx/Format.hpp"

#include <cstdint>

namespace drz
{
class RenderTarget
{
public:
    RenderTarget(
        int width, int height, bool color, bool depth, TextureFormat texture_format = TextureFormat::Rgba8UNorm);
    ~RenderTarget();

    // no copy
    RenderTarget(const RenderTarget&) = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    // moveable
    RenderTarget(RenderTarget&& other) noexcept;
    RenderTarget& operator=(RenderTarget&& other) noexcept;

    void resize(int width, int height);

    constexpr uint32_t framebuffer_handle() const
    {
        return fbo_handle_;
    }
    constexpr uint32_t color_tex_handle() const
    {
        return color_tex_handle_;
    }
    constexpr uint32_t depth_tex_handle() const
    {
        return depth_tex_handle_;
    }
    constexpr int width() const
    {
        return width_;
    }
    constexpr int height() const
    {
        return height_;
    }

private:
    uint32_t fbo_handle_ = 0;       // frame buffer object handle
    uint32_t color_tex_handle_ = 0; // color texture handle
    uint32_t depth_tex_handle_ = 0; // depth texture handle
    TextureFormat texture_format_ = TextureFormat::Rgba8UNorm;
    int width_, height_;
};
} // namespace drz
