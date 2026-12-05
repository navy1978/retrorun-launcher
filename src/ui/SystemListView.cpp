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
    const int margin=std::max(16,activeThemeMetrics().contentInset>=0?int(width*activeThemeMetrics().contentInset):width/12),gap=std::max(4,line/3);
    // Shared content anchors for Systems, Activity and Tools. The cached alpha
    // bounds are the source rectangle, so this anchors visible ink, not padding.
    const int contentLeft=menuLabels_?std::max(14,width/40):margin;
    const int contentRight=menuLabels_?width-std::max(10,width/50):width-margin;
    const int selectionWidth=std::clamp(width/128,2,8);
    const int logoColumnX=contentLeft+selectionWidth+std::max(8,line/2);
    const int countY=32+gap+line/2;
    const int top=menuLabels_?navigationHeight(activeThemeMetrics())+gap*2:countY+line/2+gap;
    const int bottom=height-ControlHints::height-line-gap*2;
    const auto description=consoleArtwork_.description(systems_->at(selectedIndex_).name);
    const bool compact=height<=360;
    const int captionHeight=menuLabels_?line:description.empty()?0:(compact?2:3)*TTF_FontLineSkip(smallFont_)+gap+12;
    auto preview=consoleArtwork_.bounds(width,height,compact?40:top,std::max(compact?40:top,bottom-line-gap-captionHeight),contentRight);
    if(menuLabels_ && preview.w>0 && preview.h>0){
        preview.x=std::max(logoColumnX+width/4,preview.x-(margin-contentLeft)-width/25);
        preview.w=contentRight-preview.x;
        preview.y=top;
        preview.h=std::max(0,bottom-captionHeight-top);
    }
    const bool showPreview=consoleArtwork_.enabled() && preview.w>0 && preview.h>0 && preview.x>logoColumnX+gap;
    const int panelPadding=std::max(3,gap/2);
    const int panelTop=top-panelPadding;
    const bool showMonitor=showPreview && menuLabels_ && preview.w>=80 && preview.h>=64;
    const int bezel=std::max(5,std::min(preview.w,preview.h)/23);
    const int foot=bezel+4;
    if(showMonitor && itemFont_ && englishMenuWidth_<0){
        englishMenuWidth_=0;
        for(const auto& item:*systems_){
            int labelWidth=0;
            if(TTF_SizeUTF8(itemFont_,item.fullName.c_str(),&labelWidth,nullptr)==0)
                englishMenuWidth_=std::max(englishMenuWidth_,labelWidth);
        }
    }
    const int menuRight=logoColumnX+UiStyle::menu+4+gap*2+16+std::max(0,englishMenuWidth_);
    const int monitorWidth=std::min(preview.w*9/10,
        std::max(2*bezel+48,contentRight-2-menuRight-panelPadding-gap));
    const int glassHeight=std::min((monitorWidth-2*bezel)*3/4,
        preview.y+preview.h-panelTop-3-bezel-foot);
    const int housingWidth=glassHeight*4/3+2*bezel;
    const SDL_Rect housing{contentRight-2-housingWidth,panelTop,
        housingWidth,glassHeight+bezel+foot};
    int listRight=showMonitor?housing.x-panelPadding-gap:
        showPreview?preview.x-consoleArtwork_.spacing(width):contentRight;
    const int listBottom=menuLabels_ && showPreview?bottom-captionHeight:bottom;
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
    const int panelBottom=menuLabels_?listBottom:std::min(listBottom,
        std::max(blockTop+rowsHeight+panelPadding,showPreview?preview.y+preview.h:0));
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
        }else if(systemNames_){
            const auto& system=systems_->at(index);
            textCache_[row].draw(renderer,itemFont_,system.fullName.empty()?system.name:system.fullName,
                logoColumnX,card.y+card.h/2,255,std::max(1,listRight-logoColumnX-padding),card.h-8,TextAlign::Left,rowColor);
        }else if(texture && ink.w>0 && ink.h>0) {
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
            SDL_SetTextureColorMod(texture,rowColor.r,rowColor.g,rowColor.b);
            SDL_SetTextureAlphaMod(texture,255);
            SDL_RenderCopy(renderer,texture,&ink,&picture);
            SDL_SetTextureColorMod(texture,255,255,255);
        }else {
            const auto& system=systems_->at(index);
            textCache_[row].draw(renderer,itemFont_,system.fullName.empty()?system.name:system.fullName,
                logoColumnX,card.y+card.h/2,255,std::max(1,listRight-logoColumnX-padding),card.h-2*padding,TextAlign::Left,rowColor);
        }
        listRight=rowRight;
        if(variant)variantBadge(renderer,variantLabels_[row],smallFont_,
            {listRight-padding-badgeWidth,card.y+(card.h-line-4)/2,badgeWidth,line+4},selected?colors_.text:colors_.focus);
    }
    ScrollBar::draw(renderer,{scrollX,blockTop,listBar,visible*(rowHeight+gap)-gap},systems_->size(),visible,first,colors_,true);
    if(showPreview && menuLabels_){
        const auto& selected=systems_->at(selectedIndex_);
        // Keep the supplied technical illustration independent of the
        // icon-only translated menu rows. Simple icons are a missing-asset fallback.
        // L'animazione porta l'identita' del tema: l'accento, non il colore del
// testo (che su Red Neon, Amber, Blue e Green Neon e' bianco).
        SDL_Rect screen=preview;
        if(showMonitor){
            const SDL_Color accent=animationAccent();
            const SDL_Color transparent{0,0,0,0};
            const SDL_Color glassEdge{accent.r,accent.g,accent.b,145};
            UiStyle::roundedRect(renderer,housing,transparent,&accent);
            screen={housing.x+bezel,housing.y+bezel,housing.w-2*bezel,housing.h-bezel-foot};
            UiStyle::roundedRect(renderer,screen,transparent,&glassEdge);
            const int controlsY=screen.y+screen.h+foot/2;
            SDL_BlendMode previousBlend;
            SDL_GetRenderDrawBlendMode(renderer,&previousBlend);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            UiStyle::color(renderer,glassEdge);
            for(int i=0;i<3;++i){
                const int x=screen.x+3+i*4;
                SDL_RenderDrawLine(renderer,x,controlsY-1,x,controlsY+1);
            }
            SDL_SetRenderDrawBlendMode(renderer,previousBlend);
            UiStyle::roundedRect(renderer,{screen.x+screen.w-10,controlsY-1,5,3},accent);
            // Keep the reel and its effects inside the glass.
            screen={screen.x+3,screen.y+3,screen.w-6,screen.h-6};
        }
        const auto picture=consoleArtwork_.draw(renderer,selected.name,screen,animationAccent(),colors_.active);
        if(picture.w<=0){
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
    }
    else if(showPreview) {
        const auto& selected=systems_->at(selectedIndex_);
        const bool storageCard=selected.name=="storage-sd1" || selected.name=="storage-sd2";
        SDL_Rect artworkPreview=preview;
        if(tateVariant(selected.name)){
            const int badgeWidth=std::max(48,line*3),reserve=line+gap+4;
            variantBadge(renderer,variantLabels_[6],smallFont_,
                {preview.x+(preview.w-badgeWidth)/2,preview.y,badgeWidth,line+4},colors_.focus);
            artworkPreview.y+=reserve;artworkPreview.h=std::max(1,artworkPreview.h-reserve);
        }
        // Il colore delle animazioni sull'artwork segue il tema: se il focus e'
        // uno sprazzo acceso su fondo chiaro (Game Boy) non si vedrebbe.
        const auto picture=consoleArtwork_.draw(renderer,selected.name,artworkPreview,animationAccent(),colors_.active);
        // Native themes supply the same cached illustration family for cards and
        // consoles. Preserve the inexpensive outline for themes without a tile.
        if(storageCard && picture.w<=0)drawStorageCard(renderer,selected.name,preview,colors_.focus);
        if(picture.w>0 && consoleArtwork_.separator()) {
            const int length=std::max(1,preview.w/4),x=preview.x+(preview.w-length)/2;
            const int y=preview.y+preview.h+consoleArtwork_.spacing(width)/2;
            SDL_SetRenderDrawColor(renderer,colors_.active.r,colors_.active.g,colors_.active.b,colors_.active.a);
            SDL_RenderDrawLine(renderer,x,y,x+length-1,y);
        }
        const int contextY=std::min(bottom-line/2,preview.y+preview.h+consoleArtwork_.spacing(width)+captionHeight+line/2);
        textCache_[6].draw(renderer,smallFont_,storageCard?tr("Choose a game card"):gameCountLabel_,preview.x+preview.w/2,contextY,255,preview.w,line,TextAlign::Center,consoleArtwork_.textColor());
    }else textCache_[6].draw(renderer,smallFont_,gameCountLabel_,contentRight,countY,150,contentRight-logoColumnX,line,TextAlign::Right);
    if(showPreview && !description.empty()){
        if(menuLabels_){
            textCache_[8].draw(renderer,smallFont_,tr(description.data()),width/2,
                bottom-line/2+gap,255,width-2*gap,line,TextAlign::Center,animationAccent());
        }else drawDescription(renderer,tr(description.data()),
            {preview.x,preview.y+preview.h+gap,preview.w,captionHeight-gap});
    }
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
    descriptionText_.clear();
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

void SystemListView::drawDescription(SDL_Renderer* renderer,std::string_view text,SDL_Rect bounds)const {
    if(bounds.w<=0 || bounds.h<=0 || !smallFont_)return;
    descriptionText_.draw(renderer,smallFont_,text,UiStyle::detailCard(renderer,bounds,colors_),
        colors_.text,SDL_GetTicks(),colors_);
}
