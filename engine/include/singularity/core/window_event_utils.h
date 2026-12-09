#pragma once

#include <SDL3/SDL_events.h>

namespace Singularity
{
    inline bool TryGetEventWindowID(const SDL_Event& event, SDL_WindowID& outID)
    {
        if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST)
        {
            outID = event.window.windowID;
            return true;
        }

        switch (event.type)
        {
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP:
                outID = event.key.windowID;
                return true;
            case SDL_EVENT_TEXT_INPUT:
                outID = event.text.windowID;
                return true;
            case SDL_EVENT_TEXT_EDITING:
                outID = event.edit.windowID;
                return true;
            case SDL_EVENT_TEXT_EDITING_CANDIDATES:
                outID = event.edit_candidates.windowID;
                return true;
            case SDL_EVENT_MOUSE_MOTION:
                outID = event.motion.windowID;
                return true;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                outID = event.button.windowID;
                return true;
            case SDL_EVENT_MOUSE_WHEEL:
                outID = event.wheel.windowID;
                return true;
            default:
                return false;
        }
    }
}