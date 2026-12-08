#pragma once

#include <cstdint>
#include <singularitylib_export.h>

namespace Singularity
{
    class SINGULARITY_EXPORT Time
    {
    public:
        void SetFixedDeltaTime(float value);
        [[nodiscard]] float GetFixedDeltaTime() const { return m_fixedDeltaTime; };

        void SetTimeScale(float value);
        [[nodiscard]] float GetTimeScale() const { return m_timeScale; };

        void SetPaused(bool value);
        [[nodiscard]] bool IsPaused() const { return m_paused; };

        [[nodiscard]] float GetDeltaTime() const { return m_deltaTime; };
        [[nodiscard]] float GetUnscaledDeltaTime() const { return m_unscaledDeltaTime; };
        [[nodiscard]] double GetElapsedTime() const { return m_elapsedTime; };
        [[nodiscard]] double GetFixedTime() const { return m_fixedTime; };
        [[nodiscard]] float GetAlpha() const { return m_alpha; };
        [[nodiscard]] uint32_t GetFixedStepCount() const { return m_fixedStepCount; };
    private:
        friend class EngineLoop;
        void Reset();

        float m_fixedDeltaTime = 1.0f / 60.0f;
        float m_timeScale = 1.0f;
        bool m_paused = false;

        float m_deltaTime = 0.0f;
        float m_unscaledDeltaTime = 0.0f;
        double m_elapsedTime = 0.0;
        double m_fixedTime = 0.0;
        float m_alpha = 0.0f;
        uint32_t m_fixedStepCount = 0;
    };
}