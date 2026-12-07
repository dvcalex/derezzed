#pragma once

#include <string>
#include <cstdint>

namespace drz
{

class Texture
{
public:
    explicit Texture(const std::string& path);
    ~Texture();

    // no copy
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // moveable
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    void bind(uint32_t texture_slot = 0) const;

    int getWidth() const
    {
        return width_;
    }
    int getHeight() const
    {
        return height_;
    }

private:
    uint32_t texture_handle_;
    int width_, height_;
    int channels_in_file_; // pixel channels
};

} // namespace drz
