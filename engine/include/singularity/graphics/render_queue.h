#pragma once

#include <cstdint>

#include <singularitylib_export.h>

namespace Singularity
{
    enum class RenderQueue : uint32_t
    {
        Background = 1000,
        Geometry = 2000,
        AlphaTest = 2450,
        Transparent = 3000,
        Overlay = 4000
    };

    inline constexpr uint32_t kBackgroundQueue =
        static_cast<uint32_t>(RenderQueue::Background);
    inline constexpr uint32_t kGeometryQueue =
        static_cast<uint32_t>(RenderQueue::Geometry);
    inline constexpr uint32_t kAlphaTestQueue =
        static_cast<uint32_t>(RenderQueue::AlphaTest);
    inline constexpr uint32_t kTransparentQueue =
        static_cast<uint32_t>(RenderQueue::Transparent);
    inline constexpr uint32_t kOverlayQueue =
        static_cast<uint32_t>(RenderQueue::Overlay);

    [[nodiscard]] inline constexpr bool IsTransparentQueue(uint32_t queue) noexcept
    {
        return queue >= kTransparentQueue;
    }
}
