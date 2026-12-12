#include "singularity/audio/audio.h"
#include "singularity/graphics/window.h"

namespace Singularity
{
    namespace Audio
    {
        AudioDevice::AudioDevice()
        {

        }

        AudioDevice::~AudioDevice()
        {

        }

        Result<void> AudioDevice::Init()
        {
            m_device = alcOpenDevice(nullptr);
            if (!m_device)
                return Error(ErrorCode::Failed, "Failed to open audio device");

            alGetError();
            return Result<void>();
        }

        AudioContext::AudioContext()
        {

        }

        AudioContext::~AudioContext()
        {

        }

        Result<void> AudioContext::Init(AudioDevice* device)
        {
            m_device = device;
            m_context = alcCreateContext(m_device->GetDevice(), nullptr);
            if (!m_context)
            {
                alcCloseDevice(m_device->GetDevice());
                m_device = nullptr;
                return Error(ErrorCode::Failed, "Failed to open audio context");
            }

            if (!alcMakeContextCurrent(m_context))
            {
                alcDestroyContext(m_context);
                alcCloseDevice(m_device->GetDevice());
                m_context = nullptr;
                m_device = nullptr;
                return Error(ErrorCode::Failed, "Failed to make context current");
            }

            return Result<void>();
        }

        void AudioContext::MakeContextCurrent() const
        {
            alcMakeContextCurrent(m_context);
        }
    }
}