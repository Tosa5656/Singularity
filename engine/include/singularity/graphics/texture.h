#pragma once

#include <singularitylib_export.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Singularity
{
    enum class TextureType
    {
        e2D,
        eCube,
        e3D,
        e2DArray
    };

    enum class TextureFormat
    {
        eR8Unorm,
        eR8G8B8A8Unorm,
        eR8G8B8A8Srgb,
        eR16G16B16A16Sfloat
    };

    enum class TextureUsage : uint32_t
    {
        eSampled = 1u << 0,
        eRenderTarget = 1u << 1,
        eStorage = 1u << 2,
        eTransferSource = 1u << 3,
        eTransferDestination = 1u << 4
    };

    constexpr TextureUsage operator|(TextureUsage left, TextureUsage right) noexcept
    {
        return static_cast<TextureUsage>(
            static_cast<uint32_t>(left) | static_cast<uint32_t>(right));
    }

    constexpr TextureUsage operator&(TextureUsage left, TextureUsage right) noexcept
    {
        return static_cast<TextureUsage>(
            static_cast<uint32_t>(left) & static_cast<uint32_t>(right));
    }

    constexpr TextureUsage& operator|=(TextureUsage& left, TextureUsage right) noexcept
    {
        left = left | right;
        return left;
    }

    constexpr bool HasTextureUsage(TextureUsage value, TextureUsage flag) noexcept
    {
        return (value & flag) == flag;
    }

    enum class TextureFilter
    {
        eNearest,
        eLinear
    };

    enum class TextureMipmapMode
    {
        eNearest,
        eLinear
    };

    enum class TextureWrap
    {
        eRepeat,
        eMirroredRepeat,
        eClampToEdge,
        eClampToBorder
    };

    enum class TextureCompareOp
    {
        eNone,
        eLess,
        eLessOrEqual,
        eGreater,
        eGreaterOrEqual,
        eEqual,
        eNotEqual,
        eAlways,
        eNever
    };

    struct SINGULARITY_EXPORT TextureSubresource
    {
        uint32_t mipLevel = 0;
        uint32_t arrayLayer = 0;

        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t depth = 1;

        const void* pixels = nullptr;
        size_t size = 0;
        uint32_t rowPitch = 0;
    };

    struct SINGULARITY_EXPORT TextureData
    {
        std::vector<std::byte> pixels;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t channels = 0;
        uint32_t rowPitch = 0;
    };

    struct SINGULARITY_EXPORT TextureCreateInfo
    {
        TextureType type = TextureType::e2D;
        TextureFormat format = TextureFormat::eR8G8B8A8Srgb;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t depth = 1;
        uint32_t arrayLayers = 1;
        uint32_t mipLevels = 1;
        TextureUsage usage = TextureUsage::eSampled;
        std::vector<TextureSubresource> subresources;
        bool generateMipmaps = false;
        std::string debugName;

        [[nodiscard]] static TextureCreateInfo FromData(
            const TextureData& data,
            TextureFormat format = TextureFormat::eR8G8B8A8Srgb,
            bool generateMipmaps = true);
    };

    struct SINGULARITY_EXPORT SamplerCreateInfo
    {
        TextureFilter minFilter = TextureFilter::eLinear;
        TextureFilter magFilter = TextureFilter::eLinear;
        TextureMipmapMode mipmapMode = TextureMipmapMode::eLinear;
        TextureWrap wrapU = TextureWrap::eRepeat;
        TextureWrap wrapV = TextureWrap::eRepeat;
        TextureWrap wrapW = TextureWrap::eRepeat;
        float minLod = 0.0f;
        float maxLod = 1000.0f;
        float maxAnisotropy = 1.0f;
        TextureCompareOp compareOp = TextureCompareOp::eNone;
    };

    [[nodiscard]] SINGULARITY_EXPORT uint32_t GetTextureFormatChannelCount(TextureFormat format) noexcept;
    [[nodiscard]] SINGULARITY_EXPORT uint32_t GetTextureFormatBytesPerPixel(TextureFormat format) noexcept;
    [[nodiscard]] SINGULARITY_EXPORT uint32_t CalculateMipLevelCount(
        uint32_t width,
        uint32_t height,
        uint32_t depth = 1) noexcept;

    [[nodiscard]] inline TextureData CreateWhiteTextureData()
    {
        TextureData data;
        data.width = 1;
        data.height = 1;
        data.channels = 4;
        data.rowPitch = 4;
        data.pixels.assign(4, std::byte{0xFF});
        return data;
    }

    SINGULARITY_EXPORT void ValidateTextureCreateInfo(const TextureCreateInfo& createInfo);
}