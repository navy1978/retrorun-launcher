#include "Application.h"
#include "config/ESSystemsParser.h"
#include "library/RomScanner.h"
#include "launch/GameLauncher.h"
#include "launch/SystemActions.h"
#include "platform/DisplayHandoff.h"
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include <chrono>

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
    scrapeJob_.stop();
    volumeFeedback_.close();
    volumeOverlay_.shutdown();
    shellView_.shutdown();
    infoMenu_.shutdown();
    optionsMenu_.shutdown();
    gameList_.shutdown();
    systemList_.shutdown();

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
        configuredSystems_ = parser.parse(systemsConfigPath);
        systemsConfigPath_ = std::filesystem::absolute(systemsConfigPath);

        configDirectory_ =
            std::filesystem::absolute(
                std::filesystem::path(systemsConfigPath))
                .parent_path();
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << std::endl;
        return false;
    }

    std::cout << "RetroRun Launcher" << std::endl;
    std::cout << "Loaded " << configuredSystems_.size()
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

    if (!systemList_.initialize() ||
        !gameList_.initialize() || !shellView_.initialize()) {
        return false;
    }

    const char* effects=SDL_getenv("RETRORUN_SYSTEM_ANIMATIONS");
    settings_.systemAnimations=effects && std::string(effects)=="1";
    try {
        settings_=LauncherSettings::load(configDirectory_/"launcher.xml",settings_.systemAnimations);
    } catch (const std::exception& error) {
        std::cerr << "Cannot load launcher settings: " << error.what() << std::endl;
    }
    systemList_.setAnimationsEnabled(settings_.systemAnimations);
    optionsMenu_.setAnimationsEnabled(settings_.systemAnimations);

    library_.setCacheDirectory(LibraryCache::defaultDirectory());
    volumeFeedback_.open(); // Optional; unsupported platforms use the stub.
    refreshSystems(false); // A normal restart must preserve valid disk snapshots.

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
    bootFramebufferCleared_ = false;
    return true;
}

void Application::destroyDisplay()
{
    volumeOverlay_.clearTextures();
    shellView_.clearTextures();
    systemList_.clearTextures();
    infoMenu_.clearTextures();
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
    while (running_) {
        const bool animating = infoMenu_.isScrolling() ||
            (!infoMenu_.isOpen() && !optionsMenu_.isOpen() &&
             navigation_.section() == Navigation::Section::Systems &&
             ((view_ == View::Games && gameList_.hasScrollingText()) ||
              (view_ == View::Systems && systemList_.isAnimating())));
        // Wait for input when static. The timeout also services status and scraper updates.
        processEvents(redraw_ || animating ? 0 : 100);
        if (!running_) break;
        update();
        if (redraw_ || animating) {
            const Uint32 started = SDL_GetTicks();
            render();
            redraw_ = false;
            // Cap rendering even on backends where vsync is unavailable.
            const Uint32 elapsed = SDL_GetTicks()-started;
            if (elapsed < 16) SDL_Delay(16-elapsed);
        }
    }
}

void Application::processEvents(int timeoutMs)
{
    SDL_Event event;
    bool available = timeoutMs > 0 ? SDL_WaitEventTimeout(&event, timeoutMs) : SDL_PollEvent(&event);
    while (running_ && available) {
        if (event.type == SDL_QUIT) {
            running_ = false;
        } else if (event.type == SDL_KEYDOWN && !event.key.repeat) {
            handleKey(event.key.keysym.sym);
            persistSelection();
            redraw_ = true;
        } else if (event.type == SDL_CONTROLLERBUTTONDOWN) {
            handleControllerButton(event.cbutton.button);
            persistSelection();
            redraw_ = true;
        } else if (event.type == SDL_WINDOWEVENT) {
            redraw_ = true;
        } else if (event.type == SDL_RENDER_DEVICE_RESET) {
            volumeOverlay_.clearTextures();
            infoMenu_.clearTextures();
            shellView_.clearTextures();
            systemList_.clearTextures();
            optionsMenu_.clearTextures();
            gameList_.clearArtworkCache();
            redraw_ = true;
        }
        available = SDL_PollEvent(&event);
    }
}

void Application::handleKey(SDL_Keycode key)
{
    if (optionsMenu_.page()==OptionsMenu::Page::Stopping) return;
    if (key == SDLK_F2 || key == SDLK_TAB) {
        if (infoMenu_.page()==InfoMenu::Page::QuickInfo) infoMenu_.close();
        else { optionsMenu_.close(); infoMenu_.openQuickInfo(); }
        return;
    }
    if (key == SDLK_F1) {
        infoMenu_.close();
        if (optionsMenu_.isOpen()) optionsMenu_.close();
        else optionsMenu_.openQuick();
        return;
    }
    if (infoMenu_.isOpen()) {
        if (key == SDLK_UP) infoMenu_.handle(InfoMenu::Action::Up);
        else if (key == SDLK_DOWN) infoMenu_.handle(InfoMenu::Action::Down);
        else if (key == SDLK_RETURN || key == SDLK_SPACE) infoMenu_.handle(InfoMenu::Action::Accept);
        else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) infoMenu_.handle(InfoMenu::Action::Back);
        return;
    }
    if (optionsMenu_.isOpen()) {
        if (key == SDLK_UP) handleMenuAction(OptionsMenu::Action::Up);
        else if (key == SDLK_DOWN) handleMenuAction(OptionsMenu::Action::Down);
        else if (key == SDLK_RETURN || key == SDLK_SPACE) handleMenuAction(OptionsMenu::Action::Accept);
        else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) handleMenuAction(OptionsMenu::Action::Back);
        return;
    }
    if (key == SDLK_PAGEUP) { navigation_.previous(); return; }
    if (key == SDLK_PAGEDOWN) { navigation_.next(); return; }
    if (navigation_.section() != Navigation::Section::Systems) {
        if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) navigation_.back();
        else if (navigation_.section() == Navigation::Section::Tools) {
            if (key == SDLK_UP) shellView_.previousTool();
            else if (key == SDLK_DOWN) shellView_.nextTool();
            else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                if (shellView_.selectedTool() == 0) optionsMenu_.open();
                else infoMenu_.open();
            }
        }
        return;
    }
    if (view_ == View::Systems) {
        if (key == SDLK_UP || key == SDLK_LEFT) {
            systemList_.previous();
        } else if (key == SDLK_DOWN || key == SDLK_RIGHT) {
            systemList_.next();
        } else if (
            key == SDLK_RETURN ||
            key == SDLK_SPACE) {
            selectSystem();
        }
    } else {
        if (key == SDLK_LEFT) {
            switchGameSystem(-1);
        } else if (key == SDLK_RIGHT) {
            switchGameSystem(1);
        } else if (key == SDLK_UP) {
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
    if (button == SDL_CONTROLLER_BUTTON_DPAD_LEFT) { handleKey(SDLK_LEFT); return; }
    if (button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) { handleKey(SDLK_RIGHT); return; }
    if (button == SDL_CONTROLLER_BUTTON_BACK) { handleKey(SDLK_F2); return; }
    if (button == SDL_CONTROLLER_BUTTON_START) {
        handleKey(SDLK_F1);
        return;
    }
    if (button == SDL_CONTROLLER_BUTTON_B) { handleKey(SDLK_ESCAPE); return; }
    if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) { handleKey(SDLK_PAGEUP); return; }
    if (button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) { handleKey(SDLK_PAGEDOWN); return; }
    if (navigation_.section() != Navigation::Section::Systems && !infoMenu_.isOpen() && !optionsMenu_.isOpen()) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) handleKey(SDLK_UP);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) handleKey(SDLK_DOWN);
        else if (button == SDL_CONTROLLER_BUTTON_A) handleKey(SDLK_RETURN);
        return;
    }
    if (infoMenu_.isOpen()) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) infoMenu_.handle(InfoMenu::Action::Up);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) infoMenu_.handle(InfoMenu::Action::Down);
        else if (button == SDL_CONTROLLER_BUTTON_A) infoMenu_.handle(InfoMenu::Action::Accept);
        return;
    }
    if (optionsMenu_.isOpen()) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) handleMenuAction(OptionsMenu::Action::Up);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) handleMenuAction(OptionsMenu::Action::Down);
        else if (button == SDL_CONTROLLER_BUTTON_A) handleMenuAction(OptionsMenu::Action::Accept);
        return;
    }
    if (view_ == View::Systems) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) {
            systemList_.previous();
        } else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
            systemList_.next();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_A) {
            selectSystem();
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
        }
    }
}

void Application::handleMenuAction(OptionsMenu::Action action)
{
    const auto request = optionsMenu_.handle(action);
    if (request == OptionsMenu::Request::None) return;
    if (request == OptionsMenu::Request::ToggleAnimations) {
        auto candidate=settings_;
        candidate.systemAnimations=!candidate.systemAnimations;
        try {
            candidate.save(configDirectory_/"launcher.xml");
            settings_=candidate;
            systemList_.setAnimationsEnabled(settings_.systemAnimations);
            optionsMenu_.setAnimationsEnabled(settings_.systemAnimations);
        } catch (const std::exception& error) {
            std::cerr << "Cannot save launcher settings: " << error.what() << std::endl;
            optionsMenu_.failed();
        }
        return;
    }
    if (request == OptionsMenu::Request::Refresh) { refreshSystems(); persistSelection(); return; }
    if (request == OptionsMenu::Request::CancelScrape) { scrapeJob_.cancel(); return; }
    if (request == OptionsMenu::Request::Scrape) {
        if (scrapeJob_.running()) { optionsMenu_.showScrape(scrapeJob_.message()); return; }
        const auto* selected=systemList_.selectedSystem();
        if (!selected) { optionsMenu_.failed(); return; }
        char* base=SDL_GetBasePath();
        const auto helper=std::filesystem::path(base ? base : ".")/"retrorun-scraper";
        SDL_free(base);
        const bool started=scrapeJob_.start(helper,systemsConfigPath_,selected->name);
        optionsMenu_.showScrape(scrapeJob_.message());
        if (!started) optionsMenu_.updateScrape(scrapeJob_.message(),false);
        return;
    }
    persistSelection();
    render();
    if (request == OptionsMenu::Request::RestartLauncher) {
        if (!session_) { optionsMenu_.failed(); return; }
        const System* system = systemList_.selectedSystem();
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

void Application::refreshSystems(bool invalidateCache)
{
    rememberGameSelection();
    const auto* selected = systemList_.selectedSystem();
    const std::string system = selected ? selected->name : "";
    const auto* game = view_ == View::Games ? gameList_.selectedGame() : nullptr;
    const std::string rom = game ? game->path : "";
    gameList_.setContent(nullptr, {});
    library_.clear(invalidateCache);
    systems_ = configuredSystems_;
    systems_.erase(std::remove_if(systems_.begin(),systems_.end(),[&](const System& item) {
        return !RomScanner::hasGames(item,configDirectory_);
    }),systems_.end());
    systemList_.setSystems(&systems_);
    view_ = View::Systems;
    if (!system.empty() && systemList_.selectSystem(system) && !rom.empty()) {
        selectSystem(); gameList_.selectGame(rom);
    }
    std::cout << "Visible systems: " << systems_.size() << "/" << configuredSystems_.size() << std::endl;
}

void Application::selectSystem()
{
    const System* system =
        systemList_.selectedSystem();

    if (!system) return;

    rememberGameSelection();

    const auto started = std::chrono::steady_clock::now();
    auto games = library_.games(*system, configDirectory_);
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-started).count();

    std::cout
        << "[" << system->name << "] Found "
        << games->size() << " games (" << library_.lastLoadSource() << ", "
        << elapsed / 1000.0 << " ms)"
        << std::endl;

    gameList_.setSharedContent(
        system, std::move(games));

    const auto saved = gameSelections_.find(system->name);
    const auto* current = gameList_.selectedGame();
    if (saved != gameSelections_.end() && (!current || current->path != saved->second))
        gameList_.selectGame(saved->second); // Missing/deleted ROM: keep the first item.

    view_ = View::Games;
}

void Application::rememberGameSelection()
{
    const auto* system = gameList_.system();
    const auto* game = gameList_.selectedGame();
    if (system && game) gameSelections_[system->name] = game->path;
}

void Application::switchGameSystem(int direction)
{
    if (systems_.size() < 2) return;
    if (direction < 0) systemList_.previous();
    else systemList_.next();
    selectSystem();
}

void Application::selectGame()
{
    const Game* game = gameList_.selectedGame();
    const System* system = systemList_.selectedSystem();

    if (!game || !system) return;

    launchGame(*system, *game);
}

void Application::restoreSelection(const std::string& system, const std::string& rom)
{
    if (!systemList_.selectSystem(system)) {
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
    const System* system = systemList_.selectedSystem();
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
    if (scrapeJob_.running()) scrapeJob_.stop();
    LaunchRequest request;
    try {
        request = GameLauncher().prepare(system, game, configDirectory_);
        if (session_) {
            // Validate and copy all arguments while the UI is still usable.
            pendingSession_ = session_->prepare(request, system.name, game.path);
            SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
            SDL_RenderClear(renderer_);
            SDL_RenderPresent(renderer_);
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

void Application::update()
{
    const Uint32 now=SDL_GetTicks();
    if (const auto volume = volumeFeedback_.takeLatest()) {
        volumeOverlay_.show(*volume,now);
        redraw_ = true;
    }
    if (volumeOverlay_.update(now)) redraw_ = true;
    if (scrapeJob_.running() && now-scrapePolled_ >= 100) {
        scrapePolled_=now;
        if (scrapeJob_.poll()) {
            redraw_ = true;
            optionsMenu_.updateScrape(scrapeJob_.message(),scrapeJob_.running());
            if (!scrapeJob_.running()) refreshSystems();
        }
    }
    if (infoMenu_.update(now)) redraw_=true;
    if (optionsMenu_.isOpen() || infoMenu_.isOpen()) return;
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

    if (navigation_.section() != Navigation::Section::Systems) {
        shellView_.renderSection(renderer_, width, height, navigation_.section());
    } else if (view_ == View::Systems) {
        systemList_.render(
            renderer_, width, height);
    } else {
        gameList_.render(
            renderer_, width, height);
    }

    shellView_.renderNavigation(renderer_, width, height, navigation_.section());
    if (infoMenu_.isOpen() || optionsMenu_.isOpen()) {
        SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_,0,0,0,220);
        SDL_Rect shade{0,0,width,height}; SDL_RenderFillRect(renderer_,&shade);
        SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_NONE);
        if (infoMenu_.isOpen()) infoMenu_.render(renderer_,width,height);
        else optionsMenu_.render(renderer_,width,height);
    }
    volumeOverlay_.render(renderer_,width,height);
    SDL_RenderPresent(renderer_);
    if (!bootFramebufferCleared_) {
        bootFramebufferCleared_ = true;
        if (!clearBootFramebuffer(SDL_GetCurrentVideoDriver()))
            std::cerr << "Cannot clear boot framebuffer for display handoff." << std::endl;
    }
}
