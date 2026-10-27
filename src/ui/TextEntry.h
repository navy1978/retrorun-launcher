#pragma once
#include "TextRenderer.h"
#include <array>
#include <string>
#include <SDL.h>
#include <SDL_ttf.h>

// Controller-first text entry shared by Search and Wi-Fi. Existing SDL input
// routes events here only while this modal owns them; no extra controller loop.
class TextEntry {
public:
    enum class Result { None,Changed,Accept,Cancel };
    ~TextEntry(){shutdown();}
    void open(std::string title,std::string value={},bool secret=false,std::size_t maximumLength=128);
    void close();
    bool isOpen()const{return open_;}
    const std::string& value()const{return value_;}
    Result key(SDL_Keycode key);
    bool text(const char* text);
    void render(SDL_Renderer* renderer,int width,int height);
    void setThemeColors(const ThemeColors& colors){colors_=colors;clearTextures();}
    void clearTextures();
    void shutdown();
private:
    std::string title_,value_;
    bool open_=false,secret_=false,reveal_=false,upper_=false,symbols_=false;
    int selected_=0;
    std::size_t maximumLength_=128,cursor_=0;
    std::string preview_;
    int previewWidth_=-1;
    TTF_Font* font_=nullptr;
    ThemeColors colors_=defaultThemeColors;
    std::array<CenteredText,56> text_;
};
