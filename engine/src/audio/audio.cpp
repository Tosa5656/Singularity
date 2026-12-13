#include "singularity/audio/audio.h"

#include <algorithm>
#include <atomic>
#include <limits>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "singularity/audio/audio_clip.h"
#include "singularity/utils/logger.h"

namespace Singularity
{
    namespace Audio
    {
        namespace
        {
            std::atomic<std::uint32_t> s_nextContextId{1};

            std::mutex& ContextMutex()
            {
                static std::mutex mutex;
                return mutex;
            }

            std::vector<AudioContext*>& Contexts()
            {
                static std::vector<AudioContext*> contexts;
                return contexts;
            }

            void RegisterContext(AudioContext* context)
            {
                std::lock_guard lock(ContextMutex());
                Contexts().push_back(context);
            }

            void UnregisterContext(AudioContext* context)
            {
                std::lock_guard lock(ContextMutex());
                std::erase(Contexts(), context);
            }

            const char* AlErrorName(ALenum error)
            {
                switch (error)
                {
                case AL_NO_ERROR: return "AL_NO_ERROR";
                case AL_INVALID_NAME: return "AL_INVALID_NAME";
                case AL_INVALID_ENUM: return "AL_INVALID_ENUM";
                case AL_INVALID_VALUE: return "AL_INVALID_VALUE";
                case AL_INVALID_OPERATION: return "AL_INVALID_OPERATION";
                case AL_OUT_OF_MEMORY: return "AL_OUT_OF_MEMORY";
                default: return "unknown";
                }
            }

            bool CheckAlError(const char* operation)
            {
                const ALenum error = alGetError();
                if (error == AL_NO_ERROR)
                    return true;

                Utils::Logger::LogError("Audio",
                    std::string(operation) + " failed: " + AlErrorName(error),
                    Utils::LoggerErrorType::NonCritical);
                return false;
            }

            ALenum BufferFormat(const AudioClip& clip)
            {
                if (clip.channels == 1)
                    return AL_FORMAT_MONO16;
                if (clip.channels == 2)
                    return AL_FORMAT_STEREO16;
                return AL_NONE;
            }
        }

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
            Utils::Logger::LogInfo("Audio", "Initialized audio device \"" + std::string(deviceName ? deviceName : "unknown") + "\"");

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

            (void)alGetError();
            alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);

            ALCint frequency = 0;
            alcGetIntegerv(device.GetDevice(), ALC_FREQUENCY, 1, &frequency);

            m_id = s_nextContextId.fetch_add(1, std::memory_order_relaxed);
            RegisterContext(this);
            Utils::Logger::LogInfo("Audio", "Created audio context (" + std::to_string(frequency) + " Hz)");
            return Result<void>();
        }

        void AudioContext::Shutdown()
        {
            if (!m_context)
                return;

            ClearBuffers();

            if (alcGetCurrentContext() == m_context)
                alcMakeContextCurrent(nullptr);

            UnregisterContext(this);
            alcDestroyContext(m_context);
            m_context = nullptr;
            m_id = 0;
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

        AudioContext* AudioContext::GetPrimary()
        {
            std::lock_guard lock(ContextMutex());
            return Contexts().empty() ? nullptr : Contexts().front();
        }

        AudioContext* AudioContext::FindById(std::uint32_t id)
        {
            if (id == 0)
                return nullptr;

            std::lock_guard lock(ContextMutex());
            for (AudioContext* context : Contexts())
            {
                if (context && context->GetId() == id)
                    return context;
            }

            return nullptr;
        }

        ALuint AudioContext::AcquireBuffer(const AudioClip& clip)
        {
            if (!m_context || !clip.IsValid())
                return 0;

            const ALenum format = BufferFormat(clip);
            if (format == AL_NONE)
            {
                Utils::Logger::LogError("Audio",
                    "Unsupported channel count " + std::to_string(clip.channels) +
                    " for audio clip \"" + clip.sourcePath + "\"",
                    Utils::LoggerErrorType::NonCritical);
                return 0;
            }

            if (clip.GetPcmByteSize() >
                static_cast<std::size_t>(std::numeric_limits<ALsizei>::max()))
            {
                Utils::Logger::LogError("Audio",
                    "Audio clip is too large for OpenAL: " + clip.sourcePath,
                    Utils::LoggerErrorType::NonCritical);
                return 0;
            }

            if (!MakeContextCurrent())
                return 0;

            const auto existing = m_buffers.find(clip.assetId);
            if (existing != m_buffers.end() && existing->second.clip == &clip)
                return existing->second.buffer;

            (void)alGetError();
            ALuint buffer = 0;
            alGenBuffers(1, &buffer);
            if (buffer == 0 || !CheckAlError("alGenBuffers"))
                return 0;

            alBufferData(buffer, format, clip.GetPcmData(),
                static_cast<ALsizei>(clip.GetPcmByteSize()),
                static_cast<ALsizei>(clip.sampleRate));
            if (!CheckAlError("alBufferData"))
            {
                alDeleteBuffers(1, &buffer);
                return 0;
            }

            if (existing != m_buffers.end())
            {
                if (existing->second.buffer != 0)
                    alDeleteBuffers(1, &existing->second.buffer);
                existing->second = BufferEntry{ &clip, buffer };
            }
            else
            {
                m_buffers.emplace(clip.assetId, BufferEntry{ &clip, buffer });
            }

            return buffer;
        }

        void AudioContext::SetListener(const ALfloat position[3], const ALfloat forward[3],
                                       const ALfloat up[3])
        {
            if (!m_context || !MakeContextCurrent())
                return;

            alListener3f(AL_POSITION, position[0], position[1], position[2]);
            const ALfloat orientation[6] = {
                forward[0], forward[1], forward[2],
                up[0], up[1], up[2]
            };
            alListenerfv(AL_ORIENTATION, orientation);
            alListener3f(AL_VELOCITY, 0.0f, 0.0f, 0.0f);
        }

        void AudioContext::ClearBuffers()
        {
            if (!m_context)
                return;

            (void)MakeContextCurrent();
            for (auto& [assetId, entry] : m_buffers)
            {
                (void)assetId;
                if (entry.buffer != 0)
                    alDeleteBuffers(1, &entry.buffer);
            }

            m_buffers.clear();
            (void)alGetError();
        }
    }
}