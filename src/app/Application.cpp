#include "Application.h"

#include <iostream>

Application::Application()
    : window_(nullptr),
      renderer_(nullptr),
      running_(false)
{
}

Application::~Application()
{
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
    }

    if (window_) {
        SDL_DestroyWindow(window_);
    }

    SDL_Quit();
}

bool Application::initialize()
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        std::cerr << "SDL_Init failed: "
                  << SDL_GetError()
                  << std::endl;
        return false;
    }

    window_ = SDL_CreateWindow(
        "RetroRun Launcher",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        960,
        544,
        SDL_WINDOW_SHOWN
    );

    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: "
                  << SDL_GetError()
                  << std::endl;
        return false;
    }

    renderer_ = SDL_CreateRenderer(
        window_,
        -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );

    if (!renderer_) {
        std::cerr << "SDL_CreateRenderer failed: "
                  << SDL_GetError()
                  << std::endl;
        return false;
    }

    running_ = true;
    return true;
}

void Application::run()
{
    while (running_) {
        processEvents();
        update();
        render();
    }
}

void Application::processEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            running_ = false;
        }

        if (event.type == SDL_KEYDOWN &&
            event.key.keysym.sym == SDLK_ESCAPE) {
            running_ = false;
        }
    }
}

void Application::update()
{
}

void Application::render()
{
    SDL_SetRenderDrawColor(renderer_, 18, 18, 22, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderPresent(renderer_);
}
