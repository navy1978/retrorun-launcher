#include "Application.h"

#include "config/ESSystemsParser.h"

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

bool Application::initialize(const std::string& systemsConfigPath)
{
    try {
        ESSystemsParser parser;
        systems_ = parser.parse(systemsConfigPath);
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << std::endl;
        return false;
    }

    printSystems();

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

void Application::printSystems() const
{
    std::cout << "RetroRun Launcher" << std::endl;
    std::cout << std::endl;
    std::cout << "Loaded " << systems_.size() << " systems" << std::endl;

    for (const System& system : systems_) {
        std::cout << std::endl;
        std::cout << "[" << system.name << "]" << std::endl;
        std::cout << "  Name: " << system.fullName << std::endl;
        std::cout << "  ROMs: " << system.path << std::endl;

        std::cout << "  Extensions:";
        for (const std::string& extension : system.extensions) {
            std::cout << " " << extension;
        }
        std::cout << std::endl;

        std::cout << "  Platform: " << system.platform << std::endl;
        std::cout << "  Theme: " << system.theme << std::endl;
    }
}
