#include "drz/gfx/Texture.hpp"
#include "drz/util/Logger.hpp"

#include <glad/gl.h>
#include <stb_image/stb_image.h>

#include <algorithm>
#include <cmath>
#include <cassert>

namespace drz
{

Texture::Texture(const std::string& path, TextureFormat format)
    : texture_handle_(0), width_(0), height_(0), channels_in_file_(0)
{
    unsigned char* data = stbi_load(path.c_str(), &width_, &height_, &channels_in_file_, 4);

    if (!data)
    {
        DRZ_LOGF("Failed to load texture: {}", path);
        return;
    }

    // create texture object
    glCreateTextures(GL_TEXTURE_2D, 1, &texture_handle_);

    // assign tex params
    glTextureParameteri(texture_handle_, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(texture_handle_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(texture_handle_, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(texture_handle_, GL_TEXTURE_WRAP_T, GL_REPEAT);

    int max_dimension = std::max(width_, height_);
    // how many times can the larger dimention half itself (log2)?
    // + 1 since we are counting mip level 0 towards the total count
    // mip levels = floor(log2(max)) + 1
    int mip_levels = static_cast<int>(std::floor(std::log2(static_cast<float>(max_dimension)))) + 1;

    // specify storage requirements and reserve space
    switch (format)
    {
    case TextureFormat::Rgba8UNorm:
        glTextureStorage2D(texture_handle_, mip_levels, GL_RGBA8, width_, height_);
        break;
    case TextureFormat::Rgba8Srgb:
        glTextureStorage2D(texture_handle_, mip_levels, GL_SRGB8_ALPHA8, width_, height_);
        break;
    default:
        assert(false && "unsupported TextureFormat for this Texture");
    }

    // copy data onto that reserved texture space
    glTextureSubImage2D(texture_handle_, 0, 0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateTextureMipmap(texture_handle_);

    stbi_image_free(data);
}

Texture::~Texture()
{
    if (texture_handle_)
        glDeleteTextures(1, &texture_handle_);
}

Texture::Texture(Texture&& other) noexcept
    : texture_handle_(other.texture_handle_), width_(other.width_), height_(other.height_),
      channels_in_file_(other.channels_in_file_)
{
    other.texture_handle_ = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept
{
    if (this != &other)
    {
        if (texture_handle_)
            glDeleteTextures(1, &texture_handle_);

        texture_handle_ = other.texture_handle_;
        width_ = other.width_;
        height_ = other.height_;
        channels_in_file_ = other.channels_in_file_;

        other.texture_handle_ = 0;
    }
    return *this;
}

} // namespace drz
