#include "Application.h"

#include "config/ESSystemsParser.h"

#include <SDL_ttf.h>

#include <iostream>

Application::Application()
    : window_(nullptr),
      renderer_(nullptr),
      controller_(nullptr),
      running_(false)
{
}

Application::~Application()
{
    if (controller_) {
        SDL_GameControllerClose(controller_);
    }

    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
    }

    if (window_) {
        SDL_DestroyWindow(window_);
    }

    TTF_Quit();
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

    std::cout << "RetroRun Launcher" << std::endl;
    std::cout << "Loaded " << systems_.size() << " systems" << std::endl;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << std::endl;
        return false;
    }

    if (TTF_Init() != 0) {
        std::cerr << "TTF_Init failed: " << TTF_GetError() << std::endl;
        return false;
    }

    window_ = SDL_CreateWindow(
        "RetroRun Launcher",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        960,
        544,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );

    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << std::endl;
        return false;
    }

    renderer_ = SDL_CreateRenderer(
        window_,
        -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );

    if (!renderer_) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << std::endl;
        return false;
    }

    if (!carousel_.initialize()) {
        return false;
    }

    carousel_.setSystems(&systems_);

    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller_ = SDL_GameControllerOpen(i);
            if (controller_) {
                std::cout << "Controller: "
                          << SDL_GameControllerName(controller_)
                          << std::endl;
                break;
            }
        }
    }

    running_ = true;
    return true;
}

void Application::run()
{
    Uint64 previousCounter = SDL_GetPerformanceCounter();

    while (running_) {
        const Uint64 currentCounter = SDL_GetPerformanceCounter();
        const float deltaSeconds =
            static_cast<float>(currentCounter - previousCounter) /
            static_cast<float>(SDL_GetPerformanceFrequency());

        previousCounter = currentCounter;

        processEvents();
        update(deltaSeconds);
        render();
    }
}

void Application::processEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            running_ = false;
            break;

        case SDL_KEYDOWN:
            if (event.key.repeat == 0) {
                handleKey(event.key.keysym.sym);
            }
            break;

        case SDL_CONTROLLERBUTTONDOWN:
            handleControllerButton(event.cbutton.button);
            break;

        case SDL_CONTROLLERDEVICEADDED:
            if (!controller_ && SDL_IsGameController(event.cdevice.which)) {
                controller_ = SDL_GameControllerOpen(event.cdevice.which);
            }
            break;

        case SDL_CONTROLLERDEVICEREMOVED:
            if (controller_ &&
                SDL_JoystickInstanceID(
                    SDL_GameControllerGetJoystick(controller_)
                ) == event.cdevice.which) {
                SDL_GameControllerClose(controller_);
                controller_ = nullptr;
            }
            break;

        default:
            break;
        }
    }
}

void Application::handleKey(SDL_Keycode key)
{
    switch (key) {
    case SDLK_LEFT:
        carousel_.previous();
        break;

    case SDLK_RIGHT:
        carousel_.next();
        break;

    case SDLK_ESCAPE:
        running_ = false;
        break;

    case SDLK_RETURN:
    case SDLK_SPACE:
        std::cout << "System selected" << std::endl;
        break;

    default:
        break;
    }
}

void Application::handleControllerButton(Uint8 button)
{
    switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
        carousel_.previous();
        break;

    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
        carousel_.next();
        break;

    case SDL_CONTROLLER_BUTTON_A:
        std::cout << "System selected" << std::endl;
        break;

    case SDL_CONTROLLER_BUTTON_B:
        running_ = false;
        break;

    default:
        break;
    }
}

void Application::update(float deltaSeconds)
{
    carousel_.update(deltaSeconds);
}

void Application::render()
{
    int width = 0;
    int height = 0;
    SDL_GetRendererOutputSize(renderer_, &width, &height);

    SDL_SetRenderDrawColor(renderer_, 18, 18, 22, 255);
    SDL_RenderClear(renderer_);

    carousel_.render(renderer_, width, height);

    SDL_RenderPresent(renderer_);
}
