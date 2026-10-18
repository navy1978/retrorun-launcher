#include "Application.h"
#include "config/ESSystemsParser.h"
#include "library/RomScanner.h"
#include "launch/GameLauncher.h"
#include "launch/SystemActions.h"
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
    optionsMenu_.shutdown();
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
    optionsMenu_.clearTextures();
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
            persistSelection();
        } else if (
            event.type == SDL_CONTROLLERBUTTONDOWN) {
            handleControllerButton(
                event.cbutton.button);
            persistSelection();
        }
    }
}

void Application::handleKey(SDL_Keycode key)
{
    if (key == SDLK_F1) {
        if (optionsMenu_.isOpen()) optionsMenu_.close();
        else optionsMenu_.open();
        return;
    }
    if (optionsMenu_.isOpen()) {
        if (key == SDLK_UP) handleMenuAction(OptionsMenu::Action::Up);
        else if (key == SDLK_DOWN) handleMenuAction(OptionsMenu::Action::Down);
        else if (key == SDLK_RETURN || key == SDLK_SPACE) handleMenuAction(OptionsMenu::Action::Accept);
        else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) handleMenuAction(OptionsMenu::Action::Back);
        return;
    }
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
    if (button == SDL_CONTROLLER_BUTTON_START) {
        handleKey(SDLK_F1);
        return;
    }
    if (optionsMenu_.isOpen()) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) handleMenuAction(OptionsMenu::Action::Up);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) handleMenuAction(OptionsMenu::Action::Down);
        else if (button == SDL_CONTROLLER_BUTTON_A) handleMenuAction(OptionsMenu::Action::Accept);
        else if (button == SDL_CONTROLLER_BUTTON_B) handleMenuAction(OptionsMenu::Action::Back);
        return;
    }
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

void Application::handleMenuAction(OptionsMenu::Action action)
{
    const auto request = optionsMenu_.handle(action);
    if (request == OptionsMenu::Request::None) return;
    persistSelection();
    render();
    if (request == OptionsMenu::Request::RestartLauncher) {
        if (!session_) { optionsMenu_.failed(); return; }
        const System* system = carousel_.selectedSystem();
        const Game* game = view_ == View::Games ? gameList_.selectedGame() : nullptr;
        pendingSession_ = session_->prepareRestart(system ? system->name : "", game ? game->path : "");
        running_ = false; // Destroy SDL resources before exec, as for a game session.
        return;
    }
    const LaunchResult result = request == OptionsMenu::Request::Reboot
        ? requestSystemReboot() : requestSystemPowerOff();
    if (!result.succeeded()) {
        std::cerr << "System action failed: " << result.error
                  << " (exit " << result.exitCode << ")" << std::endl;
        optionsMenu_.failed();
    }
    // Keep the UI alive until systemd stops it; exiting would trigger Restart=always.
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

void Application::restoreSelection(const std::string& system, const std::string& rom)
{
    if (!carousel_.selectSystem(system)) {
        std::cerr << "Resume system no longer available: " << system << std::endl;
        return;
    }
    if (!rom.empty()) {
        selectSystem(); // Reload this system only after a full process restart.
        if (!gameList_.selectGame(rom))
            std::cerr << "Resume ROM no longer available: " << rom << std::endl;
    }
    render();
    const Game* selected = gameList_.selectedGame();
    std::cout << "Resumed system " << system << ", game "
              << (selected ? selected->path : "<none>") << std::endl;
    persistSelection();
}

void Application::persistSelection()
{
    if (!session_) return;
    const System* system = carousel_.selectedSystem();
    if (!system) return;
    const Game* game = view_ == View::Games ? gameList_.selectedGame() : nullptr;
    LauncherSelection selection{system->name, game ? game->path : std::string{}};
    if (savedSelection_ && savedSelection_->system == selection.system &&
        savedSelection_->rom == selection.rom) return;
    try {
        session_->saveSelection(selection);
        savedSelection_ = std::move(selection);
    } catch (const std::exception& error) {
        std::cerr << "Selection checkpoint: " << error.what() << std::endl;
    }
}

bool Application::launchGame(const System& system, const Game& game)
{
    LaunchRequest request;
    try {
        request = GameLauncher().prepare(system, game, configDirectory_);
        if (session_) {
            // Validate and copy all arguments while the UI is still usable.
            pendingSession_ = session_->prepare(request, system.name, game.path);
            running_ = false;
            std::cout << "Releasing launcher process for " << game.name << std::endl;
            return true;
        }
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
    if (optionsMenu_.isOpen()) return;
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

    if (optionsMenu_.isOpen()) {
        optionsMenu_.render(renderer_, width, height);
    } else if (view_ == View::Systems) {
        carousel_.render(
            renderer_, width, height);
    } else {
        gameList_.render(
            renderer_, width, height);
    }

    SDL_RenderPresent(renderer_);
}
