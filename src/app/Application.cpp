#include "Application.h"
#include "config/ESSystemsParser.h"
#include "library/RomScanner.h"
#include "launch/GameLauncher.h"
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <iostream>
#include <filesystem>

Application::Application()
    : window_(nullptr),
      renderer_(nullptr),
      controller_(nullptr),
      running_(false),
      view_(View::Systems)
{
}

Application::~Application()
{
    gameList_.shutdown();
    carousel_.shutdown();

    if (controller_) {
        SDL_GameControllerClose(controller_);
        controller_ = nullptr;
    }

    destroyDisplay();

    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
}

bool Application::initialize(
    const std::string& systemsConfigPath)
{
    try {
        ESSystemsParser parser;
        systems_ = parser.parse(systemsConfigPath);

        configDirectory_ =
            std::filesystem::absolute(
                std::filesystem::path(systemsConfigPath))
                .parent_path();
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << std::endl;
        return false;
    }

    std::cout << "RetroRun Launcher" << std::endl;
    std::cout << "Loaded " << systems_.size()
              << " systems" << std::endl;

    if (SDL_Init(
            SDL_INIT_VIDEO |
            SDL_INIT_GAMECONTROLLER) != 0) {
        std::cerr << "SDL_Init failed: "
                  << SDL_GetError() << std::endl;
        return false;
    }

    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) == 0) {
        std::cerr << "IMG_Init failed: "
                  << IMG_GetError() << std::endl;
        return false;
    }

    if (TTF_Init() != 0) {
        std::cerr << "TTF_Init failed: "
                  << TTF_GetError() << std::endl;
        return false;
    }

    if (!createDisplay()) return false;

    if (!carousel_.initialize() ||
        !gameList_.initialize()) {
        return false;
    }

    carousel_.setSystems(&systems_);

    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller_ = SDL_GameControllerOpen(i);
            if (controller_) break;
        }
    }

    running_ = true;
    return true;
}

bool Application::createDisplay()
{
    window_ = SDL_CreateWindow(
        "RetroRun Launcher",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        960,
        544,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);

    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << std::endl;
        return false;
    }

    renderer_ = SDL_CreateRenderer(
        window_,
        -1,
        SDL_RENDERER_ACCELERATED |
        SDL_RENDERER_PRESENTVSYNC);

    if (!renderer_) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << std::endl;
        return false;
    }

    int width = 0, height = 0;
    SDL_GetRendererOutputSize(renderer_, &width, &height);
    std::cout << "Display ready: " << SDL_GetCurrentVideoDriver()
              << " " << width << "x" << height << std::endl;
    return true;
}

void Application::destroyDisplay()
{
    gameList_.clearArtworkCache();
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
}

void Application::run()
{
    Uint64 previous = SDL_GetPerformanceCounter();

    while (running_) {
        const Uint64 current =
            SDL_GetPerformanceCounter();

        const float deltaSeconds =
            static_cast<float>(current - previous) /
            static_cast<float>(
                SDL_GetPerformanceFrequency());

        previous = current;

        processEvents();
        if (!running_) break;
        update(deltaSeconds);
        render();
    }
}

void Application::processEvents()
{
    SDL_Event event;

    while (running_ && SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            running_ = false;
        } else if (
            event.type == SDL_KEYDOWN &&
            !event.key.repeat) {
            handleKey(event.key.keysym.sym);
        } else if (
            event.type == SDL_CONTROLLERBUTTONDOWN) {
            handleControllerButton(
                event.cbutton.button);
        }
    }
}

void Application::handleKey(SDL_Keycode key)
{
    if (view_ == View::Systems) {
        if (key == SDLK_LEFT) {
            carousel_.previous();
        } else if (key == SDLK_RIGHT) {
            carousel_.next();
        } else if (
            key == SDLK_RETURN ||
            key == SDLK_SPACE) {
            selectSystem();
        } else if (key == SDLK_ESCAPE) {
            running_ = false;
        }
    } else {
        if (key == SDLK_UP) {
            gameList_.previous();
        } else if (key == SDLK_DOWN) {
            gameList_.next();
        } else if (
            key == SDLK_RETURN ||
            key == SDLK_SPACE) {
            selectGame();
        } else if (
            key == SDLK_ESCAPE ||
            key == SDLK_BACKSPACE) {
            goBack();
        }
    }
}

void Application::handleControllerButton(Uint8 button)
{
    if (view_ == View::Systems) {
        if (button ==
            SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
            carousel_.previous();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
            carousel_.next();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_A) {
            selectSystem();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_B) {
            running_ = false;
        }
    } else {
        if (button ==
            SDL_CONTROLLER_BUTTON_DPAD_UP) {
            gameList_.previous();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
            gameList_.next();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_A) {
            selectGame();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_B) {
            goBack();
        }
    }
}

void Application::selectSystem()
{
    const System* system =
        carousel_.selectedSystem();

    if (!system) return;

    RomScanner scanner;
    auto games =
        scanner.scan(*system, configDirectory_);

    std::cout
        << "[" << system->name << "] Found "
        << games.size() << " games"
        << std::endl;

    gameList_.setContent(
        system, std::move(games));

    view_ = View::Games;
}

void Application::selectGame()
{
    const Game* game = gameList_.selectedGame();
    const System* system = carousel_.selectedSystem();

    if (!game || !system) return;

    launchGame(*system, *game);
}

bool Application::launchGame(const System& system, const Game& game)
{
    LaunchRequest request;
    try {
        request = GameLauncher().prepare(system, game, configDirectory_);
    } catch (const std::exception& exception) {
        std::cerr << "Cannot launch " << game.name << ": "
                  << exception.what() << std::endl;
        return false;
    }

    std::cout << "Launching: " << game.name << std::endl;
    for (const auto& argument : request.arguments)
        std::cout << "  argv: " << argument << std::endl;

    const char* driver = SDL_GetCurrentVideoDriver();
    const bool releaseVideo = driver && SDL_strcasecmp(driver, "kmsdrm") == 0;
    if (releaseVideo) {
        // Hiding a KMS window does not release its scanout/DRM state. Keep
        // library data and fonts alive, but release renderer-owned resources.
        destroyDisplay();
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        std::cout << "KMS display released for game." << std::endl;
    } else {
        SDL_HideWindow(window_);
    }
    const LaunchResult result = GameLauncher().launch(request);
    if (releaseVideo) {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0 || !createDisplay()) {
            std::cerr << "Cannot restore launcher display: " << SDL_GetError() << std::endl;
            running_ = false;
            return false;
        }
    }
    SDL_ShowWindow(window_);
    SDL_RaiseWindow(window_);
    SDL_PumpEvents();
    // Input buffered while the emulator owned focus must not relaunch a game
    // or navigate away on return. Preserve quit and device events.
    SDL_FlushEvents(SDL_KEYDOWN, SDL_KEYUP);
    SDL_FlushEvents(SDL_CONTROLLERAXISMOTION, SDL_CONTROLLERBUTTONUP);

    if (!result.error.empty()) {
        std::cerr << "Launch failed: " << result.error << std::endl;
    } else if (result.signal) {
        std::cerr << "Game terminated by signal " << result.signal << std::endl;
    } else {
        std::cout << "Game exited with status " << result.exitCode << std::endl;
    }
    std::cout << "Returned to RetroRun Launcher." << std::endl;
    return result.succeeded();
}

void Application::goBack()
{
    view_ = View::Systems;
}

void Application::update(float deltaSeconds)
{
    if (view_ == View::Systems) {
        carousel_.update(deltaSeconds);
    }
}

void Application::render()
{
    int width = 0;
    int height = 0;

    SDL_GetRendererOutputSize(
        renderer_, &width, &height);

    SDL_SetRenderDrawColor(
        renderer_, 18, 18, 22, 255);

    SDL_RenderClear(renderer_);

    if (view_ == View::Systems) {
        carousel_.render(
            renderer_, width, height);
    } else {
        gameList_.render(
            renderer_, width, height);
    }

    SDL_RenderPresent(renderer_);
}
