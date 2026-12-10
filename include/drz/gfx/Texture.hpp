#pragma once

#include "drz/gfx/Format.hpp"

#include <string>
#include <cstdint>

namespace drz
{
class Texture
{
public:
    explicit Texture(const std::string& path, TextureFormat format = TextureFormat::Rgba8UNorm);
    ~Texture();

    // no copy
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // moveable
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    uint32_t handle() const
    {
        return texture_handle_;
    }

    int width() const
    {
        return width_;
    }
    int height() const
    {
        return height_;
    }

private:
    uint32_t texture_handle_;
    int width_, height_;
    int channels_in_file_; // pixel channels
};

} // namespace drz
