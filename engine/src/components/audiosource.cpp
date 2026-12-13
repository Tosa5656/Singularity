#include "singularity/components/audiosource.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include <glm/glm.hpp>

#include <AL/al.h>

#include "singularity/audio/audio.h"
#include "singularity/audio/audio_clip.h"
#include "singularity/components/transform.h"
#include "singularity/scene/gameobject.h"
#include "singularity/serialization/value.h"
#include "singularity/utils/logger.h"
#include "singularity/utils/resources.h"

namespace Singularity
{
    namespace Components
    {
        AudioSource::AudioSource() = default;

        AudioSource::~AudioSource()
        {
            DestroySource();
        }

        void AudioSource::SetClip(const Audio::AudioClip* clip)
        {
            m_clipPath = clip ? clip->sourcePath : std::string();
            m_clipAssetId = clip ? clip->assetId : kInvalidAssetId;
            DestroySource();
        }

        void AudioSource::SetClipPath(const std::string& path)
        {
            m_clipPath = path;
            m_clipAssetId = path.empty() ? kInvalidAssetId : HashAssetPath(path);
            DestroySource();
        }

        const std::string& AudioSource::GetClipPath() const
        {
            return m_clipPath;
        }

        AssetId AudioSource::GetClipAsset() const
        {
            return m_clipPath.empty() ? m_clipAssetId : HashAssetPath(m_clipPath);
        }

        bool AudioSource::HasClip() const
        {
            return GetClipAsset() != kInvalidAssetId;
        }

        bool AudioSource::LoadClip()
        {
            return ResolveClip() != nullptr;
        }

        bool AudioSource::Play()
        {
            const std::shared_ptr<const Audio::AudioClip> clip = ResolveClip();
            if (!clip)
            {
                Utils::Logger::LogError("AudioSource",
                    m_clipPath.empty()
                        ? "Cannot play audio source: no clip assigned"
                        : "Cannot play audio source: failed to load \"" + m_clipPath + "\"",
                    Utils::LoggerErrorType::NonCritical);
                return false;
            }

            if (!EnsureSource())
                return false;

            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context)
                return false;

            const ALuint buffer = context->AcquireBuffer(*clip);
            if (buffer == 0)
                return false;

            (void)alGetError();
            alSourcei(m_source, AL_BUFFER, static_cast<ALint>(buffer));
            if (alGetError() != AL_NO_ERROR)
            {
                Utils::Logger::LogError("AudioSource",
                    "Failed to attach OpenAL buffer for \"" + clip->sourcePath + "\"",
                    Utils::LoggerErrorType::NonCritical);
                return false;
            }

            m_boundClip = clip.get();
            ApplyParameters();

            (void)alGetError();
            alSourcePlay(m_source);
            if (alGetError() != AL_NO_ERROR)
            {
                Utils::Logger::LogError("AudioSource",
                    "Failed to play audio clip \"" + clip->sourcePath + "\"",
                    Utils::LoggerErrorType::NonCritical);
                return false;
            }

            return true;
        }

        void AudioSource::Restart()
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return;

            (void)alGetError();
            alSourceRewind(m_source);
            alSourcePlay(m_source);
        }

        void AudioSource::Stop()
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return;

            (void)alGetError();
            alSourceStop(m_source);
        }

        void AudioSource::Pause()
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return;

            (void)alGetError();
            alSourcePause(m_source);
        }

        void AudioSource::Resume()
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return;

            (void)alGetError();
            alSourcePlay(m_source);
        }

        bool AudioSource::IsPlaying() const
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return false;

            ALint state = AL_STOPPED;
            alGetSourcei(m_source, AL_SOURCE_STATE, &state);
            return state == AL_PLAYING;
        }

        bool AudioSource::IsPaused() const
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return false;

            ALint state = AL_STOPPED;
            alGetSourcei(m_source, AL_SOURCE_STATE, &state);
            return state == AL_PAUSED;
        }

        void AudioSource::SetLoop(bool loop)
        {
            m_loop = loop;
            ApplyParameters();
        }

        bool AudioSource::IsLooping() const
        {
            return m_loop;
        }

        void AudioSource::SetGain(float gain)
        {
            m_gain = std::max(0.0f, gain);
            ApplyParameters();
        }

        float AudioSource::GetGain() const
        {
            return m_gain;
        }

        void AudioSource::SetPitch(float pitch)
        {
            m_pitch = std::clamp(pitch, 0.01f, 4.0f);
            ApplyParameters();
        }

        float AudioSource::GetPitch() const
        {
            return m_pitch;
        }

        void AudioSource::SetMute(bool mute)
        {
            m_mute = mute;
            ApplyParameters();
        }

        bool AudioSource::IsMuted() const
        {
            return m_mute;
        }

        void AudioSource::SetSpatial(bool spatial)
        {
            m_spatial = spatial;
            ApplyParameters();
        }

        bool AudioSource::IsSpatial() const
        {
            return m_spatial;
        }

        void AudioSource::SetMinDistance(float distance)
        {
            m_minDistance = std::max(0.01f, distance);
            ApplyParameters();
        }

        float AudioSource::GetMinDistance() const
        {
            return m_minDistance;
        }

        void AudioSource::SetMaxDistance(float distance)
        {
            m_maxDistance = std::max(0.01f, distance);
            ApplyParameters();
        }

        float AudioSource::GetMaxDistance() const
        {
            return m_maxDistance;
        }

        void AudioSource::SetRolloffFactor(float factor)
        {
            m_rolloffFactor = std::max(0.0f, factor);
            ApplyParameters();
        }

        float AudioSource::GetRolloffFactor() const
        {
            return m_rolloffFactor;
        }

        void AudioSource::SetPlayOnAwake(bool playOnAwake)
        {
            m_playOnAwake = playOnAwake;
        }

        bool AudioSource::GetPlayOnAwake() const
        {
            return m_playOnAwake;
        }

        float AudioSource::GetTime() const
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return 0.0f;

            ALfloat offset = 0.0f;
            alGetSourcef(m_source, AL_SEC_OFFSET, &offset);
            return std::max(0.0f, offset);
        }

        void AudioSource::SetTime(float seconds)
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return;

            alSourcef(m_source, AL_SEC_OFFSET, std::max(0.0f, seconds));
        }

        float AudioSource::GetDuration() const
        {
            const std::shared_ptr<const Audio::AudioClip> clip = ResolveClip();
            return clip ? clip->GetDuration() : 0.0f;
        }

        void AudioSource::Awake()
        {
            if (!m_clipPath.empty())
                m_clipAssetId = HashAssetPath(m_clipPath);
        }

        void AudioSource::Update(float)
        {
            if (m_source == 0)
                return;

            SyncClip();
            ApplyParameters();
        }

        void AudioSource::OnEnable()
        {
            if (m_playOnAwake)
                Play();
        }

        void AudioSource::OnDisable()
        {
            Stop();
        }

        void AudioSource::OnDestroy()
        {
            DestroySource();
        }

        std::shared_ptr<const Audio::AudioClip> AudioSource::ResolveClip() const
        {
            const AssetId assetId = GetClipAsset();
            if (assetId == kInvalidAssetId)
                return nullptr;

            if (std::shared_ptr<const Audio::AudioClip> cached =
                    Utils::ResourceManager::FindAudioClip(assetId))
                return cached;

            if (m_clipPath.empty())
                return nullptr;

            try
            {
                return Utils::ResourceManager::LoadAudioClip(m_clipPath);
            }
            catch (const std::exception&)
            {
                return nullptr;
            }
        }

        bool AudioSource::EnsureSource()
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context)
            {
                m_source = 0;
                m_contextId = 0;
                m_boundClip = nullptr;
                context = Audio::AudioContext::GetPrimary();
            }

            if (!context)
            {
                Utils::Logger::LogError("AudioSource",
                    "Cannot play audio source: no active audio context",
                    Utils::LoggerErrorType::NonCritical);
                return false;
            }

            if (!context->MakeContextCurrent())
                return false;

            if (m_source == 0)
            {
                (void)alGetError();
                alGenSources(1, &m_source);
                if (m_source == 0 || alGetError() != AL_NO_ERROR)
                {
                    m_source = 0;
                    Utils::Logger::LogError("AudioSource",
                        "Failed to create OpenAL source",
                        Utils::LoggerErrorType::NonCritical);
                    return false;
                }

                m_contextId = context->GetId();
                m_parametersApplied = false;
            }

            return true;
        }

        void AudioSource::ApplyParameters()
        {
            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || m_source == 0 || !context->MakeContextCurrent())
                return;

            const bool applyAll = !m_parametersApplied;
            const ALfloat gain = m_mute ? 0.0f : std::max(0.0f, m_gain);
            const ALfloat pitch = std::clamp(m_pitch, 0.01f, 4.0f);

            if (applyAll || gain != m_appliedGain)
            {
                alSourcef(m_source, AL_GAIN, gain);
                m_appliedGain = gain;
            }

            if (applyAll || pitch != m_appliedPitch)
            {
                alSourcef(m_source, AL_PITCH, pitch);
                m_appliedPitch = pitch;
            }

            if (applyAll || m_loop != m_appliedLoop)
            {
                alSourcei(m_source, AL_LOOPING, m_loop ? AL_TRUE : AL_FALSE);
                m_appliedLoop = m_loop;
            }

            if (!m_spatial)
            {
                if (applyAll || !m_appliedRelative)
                {
                    alSourcei(m_source, AL_SOURCE_RELATIVE, AL_TRUE);
                    m_appliedRelative = true;
                }

                if (applyAll || m_appliedPosition[0] != 0.0f ||
                    m_appliedPosition[1] != 0.0f || m_appliedPosition[2] != 0.0f)
                {
                    alSource3f(m_source, AL_POSITION, 0.0f, 0.0f, 0.0f);
                    m_appliedPosition[0] = 0.0f;
                    m_appliedPosition[1] = 0.0f;
                    m_appliedPosition[2] = 0.0f;
                }

                m_parametersApplied = true;
                return;
            }

            const float minDistance = std::max(0.01f, m_minDistance);
            const float maxDistance = std::max(m_maxDistance, minDistance + 0.01f);
            const float rolloffFactor = std::max(0.0f, m_rolloffFactor);

            if (applyAll || m_appliedRelative)
            {
                alSourcei(m_source, AL_SOURCE_RELATIVE, AL_FALSE);
                m_appliedRelative = false;
            }

            if (applyAll || minDistance != m_appliedMinDistance)
            {
                alSourcef(m_source, AL_REFERENCE_DISTANCE, minDistance);
                m_appliedMinDistance = minDistance;
            }

            if (applyAll || maxDistance != m_appliedMaxDistance)
            {
                alSourcef(m_source, AL_MAX_DISTANCE, maxDistance);
                m_appliedMaxDistance = maxDistance;
            }

            if (applyAll || rolloffFactor != m_appliedRolloffFactor)
            {
                alSourcef(m_source, AL_ROLLOFF_FACTOR, rolloffFactor);
                m_appliedRolloffFactor = rolloffFactor;
            }

            glm::vec3 position(0.0f);
            if (m_gameObject && m_gameObject->GetTransform())
                position = m_gameObject->GetTransform()->GetWorldPosition();

            if (applyAll || position.x != m_appliedPosition[0] ||
                position.y != m_appliedPosition[1] || position.z != m_appliedPosition[2])
            {
                alSource3f(m_source, AL_POSITION, position.x, position.y, position.z);
                m_appliedPosition[0] = position.x;
                m_appliedPosition[1] = position.y;
                m_appliedPosition[2] = position.z;
            }

            m_parametersApplied = true;
        }

        void AudioSource::SyncClip()
        {
            if (!m_boundClip)
                return;

            const std::shared_ptr<const Audio::AudioClip> current =
                Utils::ResourceManager::FindAudioClip(m_boundClip->assetId);
            if (!current || current.get() == m_boundClip)
                return;

            Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
            if (!context || !context->MakeContextCurrent())
                return;

            const ALuint buffer = context->AcquireBuffer(*current);
            if (buffer == 0)
                return;

            alSourcei(m_source, AL_BUFFER, static_cast<ALint>(buffer));
            m_boundClip = current.get();
        }

        void AudioSource::DestroySource()
        {
            if (m_source != 0)
            {
                Audio::AudioContext* context = Audio::AudioContext::FindById(m_contextId);
                if (context && context->MakeContextCurrent())
                {
                    alSourceStop(m_source);
                    alSourcei(m_source, AL_BUFFER, 0);
                    alDeleteSources(1, &m_source);
                }
            }

            m_source = 0;
            m_contextId = 0;
            m_boundClip = nullptr;
            m_parametersApplied = false;
        }

        void AudioSource::Serialize(Serialization::Json& json) const
        {
            json["clip"] = m_clipPath;
            json["clipAsset"] = Serialization::EncodeAssetId(GetClipAsset());
            json["loop"] = m_loop;
            json["playOnAwake"] = m_playOnAwake;
            json["gain"] = m_gain;
            json["pitch"] = m_pitch;
            json["mute"] = m_mute;
            json["spatial"] = m_spatial;
            json["minDistance"] = m_minDistance;
            json["maxDistance"] = m_maxDistance;
            json["rolloffFactor"] = m_rolloffFactor;
        }

        void AudioSource::Deserialize(const Serialization::Json& json)
        {
            if (const auto clip = json.find("clip"); clip != json.end() && clip->is_string())
                m_clipPath = clip->get<std::string>();

            if (const auto clipAsset = json.find("clipAsset"); clipAsset != json.end())
            {
                if (const auto assetId = Serialization::DecodeAssetId(*clipAsset))
                    m_clipAssetId = *assetId;
            }

            if (const auto loop = json.find("loop"); loop != json.end() && loop->is_boolean())
                m_loop = loop->get<bool>();

            if (const auto playOnAwake = json.find("playOnAwake");
                playOnAwake != json.end() && playOnAwake->is_boolean())
                m_playOnAwake = playOnAwake->get<bool>();

            if (const auto gain = json.find("gain"); gain != json.end() && gain->is_number())
                m_gain = std::max(0.0f, gain->get<float>());

            if (const auto pitch = json.find("pitch"); pitch != json.end() && pitch->is_number())
                m_pitch = std::clamp(pitch->get<float>(), 0.01f, 4.0f);

            if (const auto mute = json.find("mute"); mute != json.end() && mute->is_boolean())
                m_mute = mute->get<bool>();

            if (const auto spatial = json.find("spatial");
                spatial != json.end() && spatial->is_boolean())
                m_spatial = spatial->get<bool>();

            if (const auto minDistance = json.find("minDistance");
                minDistance != json.end() && minDistance->is_number())
                m_minDistance = std::max(0.01f, minDistance->get<float>());

            if (const auto maxDistance = json.find("maxDistance");
                maxDistance != json.end() && maxDistance->is_number())
                m_maxDistance = std::max(0.01f, maxDistance->get<float>());

            if (const auto rolloff = json.find("rolloffFactor");
                rolloff != json.end() && rolloff->is_number())
                m_rolloffFactor = std::max(0.0f, rolloff->get<float>());

            if (!m_clipPath.empty())
                m_clipAssetId = HashAssetPath(m_clipPath);
            else if (m_clipAssetId != kInvalidAssetId)
            {
                if (const auto clip = Utils::ResourceManager::FindAudioClip(m_clipAssetId))
                    m_clipPath = clip->sourcePath;
            }
        }

        SINGULARITY_REGISTER_COMPONENT(AudioSource, Component, Reflection::TypeFlags::None)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(AudioSource, m_clipPath, "clip", String,
                DisplayName("Clip"), AssetPathFlag(), AssetType("Audio"),
                Tooltip("Path to an audio clip (.wav, .mp3 or .ogg)"));
            SINGULARITY_PROPERTY(AudioSource, m_loop, "loop", Bool,
                DisplayName("Loop"));
            SINGULARITY_PROPERTY(AudioSource, m_playOnAwake, "playOnAwake", Bool,
                DisplayName("Play On Awake"));
            SINGULARITY_PROPERTY(AudioSource, m_gain, "gain", Float,
                DisplayName("Gain"), Range(0.0, 4.0, 0.01));
            SINGULARITY_PROPERTY(AudioSource, m_pitch, "pitch", Float,
                DisplayName("Pitch"), Range(0.01, 4.0, 0.01));
            SINGULARITY_PROPERTY(AudioSource, m_mute, "mute", Bool,
                DisplayName("Mute"));
            SINGULARITY_PROPERTY(AudioSource, m_spatial, "spatial", Bool,
                DisplayName("Spatial"));
            SINGULARITY_PROPERTY(AudioSource, m_minDistance, "minDistance", Float,
                DisplayName("Min Distance"), Range(0.01, 100.0, 0.1));
            SINGULARITY_PROPERTY(AudioSource, m_maxDistance, "maxDistance", Float,
                DisplayName("Max Distance"), Range(0.01, 1000.0, 1.0));
            SINGULARITY_PROPERTY(AudioSource, m_rolloffFactor, "rolloffFactor", Float,
                DisplayName("Rolloff Factor"), Range(0.0, 10.0, 0.1));
        }
    }
}