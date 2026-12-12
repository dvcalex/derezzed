#include "drz/gfx/RenderTarget.hpp"
#include "drz/gfx/Format.hpp"
#include "drz/util/Logger.hpp"
#include "glad/gl.h"

#include <cassert>

namespace drz
{
RenderTarget::RenderTarget(int width, int height, bool color, bool depth, TextureFormat texture_format)
    : width_(width), height_(height), texture_format_(texture_format)
{
    assert(width > 0 && height > 0);

    // set up framebuffer object
    glCreateFramebuffers(1, &fbo_handle_);

    // handle and attach color to fbo
    if (color)
    {
        // create texture object
        glCreateTextures(GL_TEXTURE_2D, 1, &color_tex_handle_);

        // assign tex params
        glTextureParameteri(color_tex_handle_, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(color_tex_handle_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(color_tex_handle_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(color_tex_handle_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        // specify storage requirements and reserve space
        // handle color tex
        glBindTexture(GL_TEXTURE_2D, color_tex_handle_);
        switch (texture_format_)
        {
        case TextureFormat::Rgba8UNorm:
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            break;
        case TextureFormat::Rgba16F:
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
            break;
        default:
            assert(false && "unsupported TextureFormat for this RenderTarget");
        }
        // attach to fbo
        glNamedFramebufferTexture(fbo_handle_, GL_COLOR_ATTACHMENT0, color_tex_handle_, 0);
    }
    else
    {
        // unset defaults since no color attachment
        glNamedFramebufferDrawBuffer(fbo_handle_, GL_NONE);
        glNamedFramebufferReadBuffer(fbo_handle_, GL_NONE);
    }

    // handle and attach depth to fbo
    if (depth)
    {
        // gen and bind texture slot
        glCreateTextures(GL_TEXTURE_2D, 1, &depth_tex_handle_);

        // set texture params
        glTextureParameteri(depth_tex_handle_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(depth_tex_handle_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTextureParameteri(depth_tex_handle_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(depth_tex_handle_, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTextureParameteri(depth_tex_handle_, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);

        // specify storage requirements and reserve space
        glBindTexture(GL_TEXTURE_2D, depth_tex_handle_);
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);

        // attatch to fbo
        glNamedFramebufferTexture(fbo_handle_, GL_DEPTH_ATTACHMENT, depth_tex_handle_, 0);
    }

    GLenum status = glCheckNamedFramebufferStatus(fbo_handle_, GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
        DRZ_LOGF("Framebuffer incomplete with status {}", static_cast<uint32_t>(status));
}

RenderTarget::~RenderTarget()
{
    glDeleteFramebuffers(1, &fbo_handle_);
    glDeleteTextures(1, &color_tex_handle_);
    glDeleteTextures(1, &depth_tex_handle_);
}

RenderTarget::RenderTarget(RenderTarget&& other) noexcept
    : fbo_handle_(other.fbo_handle_), color_tex_handle_(other.color_tex_handle_),
      depth_tex_handle_(other.depth_tex_handle_), texture_format_(other.texture_format_), width_(other.width_),
      height_(other.height_)
{
    other.fbo_handle_ = 0;
    other.color_tex_handle_ = 0;
    other.depth_tex_handle_ = 0;
    other.texture_format_ = TextureFormat::Rgba8UNorm;
}

RenderTarget& RenderTarget::operator=(RenderTarget&& other) noexcept
{
    if (this != &other)
    {
        if (fbo_handle_)
            glDeleteFramebuffers(1, &fbo_handle_);
        if (color_tex_handle_)
            glDeleteTextures(1, &color_tex_handle_);
        if (depth_tex_handle_)
            glDeleteTextures(1, &depth_tex_handle_);

        fbo_handle_ = other.fbo_handle_;
        color_tex_handle_ = other.color_tex_handle_;
        depth_tex_handle_ = other.depth_tex_handle_;
        texture_format_ = other.texture_format_;
        width_ = other.width_;
        height_ = other.height_;

        other.fbo_handle_ = 0;
        other.color_tex_handle_ = 0;
        other.depth_tex_handle_ = 0;
        other.texture_format_ = TextureFormat::Rgba8UNorm;
    }
    return *this;
}

void RenderTarget::resize(int width, int height)
{
    if (width == width_ && height == height_)
        return;

    assert(width > 0 && height > 0); // make sure no UB

    // handle color tex
    if (color_tex_handle_ != 0)
    {
        // adjust in-place without changing the handles or anything
        // handle color tex
        glBindTexture(GL_TEXTURE_2D, color_tex_handle_);
        switch (texture_format_)
        {
        case TextureFormat::Rgba8UNorm:
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            break;
        case TextureFormat::Rgba16F:
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
            break;
        default:
            assert(false && "unsupported TextureFormat for this RenderTarget");
        }
    }

    // handle depth tex
    if (depth_tex_handle_ != 0)
    {
        glBindTexture(GL_TEXTURE_2D, depth_tex_handle_);
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    }

    width_ = width;
    height_ = height;
}
} // namespace drz
