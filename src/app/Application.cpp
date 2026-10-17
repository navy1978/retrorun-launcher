#include "Application.h"
#include "config/ESSystemsParser.h"
#include "library/RomScanner.h"
#include <SDL_ttf.h>
#include <iostream>

Application::Application()
    : window_(nullptr), renderer_(nullptr), controller_(nullptr),
      running_(false), view_(View::Systems) {}

Application::~Application()
{
    if (controller_) SDL_GameControllerClose(controller_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    TTF_Quit();
    SDL_Quit();
}

bool Application::initialize(const std::string& systemsConfigPath)
{
    try {
        ESSystemsParser parser;
        systems_ = parser.parse(systemsConfigPath);
        configDirectory_ = std::filesystem::absolute(
            std::filesystem::path(systemsConfigPath)).parent_path();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return false;
    }

    std::cout << "RetroRun Launcher\nLoaded " << systems_.size()
              << " systems" << std::endl;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return false;
    if (TTF_Init() != 0) return false;

    window_ = SDL_CreateWindow("RetroRun Launcher",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 544,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!window_) return false;

    renderer_ = SDL_CreateRenderer(window_, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) return false;

    if (!carousel_.initialize() || !gameList_.initialize()) return false;
    carousel_.setSystems(&systems_);

    for (int i=0; i<SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller_ = SDL_GameControllerOpen(i);
            if (controller_) break;
        }
    }

    running_ = true;
    return true;
}

void Application::run()
{
    Uint64 previous = SDL_GetPerformanceCounter();
    while (running_) {
        const Uint64 current = SDL_GetPerformanceCounter();
        const float dt = static_cast<float>(current-previous) /
                         static_cast<float>(SDL_GetPerformanceFrequency());
        previous = current;
        processEvents();
        update(dt);
        render();
    }
}

void Application::processEvents()
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) running_ = false;
        else if (e.type == SDL_KEYDOWN && !e.key.repeat)
            handleKey(e.key.keysym.sym);
        else if (e.type == SDL_CONTROLLERBUTTONDOWN)
            handleControllerButton(e.cbutton.button);
    }
}

void Application::handleKey(SDL_Keycode key)
{
    if (view_ == View::Systems) {
        if (key == SDLK_LEFT) carousel_.previous();
        else if (key == SDLK_RIGHT) carousel_.next();
        else if (key == SDLK_RETURN || key == SDLK_SPACE) selectSystem();
        else if (key == SDLK_ESCAPE) running_ = false;
    } else {
        if (key == SDLK_UP) gameList_.previous();
        else if (key == SDLK_DOWN) gameList_.next();
        else if (key == SDLK_RETURN || key == SDLK_SPACE) selectGame();
        else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) goBack();
    }
}

void Application::handleControllerButton(Uint8 b)
{
    if (view_ == View::Systems) {
        if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) carousel_.previous();
        else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) carousel_.next();
        else if (b == SDL_CONTROLLER_BUTTON_A) selectSystem();
        else if (b == SDL_CONTROLLER_BUTTON_B) running_ = false;
    } else {
        if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) gameList_.previous();
        else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) gameList_.next();
        else if (b == SDL_CONTROLLER_BUTTON_A) selectGame();
        else if (b == SDL_CONTROLLER_BUTTON_B) goBack();
    }
}

void Application::selectSystem()
{
    const System* system = carousel_.selectedSystem();
    if (!system) return;

    RomScanner scanner;
    auto games = scanner.scan(*system, configDirectory_);
    std::cout << "[" << system->name << "] Found "
              << games.size() << " games" << std::endl;

    gameList_.setContent(system, std::move(games));
    view_ = View::Games;
}

void Application::selectGame()
{
    const Game* game = gameList_.selectedGame();
    if (!game) return;

    // RetroRun launching will be implemented in a later step.
    std::cout << "Selected game: " << game->name
              << "\nPath: " << game->path << std::endl;
}

void Application::goBack()
{
    view_ = View::Systems;
}

void Application::update(float dt)
{
    if (view_ == View::Systems) carousel_.update(dt);
}

void Application::render()
{
    int w=0, h=0;
    SDL_GetRendererOutputSize(renderer_, &w, &h);
    SDL_SetRenderDrawColor(renderer_, 18, 18, 22, 255);
    SDL_RenderClear(renderer_);

    if (view_ == View::Systems) carousel_.render(renderer_, w, h);
    else gameList_.render(renderer_, w, h);

    SDL_RenderPresent(renderer_);
}
