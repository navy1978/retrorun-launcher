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
    enum class Page { Closed, Menu, Info, Credits, QuickInfo };
    ~InfoMenu() { shutdown(); }
    void open();
    void close();
    void openQuickInfo();
    bool update(Uint32 now);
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
    const std::vector<std::string>& staticInformation();
    void clearBodyTextures();
    void prepareBody(SDL_Renderer* renderer,int width);
    Page page_=Page::Closed;
    int selected_=0;
    TTF_Font* font_=nullptr;
    TTF_Font* quickFont_=nullptr;
    bool quickFontAttempted_=false;
    bool fontAttempted_=false,fast_=false;
    std::array<CenteredText,5> labels_;
    std::array<CenteredText,8> quickText_;
    std::array<SDL_Texture*,4> quickIcons_{};
    bool iconsAttempted_=false;
    std::vector<std::string> content_;
    std::vector<std::string> staticInfo_;
    Uint32 sampled_=0;
    bool sampledOnce_=false;
    std::vector<Line> body_;
    int bodyWidth_=0,bodyHeight_=0;
    double position_=0;
    Uint32 lastTick_=0;
};
