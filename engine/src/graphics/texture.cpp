#include "singularity/graphics/texture.h"

#include "stb_image.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace Singularity
{
    namespace
    {
        [[nodiscard]] uint32_t MipDimension(uint32_t value, uint32_t mipLevel) noexcept
        {
            const uint32_t shifted = mipLevel >= 32 ? 0u : value >> mipLevel;
            return std::max(1u, shifted);
        }
    }

    uint32_t GetTextureFormatChannelCount(TextureFormat format) noexcept
    {
        switch (format)
        {
            case TextureFormat::eR8Unorm:
                return 1;
            case TextureFormat::eR8G8B8A8Unorm:
            case TextureFormat::eR8G8B8A8Srgb:
            case TextureFormat::eR16G16B16A16Sfloat:
                return 4;
        }

        return 0;
    }

    uint32_t GetTextureFormatBytesPerPixel(TextureFormat format) noexcept
    {
        switch (format)
        {
            case TextureFormat::eR8Unorm:
                return 1;
            case TextureFormat::eR8G8B8A8Unorm:
            case TextureFormat::eR8G8B8A8Srgb:
                return 4;
            case TextureFormat::eR16G16B16A16Sfloat:
                return 8;
        }

        return 0;
    }

    uint32_t CalculateMipLevelCount(uint32_t width, uint32_t height, uint32_t depth) noexcept
    {
        const uint32_t largestDimension = std::max({width, height, depth});
        if (largestDimension == 0)
            return 1;

        return static_cast<uint32_t>(std::bit_width(largestDimension));
    }

    TextureData TextureData::LoadFromFile(
        const std::string& filePath,
        int desiredChannels,
        bool flipVertically)
    {
        if (filePath.empty())
            throw std::runtime_error("Cannot load a texture from an empty file path");
        if (desiredChannels < 0 || desiredChannels > 4)
            throw std::runtime_error("Texture channel count must be between 0 and 4");

        int width = 0;
        int height = 0;
        int channels = 0;

        stbi_set_flip_vertically_on_load(flipVertically ? 1 : 0);
        stbi_uc* loadedPixels = stbi_load(
            filePath.c_str(), &width, &height, &channels, desiredChannels);
        stbi_set_flip_vertically_on_load(0);

        if (!loadedPixels)
        {
            const char* reason = stbi_failure_reason();
            throw std::runtime_error(
                "Failed to load texture '" + filePath + "': " +
                (reason ? reason : "unknown error"));
        }

        if (width <= 0 || height <= 0)
        {
            stbi_image_free(loadedPixels);
            throw std::runtime_error("Loaded texture '" + filePath + "' has invalid dimensions");
        }

        const int actualChannels = desiredChannels > 0 ? desiredChannels : channels;
        if (actualChannels <= 0)
        {
            stbi_image_free(loadedPixels);
            throw std::runtime_error("Loaded texture '" + filePath + "' has no channels");
        }

        TextureData data;
        data.width = static_cast<uint32_t>(width);
        data.height = static_cast<uint32_t>(height);
        data.channels = static_cast<uint32_t>(actualChannels);
        data.rowPitch = data.width * data.channels;

        const size_t byteCount =
            static_cast<size_t>(data.rowPitch) * static_cast<size_t>(data.height);
        data.pixels.resize(byteCount);
        std::memcpy(data.pixels.data(), loadedPixels, byteCount);

        stbi_image_free(loadedPixels);

        return data;
    }

    TextureCreateInfo TextureCreateInfo::FromData(
        const TextureData& data,
        TextureFormat format,
        bool generateMipmaps)
    {
        if (data.width == 0 || data.height == 0)
            throw std::runtime_error("Cannot create a texture from empty image data");
        if (data.pixels.empty())
            throw std::runtime_error("Cannot create a texture without pixel data");

        TextureCreateInfo createInfo;
        createInfo.type = TextureType::e2D;
        createInfo.format = format;
        createInfo.width = data.width;
        createInfo.height = data.height;
        createInfo.depth = 1;
        createInfo.arrayLayers = 1;
        createInfo.mipLevels = generateMipmaps
            ? CalculateMipLevelCount(data.width, data.height)
            : 1;
        createInfo.usage = TextureUsage::eSampled;
        createInfo.generateMipmaps = generateMipmaps;

        TextureSubresource subresource;
        subresource.mipLevel = 0;
        subresource.arrayLayer = 0;
        subresource.width = data.width;
        subresource.height = data.height;
        subresource.depth = 1;
        subresource.pixels = data.pixels.data();
        subresource.size = data.pixels.size();
        subresource.rowPitch = data.rowPitch != 0
            ? data.rowPitch
            : data.width * data.channels;

        createInfo.subresources.push_back(subresource);
        return createInfo;
    }

    void ValidateTextureCreateInfo(const TextureCreateInfo& createInfo)
    {
        if (createInfo.width == 0 || createInfo.height == 0)
            throw std::runtime_error("Texture dimensions must be greater than zero");
        if (createInfo.depth == 0)
            throw std::runtime_error("Texture depth must be greater than zero");
        if (createInfo.arrayLayers == 0)
            throw std::runtime_error("Texture array layer count must be greater than zero");
        if (createInfo.mipLevels == 0)
            throw std::runtime_error("Texture mip level count must be greater than zero");
        if (GetTextureFormatBytesPerPixel(createInfo.format) == 0)
            throw std::runtime_error("Unsupported texture format");

        switch (createInfo.type)
        {
            case TextureType::e2D:
                if (createInfo.depth != 1 || createInfo.arrayLayers != 1)
                    throw std::runtime_error("A 2D texture must have one depth slice and one array layer");
                break;

            case TextureType::eCube:
                if (createInfo.depth != 1 || createInfo.arrayLayers != 6)
                    throw std::runtime_error("A cube texture must have six array layers and one depth slice");
                break;

            case TextureType::e3D:
                if (createInfo.arrayLayers != 1)
                    throw std::runtime_error("A 3D texture must have one array layer");
                break;

            case TextureType::e2DArray:
                if (createInfo.depth != 1)
                    throw std::runtime_error("A 2D array texture must have one depth slice");
                break;
        }

        const uint32_t maximumMipLevels = CalculateMipLevelCount(
            createInfo.width, createInfo.height, createInfo.depth);
        if (createInfo.mipLevels > maximumMipLevels)
            throw std::runtime_error("Texture mip level count exceeds the maximum for its dimensions");

        const uint32_t effectiveMipLevels =
            createInfo.generateMipmaps && createInfo.mipLevels <= 1
                ? maximumMipLevels
                : createInfo.mipLevels;

        for (const TextureSubresource& subresource : createInfo.subresources)
        {
            if (!subresource.pixels)
                throw std::runtime_error("Texture subresource has no pixel data");
            if (subresource.mipLevel >= effectiveMipLevels)
                throw std::runtime_error("Texture subresource mip level is out of range");
            if (subresource.arrayLayer >= createInfo.arrayLayers)
                throw std::runtime_error("Texture subresource array layer is out of range");

            const uint32_t mipWidth = MipDimension(createInfo.width, subresource.mipLevel);
            const uint32_t mipHeight = MipDimension(createInfo.height, subresource.mipLevel);
            const uint32_t mipDepth = MipDimension(createInfo.depth, subresource.mipLevel);

            if (subresource.width > mipWidth ||
                subresource.height > mipHeight ||
                subresource.depth > mipDepth)
            {
                throw std::runtime_error("Texture subresource dimensions exceed the mip level size");
            }

            if (subresource.width != 0 && subresource.height != 0 && subresource.depth != 0)
            {
                const uint32_t bytesPerPixel = GetTextureFormatBytesPerPixel(createInfo.format);
                const uint32_t rowPitch = subresource.rowPitch != 0
                    ? subresource.rowPitch
                    : subresource.width * bytesPerPixel;

                if (rowPitch < subresource.width * bytesPerPixel)
                    throw std::runtime_error("Texture subresource row pitch is smaller than its width");

                const size_t minimumSize =
                    static_cast<size_t>(rowPitch) *
                    static_cast<size_t>(subresource.height) *
                    static_cast<size_t>(subresource.depth);

                if (subresource.size != 0 && subresource.size < minimumSize)
                    throw std::runtime_error("Texture subresource size is smaller than its dimensions require");
            }
        }
    }
}
