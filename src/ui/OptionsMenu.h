#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>

class OptionsMenu {
public:
    enum class Action { Up, Down, Accept, Back };
    enum class Page { Closed, Options, Confirm, Stopping, Error };
    enum class Request { None, RestartLauncher, Reboot, PowerOff };
    ~OptionsMenu() { shutdown(); }
    void open();
    void close();
    Request handle(Action action); // Actions require explicit confirmation.
    bool isOpen() const { return page_ != Page::Closed; }
    Page page() const { return page_; }
    void stopping() { page_ = Page::Stopping; }
    void failed() { page_ = Page::Error; }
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
    std::array<SDL_Texture*, 14> textures_{};
};
