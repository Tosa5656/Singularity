#pragma once

#include <singularitylib_export.h>
#include "singularity/core/result.h"
#include <AL/al.h>
#include <AL/alc.h>

namespace Singularity
{
    class Window;

    namespace Audio
    {
        class SINGULARITY_EXPORT AudioDevice
        {
        public:
            AudioDevice();
            ~AudioDevice();

            AudioDevice(const AudioDevice&) = delete;
            AudioDevice& operator=(const AudioDevice&) = delete;
            AudioDevice(AudioDevice&&) = delete;
            AudioDevice& operator=(AudioDevice&&) = delete;

            [[nodiscard]] Result<void> Init();

            [[nodiscard]] ALCdevice* GetDevice() const { return m_device; }
        private:
            ALCdevice* m_device = nullptr;
        };

        class SINGULARITY_EXPORT AudioContext
        {
        public:
            AudioContext();
            ~AudioContext();

            AudioContext(const AudioContext&) = delete;
            AudioDevice& operator=(const AudioContext&) = delete;
            AudioContext(AudioContext&&) = delete;
            AudioContext& operator=(AudioContext&&) = delete;3

            [[nodiscard]] Result<void> Init(AudioDevice* device);
            void MakeContextCurrent() const;

            [[nodiscard]] ALCcontext* GetContext() const { return m_context; }
        private:
            AudioDevice* m_device = nullptr;
            ALCcontext* m_context = nullptr;
        };
    }
}