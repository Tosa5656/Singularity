#pragma once

#include <singularitylib_export.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <singularity/core/id.h>

#include "singularity/graphics/shader_reference.h"
#include "singularity/graphics/texture.h"
#include "singularity/graphics/vertices.h"

namespace Singularity
{
    namespace Audio
    {
        struct AudioClip;
    }
}

#define SINGULARITY_SHADER_PACK_MAGIC 0x46504853
#define SINGULARITY_SHADER_PACK_VERSION 1

namespace Singularity
{
    namespace Utils
    {
        struct SINGULARITY_EXPORT ModelData
        {
            std::vector<Vertex> vertices;
            std::vector<uint32_t> indices;
        };

        struct SINGULARITY_EXPORT ShaderPackSource
        {
            ShaderAPI api = ShaderAPI::Unknown;
            ShaderStage stage = ShaderStage::Unknown;
            std::string filePath;
            ShaderSourceFormat format = ShaderSourceFormat::Text;
            uint32_t variantHash = 0;
        };

#pragma pack(push, 1)
        struct SINGULARITY_EXPORT ShaderPackHeader
        {
            uint32_t magic = SINGULARITY_SHADER_PACK_MAGIC;
            uint32_t version = SINGULARITY_SHADER_PACK_VERSION;
            uint32_t entryCount = 0;
            uint32_t flags = 0;
        };

        struct SINGULARITY_EXPORT ShaderPackEntry
        {
            ShaderAPI api = ShaderAPI::Unknown;
            ShaderStage stage = ShaderStage::Unknown;
            uint32_t offset = 0;
            uint32_t size = 0;
            uint32_t reserved = 0;
        };
#pragma pack(pop)

        static_assert(sizeof(ShaderPackHeader) == 16, "Header must be 16 bytes");
        static_assert(sizeof(ShaderPackEntry) == 16, "Entry must be 16 bytes");

        struct SINGULARITY_EXPORT ShaderBlobView
        {
            const void* data = nullptr;
            size_t size = 0;

            [[nodiscard]] const char* AsGLSL() const
            {
                return static_cast<const char*>(data);
            }

            [[nodiscard]] const uint32_t* AsSpirv() const
            {
                return static_cast<const uint32_t*>(data);
            }
        };

        class SINGULARITY_EXPORT ShaderPackWriter
        {
        public:
            void AddBinary(
                ShaderAPI api,
                ShaderStage stage,
                const void* data,
                size_t sizeInBytes,
                uint32_t variantHash = 0);

            void AddText(
                ShaderAPI api,
                ShaderStage stage,
                std::string_view sourceCode,
                uint32_t variantHash = 0);

            void AddSpirv(
                ShaderAPI api,
                ShaderStage stage,
                const std::vector<uint32_t>& spirv,
                uint32_t variantHash = 0);

            [[nodiscard]] bool SaveToFile(const std::string& filePath) const;

        private:
            std::vector<ShaderPackEntry> m_entries;
            std::vector<uint8_t> m_dataBlob;
        };

        class SINGULARITY_EXPORT ShaderPackReader
        {
        public:
            [[nodiscard]] bool LoadFromFile(const std::string& filePath);
            [[nodiscard]] std::optional<ShaderBlobView> GetShader(
                ShaderAPI api,
                ShaderStage stage,
                uint32_t variantHash = 0) const;

        private:
            std::vector<uint8_t> m_buffer;
            uint32_t m_entryCount = 0;
        };

        class SINGULARITY_EXPORT ResourceManager
        {
        public:
            [[nodiscard]] static ModelData LoadModel(const std::string& filePath);
            [[nodiscard]] static TextureData LoadTexture(
                const std::string& filePath,
                int desiredChannels = 4,
                bool flipVertically = true);
            [[nodiscard]] static ShaderPackReader LoadShaderPack(const std::string& filePath);
            [[nodiscard]] static std::shared_ptr<const Audio::AudioClip> LoadAudioClip(const std::string& filePath);
            [[nodiscard]] static std::shared_ptr<const Audio::AudioClip> FindAudioClip(AssetId assetId);
            [[nodiscard]] static std::vector<std::shared_ptr<const Audio::AudioClip>> GetAudioClips();
            [[nodiscard]] static bool ReloadAudioClip(const std::string& filePath);
            static void ClearAudioClipCache();

            [[nodiscard]] static ShaderPackWriter CreateShaderPack(
                const std::vector<ShaderPackSource>& sources);
            [[nodiscard]] static bool CreateShaderPack(
                const std::string& filePath,
                const std::vector<ShaderPackSource>& sources);
        };
    }
}