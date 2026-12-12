#include "singularity/audio/audio.h"

#include <string>
#include <utility>

#include "singularity/utils/logger.h"

namespace Singularity
{
    namespace Audio
    {
        AudioDevice::~AudioDevice()
        {
            Shutdown();
        }

        AudioDevice::AudioDevice(AudioDevice&& other) noexcept
            : m_device(other.m_device)
        {
            other.m_device = nullptr;
        }

        AudioDevice& AudioDevice::operator=(AudioDevice&& other) noexcept
        {
            if (this != &other)
            {
                Shutdown();
                m_device = other.m_device;
                other.m_device = nullptr;
            }

            return *this;
        }

        Result<void> AudioDevice::Init()
        {
            if (m_device)
                return Result<void>();

            m_device = alcOpenDevice(nullptr);
            if (!m_device)
            {
                Utils::Logger::LogError("Audio", "Failed to open audio device", Utils::LoggerErrorType::NonCritical);
                return Error(ErrorCode::Failed, "Failed to open audio device");
            }

            const ALCchar* deviceName = alcGetString(m_device, ALC_DEVICE_SPECIFIER);
            Utils::Logger::LogInfo("Audio", "Initialized audio device \"" +
                std::string(deviceName ? deviceName : "unknown") + "\"");

            return Result<void>();
        }

        void AudioDevice::Shutdown()
        {
            if (!m_device)
                return;

            alcCloseDevice(m_device);
            m_device = nullptr;
            Utils::Logger::LogInfo("Audio", "Closed audio device");
        }

        AudioContext::~AudioContext()
        {
            Shutdown();
        }

        Result<void> AudioContext::Init(AudioDevice& device)
        {
            if (m_context)
                return Error(ErrorCode::InvalidArgument, "Audio context is already initialized");
            if (!device.IsValid())
            {
                Utils::Logger::LogError("Audio", "Cannot create audio context: audio device is not initialized", Utils::LoggerErrorType::NonCritical);
                return Error(ErrorCode::InvalidArgument, "Audio device is not initialized");
            }

            m_context = alcCreateContext(device.GetDevice(), nullptr);
            if (!m_context)
            {
                Utils::Logger::LogError("Audio", "Failed to create audio context", Utils::LoggerErrorType::NonCritical);
                return Error(ErrorCode::Failed, "Failed to create audio context");
            }

            if (alcMakeContextCurrent(m_context) == ALC_FALSE)
            {
                alcDestroyContext(m_context);
                m_context = nullptr;
                Utils::Logger::LogError("Audio", "Failed to make audio context current", Utils::LoggerErrorType::NonCritical);
                return Error(ErrorCode::Failed, "Failed to make audio context current");
            }

            Utils::Logger::LogInfo("Audio", "Created audio context");
            return Result<void>();
        }

        void AudioContext::Shutdown()
        {
            if (!m_context)
                return;

            if (alcGetCurrentContext() == m_context)
                alcMakeContextCurrent(nullptr);

            alcDestroyContext(m_context);
            m_context = nullptr;
            Utils::Logger::LogInfo("Audio", "Destroyed audio context");
        }

        bool AudioContext::MakeContextCurrent() const
        {
            return m_context != nullptr && alcMakeContextCurrent(m_context) == ALC_TRUE;
        }

        bool AudioContext::IsContextCurrent() const
        {
            return m_context != nullptr && alcGetCurrentContext() == m_context;
        }
    }
}