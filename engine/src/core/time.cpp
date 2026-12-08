#include "singularity/core/time.h"

namespace Singularity
{
    void Time::SetFixedDeltaTime(float value)
    {
        if (value > 0.0001f)
            m_fixedDeltaTime = value;
    }

    void Time::SetTimeScale(float value)
    {
        m_timeScale = value < 0.0f ? 0.0f : value;
    }

    void Time::SetPaused(bool value)
    {
        m_paused = value;
    }

    void Time::Reset()
    {
        m_deltaTime = 0.0f;
        m_unscaledDeltaTime = 0.0f;
        m_elapsedTime = 0.0;
        m_fixedTime = 0.0;
        m_alpha = 0.0f;
        m_fixedStepCount = 0;
    }
}
