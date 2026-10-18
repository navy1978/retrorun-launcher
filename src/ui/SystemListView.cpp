#include "SystemListView.h"
#include "TextRenderer.h"
#include "ThemeAssets.h"
#include "FramedImage.h"
#include <filesystem>
#include <iostream>
#include <vector>
#include <algorithm>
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
    selectedIndex_ = 0;
}

void SystemListView::previous()
{
    if (!systems_ || systems_->size() < 2) return;

    selectedIndex_ = wrappedIndex(-1);
}

void SystemListView::next()
{
    if (!systems_ || systems_->size() < 2) return;

    selectedIndex_ = wrappedIndex(1);
}

void SystemListView::render(SDL_Renderer* renderer, int width, int height) const
{
    textCache_[0].draw(renderer,titleFont_,"SYSTEMS",width/2,56);
    textCache_[2].draw(renderer,smallFont_,"UP / DOWN   A OPEN   B BACK   START OPTIONS   SELECT INFO",
                       width/2,height*94/100,130,width-32);
    if (!systems_ || systems_->empty()) {
        textCache_[3].draw(renderer,itemFont_,"NO SYSTEMS",width/2,height/2,160);
        return;
    }
    const int margin=std::max(16,width/32), top=84;
    const int artWidth=static_cast<int>(width*0.31f);
    const int artHeight=std::max(1,height-top-90);
    const auto& selectedSystem=systems_->at(selectedIndex_);
    SDL_Rect artBounds{margin,top,artWidth,artHeight};
    const auto picture=drawFramedImage(renderer,icon(renderer,selectedIndex_%icons_.size(),selectedSystem.name),artBounds);
    if (!picture.h) textCache_[10].draw(renderer,smallFont_,"NO ARTWORK",margin+artWidth/2,top+artHeight/2,100,artWidth);
    const int listLeft=margin+artWidth+margin, listWidth=width-listLeft-margin;
    const int rowHeight=32,gap=3;
    const int count=std::min({7,static_cast<int>(systems_->size()),std::max(1,artHeight/(rowHeight+gap))});
    const int first=std::clamp(static_cast<int>(selectedIndex_)-count/2,0,static_cast<int>(systems_->size())-count);
    const int blockHeight=count*rowHeight+(count-1)*gap;
    const int areaHeight=picture.h ? std::max(picture.h,blockHeight) : artHeight;
    for (int row=0;row<count;++row) {
        const auto index=static_cast<std::size_t>(first+row);
        const bool selected=index==selectedIndex_;
        SDL_Rect rect{listLeft,top+(areaHeight-blockHeight)/2+row*(rowHeight+gap),listWidth,rowHeight};
        if (selected) SDL_SetRenderDrawColor(renderer,195,0,25,255);
        else SDL_SetRenderDrawColor(renderer,30,30,30,255);
        SDL_RenderFillRect(renderer,&rect);
        const auto& system=systems_->at(index);
        textCache_[3+row].draw(renderer,itemFont_,system.fullName.empty() ? system.name : system.fullName,
                               rect.x+rect.w/2,rect.y+rect.h/2,selected ? 255 : 200,listWidth-16);
    }
    textCache_[1].draw(renderer,smallFont_,std::to_string(selectedIndex_+1)+" / "+std::to_string(systems_->size()),
                       width/2,height*88/100,150);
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
