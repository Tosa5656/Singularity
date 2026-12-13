#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include <singularitylib_export.h>

#include <singularity/core/id.h>
#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Audio
    {
        struct AudioClip;
    }

    namespace Components
    {
        class SINGULARITY_EXPORT AudioSource : public Component
        {
        public:
            AudioSource();
            ~AudioSource() override;

            AudioSource(const AudioSource&) = delete;
            AudioSource& operator=(const AudioSource&) = delete;

            void SetClip(const Audio::AudioClip* clip);
            void SetClipPath(const std::string& path);
            [[nodiscard]] const std::string& GetClipPath() const;
            [[nodiscard]] AssetId GetClipAsset() const;
            [[nodiscard]] bool HasClip() const;
            bool LoadClip();

            bool Play();
            void Restart();
            void Stop();
            void Pause();
            void Resume();
            [[nodiscard]] bool IsPlaying() const;
            [[nodiscard]] bool IsPaused() const;

            void SetLoop(bool loop);
            [[nodiscard]] bool IsLooping() const;

            void SetGain(float gain);
            [[nodiscard]] float GetGain() const;

            void SetPitch(float pitch);
            [[nodiscard]] float GetPitch() const;

            void SetMute(bool mute);
            [[nodiscard]] bool IsMuted() const;

            void SetSpatial(bool spatial);
            [[nodiscard]] bool IsSpatial() const;

            void SetMinDistance(float distance);
            [[nodiscard]] float GetMinDistance() const;

            void SetMaxDistance(float distance);
            [[nodiscard]] float GetMaxDistance() const;

            void SetRolloffFactor(float factor);
            [[nodiscard]] float GetRolloffFactor() const;

            void SetPlayOnAwake(bool playOnAwake);
            [[nodiscard]] bool GetPlayOnAwake() const;

            [[nodiscard]] float GetTime() const;
            void SetTime(float seconds);
            [[nodiscard]] float GetDuration() const;

            void Awake() override;
            void Update(float deltaTime) override;
            void OnEnable() override;
            void OnDisable() override;
            void OnDestroy() override;

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            SINGULARITY_DECLARE_COMPONENT(AudioSource, "Singularity.Components.AudioSource")
        private:
            [[nodiscard]] std::shared_ptr<const Audio::AudioClip> ResolveClip() const;
            bool EnsureSource();
            void ApplyParameters();
            void SyncClip();
            void DestroySource();

            std::string m_clipPath;
            AssetId m_clipAssetId = kInvalidAssetId;
            bool m_loop = false;
            bool m_playOnAwake = false;
            bool m_spatial = true;
            bool m_mute = false;
            float m_gain = 1.0f;
            float m_pitch = 1.0f;
            float m_minDistance = 1.0f;
            float m_maxDistance = 50.0f;
            float m_rolloffFactor = 1.0f;
            std::uint32_t m_source = 0;
            std::uint32_t m_contextId = 0;
            const Audio::AudioClip* m_boundClip = nullptr;
            bool m_parametersApplied = false;
            bool m_appliedLoop = false;
            bool m_appliedRelative = true;
            float m_appliedGain = 1.0f;
            float m_appliedPitch = 1.0f;
            float m_appliedMinDistance = 1.0f;
            float m_appliedMaxDistance = 50.0f;
            float m_appliedRolloffFactor = 1.0f;
            float m_appliedPosition[3] = { 0.0f, 0.0f, 0.0f };
        };
    }
}