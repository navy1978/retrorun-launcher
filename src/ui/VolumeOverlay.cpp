#include "ThemeFont.h"
#include "UiStyle.h"
#include "VolumeOverlay.h"
#include "ThemeAssets.h"
#include "NotificationLayout.h"
#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <filesystem>

void VolumeOverlay::show(int percent, Uint32 now)
{
    if (percent < 0 || percent > 100) return;
    if (label_.empty() || percent != percent_) label_ = std::to_string(percent)+"%";
    percent_ = percent;brightness_=false;motion_.show(now);
}

void VolumeOverlay::showBrightness(int percent,Uint32 now){
    if(percent<0 || percent>100)return;
    show(percent,now);brightness_=true;
}

bool VolumeOverlay::update(Uint32 now)
{
    return motion_.update(now);
}

bool VolumeOverlay::initialize()
{
    if (!attemptedFont_) {
        attemptedFont_ = true;
        for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                "/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
            if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path,UiStyle::secondary);
            if (font_) break;
        }
    }
    return font_ != nullptr;
}

void VolumeOverlay::render(SDL_Renderer* renderer, int width, int height)
{
    if (!visible() || width<64 || height<96) return;
    initialize();
    if (!brightness_ && !attemptedIcons_) {
        attemptedIcons_ = true;
        const auto directory = defaultThemeDirectory()/"icons/status";
        icons_[0] = loadThemeTexture(renderer,"icons/status/volume.png",directory/"volume.png");
        icons_[1] = loadThemeTexture(renderer,"icons/status/volume-3.png",directory/"volume-3.png");
    }
    const NotificationLayout layout(width,height,260);
    const int panelWidth=layout.panelWidth;
    const SDL_Rect panel=layout.panel(width,false,motion_.hiddenFraction());
    UiStyle::overlay(renderer,panel,colors_);
    const int iconSize=std::min(28,std::max(12,panelWidth/6));
    const SDL_Rect speaker{panel.x+8,panel.y+(panel.h-iconSize)/2,iconSize,iconSize};
    if(brightness_){
        const int cx=speaker.x+speaker.w/2,cy=speaker.y+speaker.h/2,radius=std::max(3,speaker.w/5);
        UiStyle::color(renderer,colors_.text);SDL_Point circle[17];
        for(int i=0;i<=16;++i){const double angle=i*6.28318530718/16;circle[i]={cx+int(std::lround(radius*std::cos(angle))),cy+int(std::lround(radius*std::sin(angle)))};}
        SDL_RenderDrawLines(renderer,circle,17);
        for(int i=0;i<8;++i){const double angle=i*6.28318530718/8;const int inner=radius+3,outer=std::max(inner+1,speaker.w/2-1);
            SDL_RenderDrawLine(renderer,cx+int(std::lround(inner*std::cos(angle))),cy+int(std::lround(inner*std::sin(angle))),cx+int(std::lround(outer*std::cos(angle))),cy+int(std::lround(outer*std::sin(angle))));}
    }else if (auto* icon = icons_[percent_ == 0 ? 1 : 0]) {
        SDL_SetTextureColorMod(icon,colors_.text.r,colors_.text.g,colors_.text.b);
        SDL_RenderCopy(renderer,icon,nullptr,&speaker);
        SDL_SetTextureColorMod(icon,255,255,255);
    }
    if(!brightness_ && percent_==0){UiStyle::color(renderer,colors_.text);SDL_RenderDrawLine(renderer,speaker.x,speaker.y+speaker.h,speaker.x+speaker.w,speaker.y);}
    const int barLeft=iconSize+16,labelWidth=std::min(52,panelWidth/3);
    const int center=panel.y+panel.h/2;
    const SDL_Rect bar{panel.x+barLeft,center-UiStyle::statusMeterHeight/2,
                       std::max(1,panelWidth-barLeft-labelWidth-16),UiStyle::statusMeterHeight};
    UiStyle::statusMeter(renderer,bar,percent_,colors_);
    text_.draw(renderer,font_,label_,panel.x+panelWidth-8-labelWidth/2,center,255,labelWidth,0,TextAlign::Center,colors_.text);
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
