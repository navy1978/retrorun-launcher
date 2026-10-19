#include "VolumeOverlay.h"
#include "ThemeAssets.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>

void VolumeOverlay::show(int percent, Uint32 now)
{
    if (percent < 0 || percent > 100) return;
    if (label_.empty() || percent != percent_) label_ = std::to_string(percent)+"%";
    percent_ = percent; shown_ = now; visible_ = true;
}

bool VolumeOverlay::update(Uint32 now)
{
    if (!visible_ || now-shown_ < 1800) return false;
    visible_ = false;
    return true;
}

bool VolumeOverlay::initialize()
{
    if (!attemptedFont_) {
        attemptedFont_ = true;
        for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                "/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
            if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path, 17);
            if (font_) break;
        }
    }
    return font_ != nullptr;
}

void VolumeOverlay::render(SDL_Renderer* renderer, int width, int height)
{
    if (!visible_) return;
    initialize();
    if (!attemptedIcons_) {
        attemptedIcons_ = true;
        const auto directory = defaultThemeDirectory()/"icons/status";
        icons_[0] = IMG_LoadTexture(renderer,(directory/"volume.png").c_str());
        icons_[1] = IMG_LoadTexture(renderer,(directory/"volume-3.png").c_str());
    }
    const int panelWidth = std::min(260, width-16);
    SDL_Rect panel{(width-panelWidth)/2, std::max(0,height-84), panelWidth, 52};
    SDL_SetRenderDrawColor(renderer,12,12,16,255); SDL_RenderFillRect(renderer,&panel);
    SDL_SetRenderDrawColor(renderer,195,0,25,255); SDL_RenderDrawRect(renderer,&panel);
    const SDL_Rect speaker{panel.x+12,panel.y+12,28,28};
    if (auto* icon = icons_[percent_ == 0 ? 1 : 0]) SDL_RenderCopy(renderer,icon,nullptr,&speaker);
    const SDL_Rect bar{panel.x+52,panel.y+22,std::max(1,panelWidth-120),8};
    SDL_SetRenderDrawColor(renderer,65,65,70,255); SDL_RenderFillRect(renderer,&bar);
    SDL_Rect level = bar; level.w = bar.w*percent_/100;
    SDL_SetRenderDrawColor(renderer,230,0,30,255); SDL_RenderFillRect(renderer,&level);
    text_.draw(renderer,font_,label_,panel.x+panelWidth-34,panel.y+26,255,52);
}

void VolumeOverlay::clearTextures()
{
    text_.clear();
    for (auto& icon : icons_) { SDL_DestroyTexture(icon); icon = nullptr; }
    attemptedIcons_ = false;
}

void VolumeOverlay::shutdown()
{
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_ = nullptr; }
    attemptedFont_ = false;
    visible_ = false;
}
