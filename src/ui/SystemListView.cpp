#include "i18n/Messages.h"
#include "SystemListView.h"
#include "TextRenderer.h"
#include "ThemeAssets.h"
#include <filesystem>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <SDL_image.h>

SystemListView::SystemListView()
    : systems_(nullptr),
      selectedIndex_(0),
      titleFont_(nullptr),
      itemFont_(nullptr),
      smallFont_(nullptr)
{
}

SystemListView::~SystemListView()
{
    shutdown();
}

bool SystemListView::initialize()
{
    const auto path = findFontPath();

    if (path.empty()) {
        std::cerr << "Unable to find a usable system font." << std::endl;
        return false;
    }

    titleFont_ = TTF_OpenFont(path.c_str(), 24);
    itemFont_ = TTF_OpenFont(path.c_str(), 20);
    smallFont_ = TTF_OpenFont(path.c_str(), 17);

    const auto theme = defaultThemeDirectory();
    if (!theme.empty()) iconDirectory_ = theme/"icons/systems";

    return titleFont_ && itemFont_ && smallFont_;
}

void SystemListView::setSystems(const std::vector<System>* systems)
{
    clearTextures();
    systems_ = systems;
    gameCountLabel_.clear();
    selectedIndex_ = 0;
    direction_ = 0;
    updatePositionLabel();
}

void SystemListView::updatePositionLabel()
{
    positionLabel_=systems_ && !systems_->empty() ?
        std::to_string(selectedIndex_+1)+" / "+std::to_string(systems_->size()):"";
}

void SystemListView::setGameCount(std::optional<std::size_t> count)
{
    gameCountLabel_=std::string(tr("Games: "))+(count?std::to_string(*count):"?");
}

void SystemListView::previous()
{
    move(-1);
}

void SystemListView::next()
{
    move(1);
}

void SystemListView::move(int direction)
{
    if (!systems_ || systems_->size()<2) return;
    const Uint32 now=SDL_GetTicks();
    if (animationsEnabled_ && direction_ && now-transitionStarted_<280) return;
    outgoingIndex_=selectedIndex_;
    selectedIndex_=wrappedIndex(direction);
    gameCountLabel_.clear();
    updatePositionLabel();
    direction_=animationsEnabled_ && transition_!=SystemTransition::None ? direction : 0;
    transitionStarted_=now;
}

void SystemListView::render(SDL_Renderer* renderer, int width, int height) const
{
    if (!systems_ || systems_->empty()) {
        textCache_[3].draw(renderer,itemFont_,tr("NO SYSTEMS"),width/2,height/2,160);
        return;
    }
    const Uint32 now=SDL_GetTicks();
    const float phase=(now%8000)*0.00078539816f;
    const int floating=animationsEnabled_ ? static_cast<int>(std::sin(phase)*4) : 0;
    const float progress=std::min(1.0f,(now-transitionStarted_)/280.0f);
    const bool transitioning=animationsEnabled_ && direction_ && progress<1.0f;
    const bool sliding=transitioning && transition_==SystemTransition::Slide;
    const bool fading=transitioning && transition_==SystemTransition::Fade;
    const float eased=1.0f-std::pow(1.0f-progress,3.0f);
    int imageTop=height/2-12+floating;
    int imageBottom=height/2+12+floating;
    const auto drawImage=[&](std::size_t index,int slot,int offset,Uint8 alpha=255) {
    auto* texture=icon(renderer,slot,systems_->at(index).name);
    int imageWidth=0,imageHeight=0;
    if (texture && SDL_QueryTexture(texture,nullptr,nullptr,&imageWidth,&imageHeight)==0 &&
        imageWidth>0 && imageHeight>0) {
        const float scale=std::min(width*(0.5f*2.0f/3.0f)/imageWidth,height*(0.64f*2.0f/3.0f)/imageHeight);
        SDL_Rect picture{0,0,static_cast<int>(imageWidth*scale),static_cast<int>(imageHeight*scale)};
        picture.x=(width-picture.w)/2+offset;
        picture.y=(height-picture.h)/2+floating;
        if (slot==0) { imageTop=picture.y; imageBottom=picture.y+picture.h; }
        SDL_SetTextureAlphaMod(texture,alpha);
        SDL_RenderCopy(renderer,texture,nullptr,&picture);
        SDL_SetTextureAlphaMod(texture,255);
    } else {
        textCache_[3].draw(renderer,itemFont_,tr("NO ARTWORK"),width/2+offset,height/2+floating,static_cast<Uint8>(100*alpha/255),width/2);
    }
    };
    SDL_Rect oldClip{};SDL_RenderGetClipRect(renderer,&oldClip);
    const bool clipped=SDL_RenderIsClipEnabled(renderer);
    SDL_Rect imageArea{width/5,48,width*3/5,std::max(1,height-120)};
    SDL_RenderSetClipRect(renderer,&imageArea);
    if (transitioning) drawImage(outgoingIndex_,1,sliding?static_cast<int>(direction_*width*eased):0,
                                 fading?static_cast<Uint8>(255*(1.0f-eased)):255);
    drawImage(selectedIndex_,0,sliding ? static_cast<int>(-direction_*width*(1.0f-eased)) : 0,
              fading?static_cast<Uint8>(255*eased):255);
    SDL_RenderSetClipRect(renderer,clipped ? &oldClip : nullptr);
    if (systems_->size()>1) {
        SDL_SetRenderDrawColor(renderer,220,220,225,255);
        for (int side : {-1,1}) {
            const int x=width/2+side*width*3/8;
            const int y=height/2+(animationsEnabled_ ? static_cast<int>(std::sin(phase+side*0.5f)*3) : 0);
            for (int stroke=0;stroke<3;++stroke) {
                const SDL_Point arrow[]={{x-side*8+stroke,y-14},
                                         {x+side*6+stroke,y},
                                         {x-side*8+stroke,y+14}};
                SDL_RenderDrawLines(renderer,arrow,3);
            }
        }
    }
    textCache_[4].draw(renderer,smallFont_,gameCountLabel_,width/2,std::max(60,imageTop-22),200);
    textCache_[1].draw(renderer,smallFont_,positionLabel_,
                       width/2,std::min(height*88/100,imageBottom+22),150);
}

const System* SystemListView::selectedSystem() const
{
    if (!systems_ || systems_->empty()) return nullptr;
    return &systems_->at(selectedIndex_);
}

bool SystemListView::selectSystem(const std::string& name)
{
    if (!systems_) return false;
    for (std::size_t i = 0; i < systems_->size(); ++i) {
        if ((*systems_)[i].name == name) {
            selectedIndex_ = i;
            gameCountLabel_.clear();
            updatePositionLabel();
            direction_ = 0;
            return true;
        }
    }
    return false;
}

std::size_t SystemListView::wrappedIndex(int offset) const
{
    if (!systems_ || systems_->empty()) return 0;

    const int count = static_cast<int>(systems_->size());
    int index = (static_cast<int>(selectedIndex_) + offset) % count;

    if (index < 0) index += count;

    return static_cast<std::size_t>(index);
}

std::string SystemListView::findFontPath() const
{
    const std::vector<std::string> candidates = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"
    };

    for (const auto& path : candidates) {
        if (std::filesystem::exists(path)) return path;
    }

    return {};
}

void SystemListView::clearTextures()
{
    for (auto& text : textCache_) text.clear();
    for (auto& entry : icons_) { SDL_DestroyTexture(entry.texture); entry = {}; }
}

SDL_Texture* SystemListView::icon(SDL_Renderer* renderer, int slot, const std::string& name) const
{
    if (iconDirectory_.empty()) return nullptr;
    auto& cached = icons_[slot];
    if (cached.name != name) {
        SDL_DestroyTexture(cached.texture);
        cached.name = name;
        cached.texture = IMG_LoadTexture(renderer,(iconDirectory_/(name+".png")).c_str());
    }
    return cached.texture; // Missing assets are cached too, without repeated filesystem work.
}

void SystemListView::shutdown()
{
    clearTextures();
    if (titleFont_) {
        TTF_CloseFont(titleFont_);
        titleFont_ = nullptr;
    }

    if (itemFont_) {
        TTF_CloseFont(itemFont_);
        itemFont_ = nullptr;
    }

    if (smallFont_) {
        TTF_CloseFont(smallFont_);
        smallFont_ = nullptr;
    }
}
