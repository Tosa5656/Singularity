#include "singularity/audio/audio_clip.h"

namespace Singularity
{
    namespace Audio
    {
        bool AudioClip::IsValid() const
        {
            return assetId != kInvalidAssetId && sampleRate > 0 && channels > 0 && !samples.empty();
        }

        std::uint64_t AudioClip::GetFrameCount() const
        {
            return channels > 0 ? samples.size() / channels : 0;
        }

        float AudioClip::GetDuration() const
        {
            return sampleRate > 0
                ? static_cast<float>(GetFrameCount()) / static_cast<float>(sampleRate)
                : 0.0f;
        }
    }
}