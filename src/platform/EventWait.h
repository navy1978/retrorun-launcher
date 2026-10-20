#pragma once

#include <SDL.h>
#include <algorithm>

// KMSDRM's SDL2 wait fallback pumps devices every millisecond. While the
// display is off, keep using SDL's input queue but check it at most every 50 ms.
// No input grabs, extra threads or second controller backend are needed.
inline bool waitLauncherEvent(SDL_Event* event, int timeoutMs, bool displaySleeping)
{
    if (timeoutMs <= 0) return SDL_PollEvent(event) != 0;
    if (!displaySleeping) return SDL_WaitEventTimeout(event, timeoutMs) != 0;
    if (SDL_PollEvent(event)) return true;
    SDL_Delay(static_cast<Uint32>(std::min(timeoutMs, 50)));
    return SDL_PollEvent(event) != 0;
}
