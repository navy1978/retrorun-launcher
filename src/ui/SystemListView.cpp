#include "i18n/Messages.h"
#include "SystemListView.h"
#include "TextRenderer.h"
#include "ThemeAssets.h"
#include <filesystem>
#include <iostream>
#include <vector>
#include <algorithm>
#include "FramedImage.h"
#include "ControlHints.h"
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
    selectedIndex_=wrappedIndex(direction);
    gameCountLabel_.clear();
    updatePositionLabel();
}

void SystemListView::render(SDL_Renderer* renderer, int width, int height) const
{
    if (!systems_ || systems_->empty()) {
        textCache_[3].draw(renderer,itemFont_,tr("NO SYSTEMS"),width/2,height/2,160);
        return;
    }
    const int line=smallFont_?TTF_FontHeight(smallFont_):20;
    const int margin=std::max(16,width/12),gap=std::max(4,line/3);
    const int countY=32+gap+line/2;
    const int top=countY+line/2+gap;
    const int bottom=height-ControlHints::height-line-gap*2;
    const int available=std::max(1,bottom-top);
    const int minimumRow=(itemFont_?TTF_FontHeight(itemFont_):24)+16;
    // Row/logo size belongs to the viewport, not to the number of entries.
    // Activity and Tools therefore keep exactly the same scale as Systems.
    const int baseVisible=std::clamp((available+gap)/(minimumRow+gap),1,3);
    const int baseRowHeight=std::max(1,(available-gap*(baseVisible-1))/baseVisible);
    const int rowHeight=std::max(1,baseRowHeight/2);
    const int visible=std::min(static_cast<int>(systems_->size()),std::clamp((available+gap)/(rowHeight+gap),1,6));
    const int blockHeight=visible*rowHeight+(visible-1)*gap;
    const int blockTop=top+(available-blockHeight)/2;
    const int first=std::clamp(static_cast<int>(selectedIndex_)-visible/2,0,static_cast<int>(systems_->size())-visible);
    for(int row=0;row<visible;++row) {
        const auto index=static_cast<std::size_t>(first+row);
        const SDL_Rect card{margin,blockTop+row*(rowHeight+gap),std::max(1,width-2*margin),rowHeight};
        const bool selected=index==selectedIndex_;
        SDL_SetRenderDrawColor(renderer,selected?195:0,0,selected?25:0,255);SDL_RenderFillRect(renderer,&card);
        auto* texture=icon(renderer,static_cast<int>(index%icons_.size()),systems_->at(index).name);
        const int padding=std::max(4,std::min(baseRowHeight/8,16));
        int imageWidth=0,imageHeight=0;
        if(texture && SDL_QueryTexture(texture,nullptr,nullptr,&imageWidth,&imageHeight)==0 && imageWidth>0 && imageHeight>0) {
            const SDL_Rect bounds{card.x+padding,card.y+padding,std::max(1,card.w-2*padding),std::max(1,baseRowHeight-2*padding)};
            auto picture=fittedArtworkRect(bounds,imageWidth,imageHeight);
            picture.w=std::max(1,picture.w/2);picture.h=std::max(1,picture.h/2);
            picture.x=card.x+(card.w-picture.w)/2;
            picture.y=card.y+(card.h-picture.h)/2;
            SDL_RenderCopy(renderer,texture,nullptr,&picture);
        }else {
            const auto& system=systems_->at(index);
            textCache_[row].draw(renderer,itemFont_,system.fullName.empty()?system.name:system.fullName,
                width/2,card.y+card.h/2,255,card.w-2*padding,card.h-2*padding);
        }
    }
    textCache_[6].draw(renderer,smallFont_,gameCountLabel_,width/2,countY,200,width-2*margin,line);
    textCache_[7].draw(renderer,smallFont_,positionLabel_,width/2,height-ControlHints::height-line/2-gap,150,width-2*margin,line);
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
