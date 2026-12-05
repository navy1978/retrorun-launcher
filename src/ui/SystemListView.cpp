#include "UiStyle.h"
#include "ScrollBar.h"
#include "i18n/Messages.h"
#include "SystemListView.h"
#include "StorageCardArtwork.h"
#include "TextRenderer.h"
#include "ThemeAssets.h"
#include "ThemeFont.h"
#include <filesystem>
#include <iostream>
#include <vector>
#include <algorithm>
#include "FramedImage.h"
#include "ControlHints.h"
#include <SDL_image.h>
#include <cmath>

namespace {
bool tateVariant(std::string_view id){
    return id=="arcade-tate" || id=="fbneo-tate" || id=="arcade-vertical" || id=="fbneo-vertical";
}
void variantBadge(SDL_Renderer* renderer,CenteredText& label,TTF_Font* font,SDL_Rect box,SDL_Color color){
    SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(renderer,&blend);
    Uint8 r,g,b,a;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    const SDL_Color border{color.r,color.g,color.b,180};UiStyle::roundedRect(renderer,box,{0,0,0,0},&border);
    label.draw(renderer,font,"TATE",box.x+box.w/2,box.y+box.h/2,255,box.w-6,box.h-2,TextAlign::Center,color);
    SDL_SetRenderDrawColor(renderer,r,g,b,a);SDL_SetRenderDrawBlendMode(renderer,blend);
}
}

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
    englishMenuWidth_=-1;
    smallFont_ = TTF_OpenFont(path.c_str(),UiStyle::secondary);

    const auto theme = defaultThemeDirectory();
    if (!theme.empty()) iconDirectory_ = theme/"icons/systems";

    return titleFont_ && itemFont_ && smallFont_;
}

void SystemListView::setSystems(const std::vector<System>* systems)
{
    englishMenuWidth_=-1;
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
    if(!storageLabel_.empty()&&!positionLabel_.empty())positionLabel_=storageLabel_+" · "+positionLabel_;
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
    consoleArtwork_.setDirection(direction);
    selectedIndex_=wrappedIndex(direction);accentAt_=SDL_GetTicks();
    gameCountLabel_.clear();
    updatePositionLabel();
}

void SystemListView::render(SDL_Renderer* renderer, int width, int height) const
{
    if (!systems_ || systems_->empty()) {
        if (!emptyHelp_) {
            textCache_[3].draw(renderer,itemFont_,tr("NO SYSTEMS"),width/2,height/2,160,0,0,TextAlign::Center,colors_.text);
            return;
        }
        const int top=32, bottom=height-ControlHints::height;
        const int rows=exampleRomFolder_.empty()?4:6;
        const int line=std::max(1,std::min(TTF_FontHeight(smallFont_)+8,(bottom-top)/(rows+1)));
        const int start=top+(bottom-top-(rows-1)*line)/2;
        const int maxWidth=std::max(1,width-2*std::max(16,width/12));
        const std::array<const char*,5> labels{{tr("NO SYSTEMS"),
            tr("Copy ROMs into each system's folder."),
            tr("Wi-Fi: transfer ROMs to the console."),
            tr("SD card: open GAMES on your computer."),
            tr("Example ROM folder:")}};
        for(int row=0;row<rows;++row) {
            const std::string_view text=row==5?std::string_view(exampleRomFolder_):std::string_view(labels[row]);
            textCache_[row].draw(renderer,row==0?itemFont_:smallFont_,text,width/2,start+row*line,
                255,maxWidth,line-2,TextAlign::Center,row==0?colors_.text:row==5?colors_.active:colors_.label);
        }
        return;
    }
    const int line=smallFont_?TTF_FontHeight(smallFont_):20;
    const int gap=std::max(4,line/3);
    const int contentLeft=std::max(14,width/40);
    const int contentRight=width-std::max(10,width/50);
    const int selectionWidth=std::clamp(width/128,2,8);
    const int logoColumnX=contentLeft+selectionWidth+std::max(8,line/2);
    const int top=navigationHeight(activeThemeMetrics())+gap*2;
    const int bottom=height-ControlHints::height-gap*2;
    const int captionHeight=line+4;
    const int listBottom=bottom-captionHeight;
    const int panelPadding=std::max(3,gap/2);
    const auto& selected=systems_->at(selectedIndex_);
    const auto description=consoleArtwork_.description(selected.name);
    const bool storageCard=selected.name=="storage-sd1" || selected.name=="storage-sd2";
    const bool showGameCount=!menuLabels_ && !storageCard && !gameCountLabel_.empty();

    const auto artworkAnchor=consoleArtwork_.bounds(width,height,top,std::max(top,listBottom),contentRight);
    const bool showPreview=consoleArtwork_.enabled() && artworkAnchor.w>0 && artworkAnchor.h>0;
    const int defaultSplit=std::max(logoColumnX+width/4,artworkAnchor.x-width/25);
    if(showPreview && menuLabels_ && itemFont_ && englishMenuWidth_<0){
        englishMenuWidth_=0;
        for(const auto& item:*systems_){
            int labelWidth=0;
            if(TTF_SizeUTF8(itemFont_,item.fullName.c_str(),&labelWidth,nullptr)==0)
                englishMenuWidth_=std::max(englishMenuWidth_,labelWidth);
        }
    }
    const int labelSplit=menuLabels_?logoColumnX+UiStyle::menu+4+gap*3+16+panelPadding+std::max(0,englishMenuWidth_):0;
    const int previewLeft=std::min(contentRight-64,std::max(defaultSplit,labelSplit));
    const SDL_Rect preview{previewLeft,top,contentRight-previewLeft,std::max(1,listBottom-top)};
    int listRight=showPreview?preview.x-panelPadding-gap:contentRight;
    const int available=std::max(1,listBottom-top);
    const int minimumRow=(itemFont_?TTF_FontHeight(itemFont_):24)+16;
    // Row/logo size belongs to the viewport, not to the number of entries.
    // Activity and Tools therefore keep exactly the same scale as Systems.
    const int baseVisible=std::clamp((available+gap)/(minimumRow+gap),1,3);
    const int baseRowHeight=std::max(1,(available-gap*(baseVisible-1))/baseVisible);
    const int rowHeight=std::max(1,int(baseRowHeight*std::clamp(0.5f+(640-width)*0.15f/160.f,0.5f,0.65f)*activeThemeMetrics().rowScale));
    const int visible=std::min(static_cast<int>(systems_->size()),std::clamp((available+gap)/(rowHeight+gap),1,6));
    const int listBar=ScrollBar::subduedThickness(width);
    const int scrollX=std::max(0,contentLeft-listBar-ScrollBar::gap-4);
    const int blockTop=top; // Consistent top anchor, independent of item count.
    const int first=std::clamp(static_cast<int>(selectedIndex_)-visible/2,0,static_cast<int>(systems_->size())-visible);
    const int rowsHeight=visible*(rowHeight+gap)-gap;
    const int panelBottom=showPreview?listBottom:std::min(listBottom,blockTop+rowsHeight+panelPadding);
    const SDL_Color panelEdge{colors_.focus.r,colors_.focus.g,colors_.focus.b,55};
    const SDL_Color panelFill{colors_.background.r,colors_.background.g,colors_.background.b,105};
    const SDL_Rect panel{contentLeft-panelPadding,blockTop-panelPadding,
        listRight-contentLeft+2*panelPadding,panelBottom-blockTop+panelPadding};
    UiStyle::roundedRect(renderer,panel,panelFill,&panelEdge);
    const auto drawSelection=[&](const SDL_Rect& row,SDL_Color fill){
        const SDL_Color edge{fill.r,fill.g,fill.b,Uint8(std::min(255,fill.a+35))};
        UiStyle::roundedRect(renderer,row,fill,&edge);
        UiStyle::roundedRect(renderer,{row.x+3,row.y+row.h/4,selectionWidth,row.h/2},edge);
    };
    for(int row=0;row<visible;++row) {
        const auto index=static_cast<std::size_t>(first+row);
        const SDL_Rect card{contentLeft,blockTop+row*(rowHeight+gap),std::max(1,contentRight-contentLeft),rowHeight};
        const bool selected=index==selectedIndex_;
        const auto rowColor=selected?colors_.text:colors_.label;
        if(selected) {
            SDL_Rect highlight=card;highlight.w=std::max(1,listRight-contentLeft);
            drawSelection(highlight,{colors_.focus.r,colors_.focus.g,colors_.focus.b,95});
            const auto elapsed=SDL_GetTicks()-accentAt_;
            if(accentEnabled_ && elapsed<selectionSweepDuration){
                const int band=std::max(24,highlight.w/3);
                const int start=highlight.x+int((highlight.w+band)*elapsed/selectionSweepDuration)-band;
                const SDL_Rect lightArea{highlight.x+2,highlight.y+3,highlight.w-4,highlight.h-6};
                SDL_BlendMode blend;
                SDL_GetRenderDrawBlendMode(renderer,&blend);
                SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
                constexpr int strips=24;
                for(int i=0;i<strips;++i){
                    const int left=start+band*i/strips;
                    SDL_Rect stripe{left,lightArea.y,start+band*(i+1)/strips-left,lightArea.h};
                    if(!SDL_IntersectRect(&stripe,&lightArea,&stripe))continue;
                    const float phase=(i+.5f)/strips;
                    const Uint8 alpha=Uint8(35*std::sin(phase*3.14159265f));
                    UiStyle::color(renderer,{colors_.text.r,colors_.text.g,colors_.text.b,alpha});
                    SDL_RenderFillRect(renderer,&stripe);
                }
                SDL_SetRenderDrawBlendMode(renderer,blend);
                TextMotion::request(SDL_GetTicks(),16);
            }
        }
        const auto& item=systems_->at(index);
        const bool variant=!menuLabels_ && !systemNames_ && tateVariant(item.name);
        const int badgeWidth=std::max(48,line*3),rowRight=listRight;
        if(variant)listRight-=badgeWidth+gap;
        const auto& iconName=menuLabels_ && !item.theme.empty()?item.theme:item.name;
        auto* texture=systemNames_ && !menuLabels_?nullptr:icon(renderer,static_cast<int>(index%icons_.size()),iconName);
        const int padding=std::max(4,std::min(baseRowHeight/8,16));
        const auto& ink=icons_[index%icons_.size()].ink;
        if(menuLabels_) {
            const int size=std::min(rowHeight-8,UiStyle::menu+4),labelX=logoColumnX+size+gap*2;
            if(texture && ink.w>0 && ink.h>0){
                const float scale=std::min(float(size)/ink.w,float(size)/ink.h);
                SDL_Rect dest{logoColumnX,card.y+(card.h-int(ink.h*scale))/2,std::max(1,int(ink.w*scale)),std::max(1,int(ink.h*scale))};
                SDL_SetTextureColorMod(texture,rowColor.r,rowColor.g,rowColor.b);
                SDL_SetTextureAlphaMod(texture,255);
                SDL_RenderCopy(renderer,texture,&ink,&dest);SDL_SetTextureColorMod(texture,255,255,255);
            }
            const auto& system=systems_->at(index);
            textCache_[row].draw(renderer,itemFont_,tr(system.fullName.c_str()),labelX,card.y+card.h/2,
                255,std::max(1,listRight-labelX-padding),card.h-8,TextAlign::Left,rowColor);
        }else if(texture && ink.w>0 && ink.h>0) {
            const int logoWidth=std::max(1,listRight-contentLeft-2*padding);
            const int logoHeight=std::max(1,card.h-4);
            const float scale=std::min(float(logoWidth)/ink.w,float(logoHeight)/ink.h);
            SDL_Rect picture{0,0,std::max(1,static_cast<int>(ink.w*scale)),std::max(1,static_cast<int>(ink.h*scale))};
            picture.x=contentLeft+padding+(logoWidth-picture.w)/2;
            picture.y=card.y+(card.h-picture.h)/2;
            SDL_SetTextureColorMod(texture,rowColor.r,rowColor.g,rowColor.b);
            SDL_SetTextureAlphaMod(texture,255);
            SDL_RenderCopy(renderer,texture,&ink,&picture);
            SDL_SetTextureColorMod(texture,255,255,255);
        }else {
            const auto& system=systems_->at(index);
            textCache_[row].draw(renderer,itemFont_,system.fullName.empty()?system.name:system.fullName,
                (contentLeft+listRight)/2,card.y+card.h/2,255,std::max(1,listRight-contentLeft-2*padding),card.h-2*padding,TextAlign::Center,rowColor);
        }
        listRight=rowRight;
        if(variant)variantBadge(renderer,variantLabels_[row],smallFont_,
            {listRight-padding-badgeWidth,card.y+(card.h-line-4)/2,badgeWidth,line+4},selected?colors_.text:colors_.focus);
    }
    ScrollBar::draw(renderer,{scrollX,blockTop,listBar,visible*(rowHeight+gap)-gap},systems_->size(),visible,first,colors_,true);
    const int positionY=bottom-captionHeight/2+gap;
    if(showPreview){
        auto artworkArea=preview;
        if(showGameCount)artworkArea.h=std::max(1,artworkArea.h-captionHeight-gap);
        const auto picture=consoleArtwork_.draw(renderer,selected.name,artworkArea,animationAccent(),colors_.active);
        const auto& screen=preview;
        if(menuLabels_ && picture.w<=0){
            auto* texture=icon(renderer,static_cast<int>(selectedIndex_%icons_.size()),selected.name);
            const auto ink=icons_[selectedIndex_%icons_.size()].ink;
            const int labelSpace=line+gap*2;
            if(texture && ink.w>0 && ink.h>0){
                const float scale=std::min(float(screen.w)*0.70f/ink.w,float(std::max(1,screen.h-labelSpace))*0.8f/ink.h);
                SDL_Rect dest{0,0,std::max(1,int(ink.w*scale)),std::max(1,int(ink.h*scale))};
                dest.x=screen.x+(screen.w-dest.w)/2;dest.y=screen.y+(screen.h-labelSpace-dest.h)/2;
                SDL_SetTextureColorMod(texture,colors_.focus.r,colors_.focus.g,colors_.focus.b);
                SDL_RenderCopy(renderer,texture,&ink,&dest);SDL_SetTextureColorMod(texture,255,255,255);
            }
            textCache_[6].draw(renderer,itemFont_,tr(selected.fullName.c_str()),screen.x+screen.w/2,
                screen.y+screen.h-labelSpace/2,255,screen.w,line,TextAlign::Center,colors_.text);
        }
        if(storageCard && picture.w<=0)drawStorageCard(renderer,selected.name,preview,colors_.focus);
        if(!menuLabels_ && tateVariant(selected.name)){
            const int badgeWidth=std::min(preview.w/2,std::max(48,line*3));
            variantBadge(renderer,variantLabels_[6],smallFont_,
                {preview.x+preview.w-badgeWidth,preview.y,badgeWidth,line+4},colors_.focus);
        }
        if(showGameCount){
            SDL_Rect visiblePicture{};
            if(!SDL_IntersectRect(&picture,&artworkArea,&visiblePicture))visiblePicture=artworkArea;
            const int center=visiblePicture.x+visiblePicture.w/2;
            int textWidth=0;
            TTF_SizeUTF8(smallFont_,gameCountLabel_.c_str(),&textWidth,nullptr);
            const int tagWidth=std::min(textWidth+10,visiblePicture.w);
            const int badgeY=std::min(listBottom-line-4,visiblePicture.y+visiblePicture.h+gap);
            const auto badge=UiStyle::positionTag(renderer,{center-tagWidth/2,badgeY,tagWidth,line+4},colors_);
            textCache_[6].draw(renderer,smallFont_,gameCountLabel_,center,badgeY+(line+4)/2,
                255,badge.w,line,TextAlign::Center,colors_.text);
        }
        if(picture.w>0 && !showGameCount && consoleArtwork_.separator()) {
            const int length=std::max(1,preview.w/4),x=preview.x+(preview.w-length)/2;
            const int y=std::min(listBottom-1,picture.y+picture.h+gap);
            SDL_SetRenderDrawColor(renderer,colors_.active.r,colors_.active.g,colors_.active.b,colors_.active.a);
            SDL_RenderDrawLine(renderer,x,y,x+length-1,y);
        }
    }
    int positionWidth=0;
    TTF_SizeUTF8(smallFont_,positionLabel_.c_str(),&positionWidth,nullptr);
    const int badgeWidth=std::min(positionWidth+10,std::max(1,width/3));
    const auto badge=UiStyle::positionTag(renderer,{contentLeft,positionY-(line+4)/2,badgeWidth,line+4},colors_);
    textCache_[7].draw(renderer,smallFont_,positionLabel_,badge.x+badge.w/2,positionY,255,badge.w,line,TextAlign::Center,colors_.text);
    if(storageCard || !description.empty() || (showGameCount && !showPreview)){
        const int captionLeft=contentLeft+badgeWidth+gap*2;
        const int captionWidth=std::max(1,contentRight-captionLeft);
        textCache_[8].draw(renderer,smallFont_,storageCard?tr("Choose a game card"):!description.empty()?tr(description.data()):gameCountLabel_,
            captionLeft+captionWidth/2,positionY,255,captionWidth,line,TextAlign::Center,animationAccent());
    }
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
            if(selectedIndex_!=i)accentAt_=SDL_GetTicks();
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
    if(const auto selected=activeThemeFont();!selected.empty())return selected;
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
    for(auto& text:variantLabels_)text.clear();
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
        SDL_Surface* loaded=loadThemeImage(std::string("icons/")+(menuLabels_?"menu/":"systems/")+name+".png",iconDirectory_/(name+".png"));
        // EmulationStation catalogs use both dos and pc for the same platform.
        // Prefer a theme's explicit DOS logo, then reuse its existing PC mark.
        if(!loaded && !menuLabels_ && name=="dos")
            loaded=loadThemeImage("icons/systems/pc.png",iconDirectory_/"pc.png");
        if(!loaded && !menuLabels_ && (name=="arcade-tate" || name=="fbneo-tate")){
            const auto normal=name.substr(0,name.size()-5);
            loaded=loadThemeImage("icons/systems/"+normal+".png",iconDirectory_/(normal+".png"));
        }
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
