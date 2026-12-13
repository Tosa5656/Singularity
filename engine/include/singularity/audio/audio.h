#pragma once

#include <cstdint>
#include <unordered_map>

#include <singularitylib_export.h>
#include "singularity/core/id.h"
#include "singularity/core/result.h"
#include <AL/al.h>
#include <AL/alc.h>

namespace Singularity
{
    namespace Audio
    {
        struct AudioClip;

        class SINGULARITY_EXPORT AudioDevice
        {
        public:
            AudioDevice() = default;
            ~AudioDevice();

            AudioDevice(const AudioDevice&) = delete;
            AudioDevice& operator=(const AudioDevice&) = delete;
            AudioDevice(AudioDevice&& other) noexcept;
            AudioDevice& operator=(AudioDevice&& other) noexcept;

            [[nodiscard]] Result<void> Init();
            void Shutdown();

            [[nodiscard]] bool IsValid() const { return m_device != nullptr; }
            [[nodiscard]] ALCdevice* GetDevice() const { return m_device; }
        private:
            ALCdevice* m_device = nullptr;
        };

        class SINGULARITY_EXPORT AudioContext
        {
        public:
            AudioContext() = default;
            ~AudioContext();

            AudioContext(const AudioContext&) = delete;
            AudioContext& operator=(const AudioContext&) = delete;
            AudioContext(AudioContext&&) = delete;
            AudioContext& operator=(AudioContext&&) = delete;

            [[nodiscard]] Result<void> Init(AudioDevice& device);
            void Shutdown();

            [[nodiscard]] bool MakeContextCurrent() const;
            [[nodiscard]] bool IsContextCurrent() const;
            [[nodiscard]] bool IsValid() const { return m_context != nullptr; }
            [[nodiscard]] ALCcontext* GetContext() const { return m_context; }
            [[nodiscard]] std::uint32_t GetId() const { return m_id; }

            [[nodiscard]] static AudioContext* GetPrimary();
            [[nodiscard]] static AudioContext* FindById(std::uint32_t id);

            [[nodiscard]] ALuint AcquireBuffer(const AudioClip& clip);
            void SetListener(const ALfloat position[3], const ALfloat forward[3],
                             const ALfloat up[3]);
        private:
            struct BufferEntry
            {
                const AudioClip* clip = nullptr;
                ALuint buffer = 0;
            };

            void ClearBuffers();

            ALCcontext* m_context = nullptr;
            std::uint32_t m_id = 0;
            std::unordered_map<AssetId, BufferEntry> m_buffers;
        };
    }
}