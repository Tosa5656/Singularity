#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <singularitylib_export.h>

#include <singularity/core/id.h>

namespace Singularity
{
    namespace Audio
    {
        struct SINGULARITY_EXPORT AudioClip
        {
            AssetId assetId = kInvalidAssetId;
            std::string sourcePath;
            std::vector<std::int16_t> samples;
            std::uint32_t sampleRate = 0;
            std::uint32_t channels = 0;

            [[nodiscard]] bool IsValid() const;
            [[nodiscard]] std::uint64_t GetFrameCount() const;
            [[nodiscard]] float GetDuration() const;
            [[nodiscard]] std::size_t GetSampleCount() const { return samples.size(); }
            [[nodiscard]] const void* GetPcmData() const { return samples.data(); }
            [[nodiscard]] std::size_t GetPcmByteSize() const { return samples.size() * sizeof(std::int16_t); }
        };
    }
}