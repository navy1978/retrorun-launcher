#include "platform/EventWait.h"
#include <iostream>
#include <stdexcept>

static void require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

static Uint32 pushWake(Uint32, void*)
{
    SDL_Event event{};
    event.type=SDL_CONTROLLERBUTTONDOWN;
    event.cbutton.button=SDL_CONTROLLER_BUTTON_A;
    SDL_PushEvent(&event);
    return 0;
}

int main()
{
    try {
        require(SDL_Init(SDL_INIT_EVENTS|SDL_INIT_TIMER)==0, "SDL initialization failed");
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {}
        const auto start=SDL_GetTicks();
        require(!waitLauncherEvent(&event, 1000, true), "Idle wait invented input");
        const auto elapsed=SDL_GetTicks()-start;
        require(elapsed>=40 && elapsed<500, "Standby must yield with a bounded wake interval");

        for (bool sleeping : {true, false}) {
            require(SDL_AddTimer(15, pushWake, nullptr)!=0, "Cannot schedule wake input");
            const auto deadline=SDL_GetTicks()+500;
            bool found=false;
            do {
                if (waitLauncherEvent(&event, 50, sleeping) && event.type==SDL_CONTROLLERBUTTONDOWN) {
                    require(event.cbutton.button==SDL_CONTROLLER_BUTTON_A, "Input payload changed");
                    found=true;
                }
            } while (!found && !SDL_TICKS_PASSED(SDL_GetTicks(),deadline));
            require(found, "Controller input arriving during wait was lost");
        }

        SDL_Event quit{};quit.type=SDL_QUIT;
        require(SDL_PushEvent(&quit)==1, "Cannot queue quit");
        require(waitLauncherEvent(&event, 1000, true) && event.type==SDL_QUIT,
                "Queued quit must remain available while asleep");
        const auto pollStart=SDL_GetTicks();
        require(!waitLauncherEvent(&event, 0, true), "Empty nonblocking poll invented input");
        require(SDL_GetTicks()-pollStart<100, "Nonblocking poll slept");
        SDL_Quit();
        std::cout<<"Bounded standby wait, delayed controller input, queued quit and nonblocking polling passed\n";
    } catch (const std::exception& error) {
        SDL_Quit();std::cerr<<error.what()<<'\n';return 1;
    }
}
