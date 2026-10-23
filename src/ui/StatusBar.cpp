#include "ThemeFont.h"
#include "UiStyle.h"
#include "StatusBar.h"
#include "ThemeAssets.h"
#include <SDL_image.h>
#include <ctime>
#include <filesystem>
#include <algorithm>

bool StatusBar::initialize()
{
    for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
        if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path,UiStyle::log);
        if (font_) return true;
    }
    return false;
}

bool StatusBar::update(Uint32 now)
{
    bool changed = first_;
    if (first_ || now-sampled_ >= 5000) {
        sampled_ = now;
        status_ = readDeviceStatus();
        battery_ = status_.batteryPercent < 0 ? "--%" : std::to_string(status_.batteryPercent)+"%";
        if (status_.charging) battery_ += " +";
        wifi_ = status_.wifiAddress.empty() ? "Offline" : status_.wifiAddress;
    }
    if (first_ || now-timed_ >= 1000) {
        timed_ = now;
        const std::time_t current = std::time(nullptr);
        std::tm local{};
        if (localtime_r(&current, &local)) {
            char text[16]{};
            std::strftime(text,sizeof(text),"%H:%M",&local);
            clock_ = text;
        }
    }
    changed = changed || battery_ != values_[0] || wifi_ != values_[1] || clock_ != values_[2];
    first_ = false;
    return changed;
}

void StatusBar::label(SDL_Renderer* renderer, int slot, const std::string& value, int x, int y)
{
    if (!font_) return;
    auto& texture = labels_[slot];
    if (!texture || values_[slot] != value) {
        SDL_DestroyTexture(texture); texture = nullptr;
        values_[slot] = value;
        SDL_Surface* surface = TTF_RenderUTF8_Blended(font_,value.c_str(),SDL_Color{220,220,225,255});
        if (surface) { texture = SDL_CreateTextureFromSurface(renderer,surface); SDL_FreeSurface(surface); }
    }
    if (!texture) return;
    int w = 0, h = 0;
    SDL_QueryTexture(texture,nullptr,nullptr,&w,&h);
    SDL_Rect dest{x,y+(20-h)/2,w,h};
    SDL_RenderCopy(renderer,texture,nullptr,&dest);
}

void StatusBar::render(SDL_Renderer* renderer, int width)
{
    if (!iconsAttempted_) {
        iconsAttempted_ = true;
        const auto theme = defaultThemeDirectory();
        const char* names[] = {"battery.png","wifi.png","clock.png"};
        if (!theme.empty()) for (int i = 0; i < 3; ++i)
            icons_[i] = IMG_LoadTexture(renderer,(theme/"icons/status"/names[i]).c_str());
    }

    const int margin = std::max(16,width/32);
    const SDL_Rect positions[] = {{margin,4,20,20},{margin,26,16,16},{width-104,4,20,20}};
    for (int i = 0; i < 3; ++i) {
        if (icons_[i]) {
            SDL_SetTextureAlphaMod(icons_[i],i == 1 && status_.wifiAddress.empty() ? 100 : 230);
            SDL_RenderCopy(renderer,icons_[i],nullptr,&positions[i]);
        }
    }
    label(renderer,0,battery_,margin+26,4);
    label(renderer,1,wifi_,margin+26,24);
    label(renderer,2,clock_,positions[2].x+26,4);
}

void StatusBar::clearTextures()
{
    for (auto& texture : icons_) { SDL_DestroyTexture(texture); texture = nullptr; }
    for (auto& texture : labels_) { SDL_DestroyTexture(texture); texture = nullptr; }
    iconsAttempted_ = false;
}

void StatusBar::shutdown()
{
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_ = nullptr; }
}
