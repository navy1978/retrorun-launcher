#pragma once
#include "TextRenderer.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <string>
#include <vector>

class InfoMenu {
public:
    enum class Action { Up, Down, Accept, Back };
    enum class Page { Closed, Menu, Info, Credits };
    ~InfoMenu() { shutdown(); }
    void open();
    void close();
    void handle(Action action);
    bool isOpen() const { return page_ != Page::Closed; }
    bool isScrolling() const { return page_ == Page::Credits; }
    Page page() const { return page_; }
    bool fastScrolling() const { return fast_; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    struct Line { SDL_Texture* texture=nullptr; int width=0,height=0,y=0; };
    void loadContent();
    void prepareBody(SDL_Renderer* renderer,int width);
    Page page_=Page::Closed;
    int selected_=0;
    TTF_Font* font_=nullptr;
    bool fontAttempted_=false,fast_=false;
    std::array<CenteredText,5> labels_;
    std::vector<std::string> content_;
    std::vector<Line> body_;
    int bodyWidth_=0,bodyHeight_=0;
    double position_=0;
    Uint32 lastTick_=0;
};
