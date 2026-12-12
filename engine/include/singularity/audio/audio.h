#pragma once

#include <singularitylib_export.h>
#include "singularity/core/result.h"
#include <AL/al.h>
#include <AL/alc.h>

namespace Singularity
{
    namespace Audio
    {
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
        private:
            ALCcontext* m_context = nullptr;
        };
    }
}