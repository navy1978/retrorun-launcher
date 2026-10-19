#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <string>

class OptionsMenu {
public:
    enum class Action { Up, Down, Accept, Back };
    enum class Page { Closed, Options, Confirm, Stopping, Error, Scraping, Result, Restart };
    enum class Request { None, RestartLauncher, Reboot, PowerOff, Scrape, Refresh, CancelScrape, ToggleAnimations };
    ~OptionsMenu() { shutdown(); }
    void open();
    void close();
    void openQuick();
    Request handle(Action action); // Restart, power and scrape actions require confirmation.
    bool isOpen() const { return page_ != Page::Closed; }
    Page page() const { return page_; }
    void stopping() { page_ = Page::Stopping; }
    void failed() { page_ = Page::Error; }
    void showScrape(const std::string& message);
    void updateScrape(const std::string& message, bool running);
    void setAnimationsEnabled(bool enabled) { animationsEnabled_=enabled; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    void text(SDL_Renderer* renderer, int label, int x, int y, int maxWidth);
    Page page_ = Page::Closed;
    int selected_ = 0;
    Request pending_ = Request::None;
    TTF_Font* font_ = nullptr;
    bool fontAttempted_ = false;
    std::array<SDL_Texture*, 26> textures_{};
    bool animationsEnabled_ = false;
    bool quick_ = false;
    SDL_Texture* progressTexture_ = nullptr;
    std::string progress_;
};
