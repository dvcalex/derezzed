#pragma once

#include <cstdint>

namespace drz
{
enum class TextureFormat : uint8_t
{
    Rgba8UNorm, // 8-bit linear
    Rgba8Srgb,  // 8-bit, decoded to linear on sample (alpha-inclusive)
    Rgba16F,    // half float, linear
};
} // namespace drz
