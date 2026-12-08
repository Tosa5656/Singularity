#pragma once

#include <cstdint>
#include <functional>
#include <singularitylib_export.h>
#include "time.h"

namespace Singularity
{
    class SINGULARITY_EXPORT EngineLoop
    {
    public:
        struct Config
        {
            float fixedDeltaTime = 1.0f / 60.0f;
            uint32_t maxFixedStepsPerFrame = 8;
            double maxFrameTime = 0.25;
        };

        EngineLoop();
        explicit EngineLoop(const Config& config);

        using UpdateFunction = std::function<void(float)>;

        void SetFixedUpdateCallback(UpdateFunction callback);
        void SetUpdateCallback(UpdateFunction callback);

        void Tick(double rawDeltaTime);
        void Reset();

        void SetPaused(bool paused);
        void SetTimeScale(float scale);

        [[nodiscard]] Time& GetTime() { return m_time; }
        [[nodiscard]] const Time& GetTime() const { return m_time; }

    private:
        Config m_config;
        Time m_time;
        double m_accumulator = 0.0;
        UpdateFunction m_fixedUpdateCallback;
        UpdateFunction m_updateCallback;
    };
}