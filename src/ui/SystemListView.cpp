#include "UiStyle.h"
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
#include <cmath>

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

    titleFont_ = TTF_OpenFont(path.c_str(),UiStyle::heading);
    itemFont_ = TTF_OpenFont(path.c_str(),UiStyle::menu);
    smallFont_ = TTF_OpenFont(path.c_str(),UiStyle::secondary);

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

void SystemListView::resetSelection()
{
    if(!systems_ || systems_->empty() || selectedIndex_==0)return;
    selectedIndex_=0;gameCountLabel_.clear();updatePositionLabel();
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
    // Shared content anchors for Systems, Activity and Tools. The cached alpha
    // bounds are the source rectangle, so this anchors visible ink, not padding.
    const int contentLeft=margin,contentRight=width-margin;
    const int selectionWidth=std::clamp(width/128,2,8);
    const int logoColumnX=contentLeft+selectionWidth+std::max(8,line/2);
    const int countY=32+gap+line/2;
    const int top=countY+line/2+gap;
    const int bottom=height-ControlHints::height-line-gap*2;
    const auto preview=consoleArtwork_.bounds(width,height,top,bottom-line-gap,contentRight);
    const bool showPreview=consoleArtwork_.enabled() && preview.w>0 && preview.h>0 && preview.x>logoColumnX+gap;
    const int listRight=showPreview?preview.x-consoleArtwork_.spacing(width):contentRight;
    const int available=std::max(1,bottom-top);
    const int minimumRow=(itemFont_?TTF_FontHeight(itemFont_):24)+16;
    // Row/logo size belongs to the viewport, not to the number of entries.
    // Activity and Tools therefore keep exactly the same scale as Systems.
    const int baseVisible=std::clamp((available+gap)/(minimumRow+gap),1,3);
    const int baseRowHeight=std::max(1,(available-gap*(baseVisible-1))/baseVisible);
    const int rowHeight=std::max(1,baseRowHeight/2);
    const int visible=std::min(static_cast<int>(systems_->size()),std::clamp((available+gap)/(rowHeight+gap),1,6));
    const int blockTop=top; // Consistent top anchor, independent of item count.
    const int first=std::clamp(static_cast<int>(selectedIndex_)-visible/2,0,static_cast<int>(systems_->size())-visible);
    for(int row=0;row<visible;++row) {
        const auto index=static_cast<std::size_t>(first+row);
        const SDL_Rect card{contentLeft,blockTop+row*(rowHeight+gap),std::max(1,contentRight-contentLeft),rowHeight};
        const bool selected=index==selectedIndex_;
        if(selected) {
            SDL_Rect highlight=card;highlight.w=std::max(1,listRight-contentLeft);
            UiStyle::listFocus(renderer,highlight,colors_,selectionWidth);
        }
        auto* texture=icon(renderer,static_cast<int>(index%icons_.size()),systems_->at(index).name);
        const int padding=std::max(4,std::min(baseRowHeight/8,16));
        const auto& ink=icons_[index%icons_.size()].ink;
        if(texture && ink.w>0 && ink.h>0) {
            const float prominence=selected?1.05f:1.0f;
            const float maxWidth=std::max(1,card.w-2*padding)*0.72f;
            const float maxHeight=std::max(1,card.h-padding)*0.9f;
            // Equal target visible area, bounded by row width/height. Transparent
            // source padding never participates in fit or optical weight.
            const float availableWidth=static_cast<float>(std::max(1,listRight-logoColumnX-padding));
            const float uniformScale=std::min({maxHeight/consoleArtwork_.uniformLogoHeight(),
                availableWidth/consoleArtwork_.uniformLogoWidth(),maxHeight/ink.h,availableWidth/ink.w});
            const float scale=consoleArtwork_.uniformLogos()?uniformScale:std::min({std::sqrt(maxWidth*maxHeight*0.30f/(static_cast<float>(ink.w)*ink.h))*prominence,
                maxWidth/ink.w,maxHeight/ink.h,static_cast<float>(std::max(1,listRight-logoColumnX-padding))/ink.w});
            SDL_Rect picture{0,0,std::max(1,static_cast<int>(ink.w*scale)),std::max(1,static_cast<int>(ink.h*scale))};
            picture.x=logoColumnX;
            picture.y=card.y+(card.h-picture.h)/2;
            // Logos retain their original white presentation, including selection.
            SDL_SetTextureColorMod(texture,255,255,255);
            SDL_RenderCopy(renderer,texture,&ink,&picture);
        }else {
            const auto& system=systems_->at(index);
            textCache_[row].draw(renderer,itemFont_,system.fullName.empty()?system.name:system.fullName,
                logoColumnX,card.y+card.h/2,255,std::max(1,listRight-logoColumnX-padding),card.h-2*padding,TextAlign::Left,colors_.text);
        }
    }
    if(showPreview) {
        const auto picture=consoleArtwork_.draw(renderer,systems_->at(selectedIndex_).name,preview);
        if(picture.w>0 && consoleArtwork_.separator()) {
            const int length=std::max(1,preview.w/4),x=preview.x+(preview.w-length)/2;
            const int y=preview.y+preview.h+consoleArtwork_.spacing(width)/2;
            SDL_SetRenderDrawColor(renderer,colors_.active.r,colors_.active.g,colors_.active.b,colors_.active.a);
            SDL_RenderDrawLine(renderer,x,y,x+length-1,y);
        }
        const int contextY=std::min(bottom-line/2,preview.y+preview.h+consoleArtwork_.spacing(width)+line/2);
        textCache_[6].draw(renderer,smallFont_,gameCountLabel_,preview.x+preview.w/2,contextY,255,preview.w,line,TextAlign::Center,consoleArtwork_.textColor());
    }else textCache_[6].draw(renderer,smallFont_,gameCountLabel_,contentRight,countY,150,contentRight-logoColumnX,line,TextAlign::Right);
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
    consoleArtwork_.clear();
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
        cached.texture=nullptr;cached.ink={};
        SDL_Surface* loaded=IMG_Load((iconDirectory_/(name+".png")).c_str());
        SDL_Surface* rgba=loaded?SDL_ConvertSurfaceFormat(loaded,SDL_PIXELFORMAT_RGBA32,0):nullptr;
        SDL_FreeSurface(loaded);
        if(rgba) {
            int left=rgba->w,top=rgba->h,right=-1,bottom=-1;
            if(SDL_LockSurface(rgba)==0) {
                for(int y=0;y<rgba->h;++y)for(int x=0;x<rgba->w;++x) {
                    const auto* pixel=static_cast<const Uint8*>(rgba->pixels)+y*rgba->pitch+x*4;
                    if(pixel[3]>16){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
                }
                SDL_UnlockSurface(rgba);
            }
            if(right>=left && bottom>=top) {
                cached.ink={left,top,right-left+1,bottom-top+1};
                cached.texture=SDL_CreateTextureFromSurface(renderer,rgba);
            }
            SDL_FreeSurface(rgba);
        }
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
