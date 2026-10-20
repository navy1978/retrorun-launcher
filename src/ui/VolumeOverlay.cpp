#include "VolumeOverlay.h"
#include "ThemeAssets.h"
#include "NotificationLayout.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>

void VolumeOverlay::show(int percent, Uint32 now)
{
    if (percent < 0 || percent > 100) return;
    if (label_.empty() || percent != percent_) label_ = std::to_string(percent)+"%";
    percent_ = percent; motion_.show(now);
}

bool VolumeOverlay::update(Uint32 now)
{
    return motion_.update(now);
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
    if (!visible() || width<64 || height<96) return;
    initialize();
    if (!attemptedIcons_) {
        attemptedIcons_ = true;
        const auto directory = defaultThemeDirectory()/"icons/status";
        icons_[0] = IMG_LoadTexture(renderer,(directory/"volume.png").c_str());
        icons_[1] = IMG_LoadTexture(renderer,(directory/"volume-3.png").c_str());
    }
    const NotificationLayout layout(width,height,260);
    const int panelWidth=layout.panelWidth;
    const SDL_Rect panel=layout.panel(width,false,motion_.hiddenFraction());
    SDL_SetRenderDrawColor(renderer,12,12,16,255); SDL_RenderFillRect(renderer,&panel);
    SDL_SetRenderDrawColor(renderer,195,0,25,255); SDL_RenderDrawRect(renderer,&panel);
    const int iconSize=std::min(28,std::max(12,panelWidth/6));
    const SDL_Rect speaker{panel.x+8,panel.y+(panel.h-iconSize)/2,iconSize,iconSize};
    if (auto* icon = icons_[percent_ == 0 ? 1 : 0]) SDL_RenderCopy(renderer,icon,nullptr,&speaker);
    const int barLeft=iconSize+16,labelWidth=std::min(52,panelWidth/3);
    const SDL_Rect bar{panel.x+barLeft,panel.y+22,std::max(1,panelWidth-barLeft-labelWidth-16),8};
    SDL_SetRenderDrawColor(renderer,65,65,70,255); SDL_RenderFillRect(renderer,&bar);
    SDL_Rect level = bar; level.w = bar.w*percent_/100;
    SDL_SetRenderDrawColor(renderer,230,0,30,255); SDL_RenderFillRect(renderer,&level);
    text_.draw(renderer,font_,label_,panel.x+panelWidth-8-labelWidth/2,panel.y+26,255,labelWidth);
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
    motion_.hide();
}
