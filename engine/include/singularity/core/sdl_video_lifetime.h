#pragma once

#include <atomic>
#include <cstdint>
#include <stdexcept>
#include <string>

#include <SDL3/SDL.h>

namespace Singularity
{
    class SdlVideoLifetime
    {
    public:
        SdlVideoLifetime()
        {
            if (s_count.fetch_add(1) == 0)
            {
                if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
                {
                    s_count.fetch_sub(1);
                    throw std::runtime_error(std::string("Failed to initialize SDL3 video: ") + SDL_GetError());
                }
            }
        }

        ~SdlVideoLifetime()
        {
            if (s_count.fetch_sub(1) == 1)
                SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }

        SdlVideoLifetime(const SdlVideoLifetime&) = delete;
        SdlVideoLifetime& operator=(const SdlVideoLifetime&) = delete;
    private:
        static inline std::atomic<uint32_t> s_count{0};
    };
}