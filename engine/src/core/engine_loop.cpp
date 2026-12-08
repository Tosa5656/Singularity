#include "singularity/core/engine_loop.h"

#include <algorithm>
#include <utility>

namespace Singularity
{
    EngineLoop::EngineLoop()
        : EngineLoop(Config())
    {
    }

    EngineLoop::EngineLoop(const Config& config)
        : m_config(config)
    {
        m_time.SetFixedDeltaTime(config.fixedDeltaTime);
    }

    void EngineLoop::SetFixedUpdateCallback(UpdateFunction callback)
    {
        m_fixedUpdateCallback = std::move(callback);
    }

    void EngineLoop::SetUpdateCallback(UpdateFunction callback)
    {
        m_updateCallback = std::move(callback);
    }

    void EngineLoop::SetPaused(bool paused) { m_time.SetPaused(paused); }
    void EngineLoop::SetTimeScale(float scale) { m_time.SetTimeScale(scale); }

    void EngineLoop::Tick(double rawDeltaTime)
    {
        rawDeltaTime = std::clamp(rawDeltaTime, 0.0, m_config.maxFrameTime);

        m_time.m_unscaledDeltaTime = static_cast<float>(rawDeltaTime);

        const float scaledDelta = m_time.m_paused
            ? 0.0f
            : static_cast<float>(rawDeltaTime) * m_time.m_timeScale;

        m_time.m_deltaTime = scaledDelta;
        m_time.m_elapsedTime += scaledDelta;
        m_time.m_fixedStepCount = 0;

        if (!m_time.m_paused && m_time.m_timeScale > 0.0f)
        {
            const double fixedDelta = static_cast<double>(m_time.m_fixedDeltaTime);
            m_accumulator += static_cast<double>(scaledDelta);

            while (m_accumulator >= fixedDelta &&
                   m_time.m_fixedStepCount < m_config.maxFixedStepsPerFrame)
            {
                if (m_fixedUpdateCallback)
                    m_fixedUpdateCallback(m_time.m_fixedDeltaTime);

                m_accumulator -= fixedDelta;
                m_time.m_fixedTime += fixedDelta;
                ++m_time.m_fixedStepCount;
            }

            if (m_time.m_fixedStepCount == m_config.maxFixedStepsPerFrame)
                m_accumulator = 0.0;
        }

        m_time.m_alpha = static_cast<float>(
            m_accumulator / static_cast<double>(m_time.m_fixedDeltaTime));

        if (m_updateCallback)
            m_updateCallback(m_time.m_deltaTime);
    }

    void EngineLoop::Reset()
    {
        m_accumulator = 0.0;
        m_time.Reset();
    }
}