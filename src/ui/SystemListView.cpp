#include "UiStyle.h"
#include "ScrollBar.h"
#include "i18n/Messages.h"
#include "SystemListView.h"
#include "StorageCardArtwork.h"
#include "TextRenderer.h"
#include "TextWrap.h"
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
    SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,180);SDL_RenderDrawRect(renderer,&box);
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
    const int contentLeft=margin,contentRight=width-margin;
    const int selectionWidth=std::clamp(width/128,2,8);
    const int logoColumnX=contentLeft+selectionWidth+std::max(8,line/2);
    const int countY=32+gap+line/2;
    const int top=countY+line/2+gap;
    const int bottom=height-ControlHints::height-line-gap*2;
    const auto description=consoleArtwork_.description(systems_->at(selectedIndex_).name);
    const bool compact=height<=360;
    const int captionHeight=description.empty()?0:(compact?1:3)*TTF_FontLineSkip(smallFont_)+gap;
    const auto preview=consoleArtwork_.bounds(width,height,compact?40:top,std::max(compact?40:top,bottom-line-gap-captionHeight),contentRight);
    const bool showPreview=consoleArtwork_.enabled() && preview.w>0 && preview.h>0 && preview.x>logoColumnX+gap;
    int listRight=showPreview?preview.x-consoleArtwork_.spacing(width):contentRight;
    const int available=std::max(1,bottom-top);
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
    for(int row=0;row<visible;++row) {
        const auto index=static_cast<std::size_t>(first+row);
        const SDL_Rect card{contentLeft,blockTop+row*(rowHeight+gap),std::max(1,contentRight-contentLeft),rowHeight};
        const bool selected=index==selectedIndex_;
        // Selezione: inchiostro ad alto contrasto sul riempimento d'accento.
        const auto rowColor=selected?UiStyle::selectionInk(colors_):colors_.label;
        if(selected) {
            SDL_Rect highlight=card;highlight.w=std::max(1,listRight-contentLeft);
            UiStyle::listFocus(renderer,highlight,colors_,selectionWidth);
            // Systems already has its immediate, one-shot 300 ms arrow cue.
            // Do not add the shared delayed sweep a second time on this row.
            const auto elapsed=SDL_GetTicks()-accentAt_;
            if(accentEnabled_ && elapsed<300){
                SDL_Rect previous;const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&previous);
                const int band=std::max(6,highlight.w/5);
                SDL_Rect sweep{highlight.x+int((highlight.w+band)*elapsed/300)-band,highlight.y,band,highlight.h};
                SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(renderer,&blend);
                SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
                // Soft white light, retaining the existing red arrow underneath.
                for(int i=0;i<12;++i){
                    SDL_Rect stripe{sweep.x+band*i/12,sweep.y,std::max(1,band*(i+1)/12-band*i/12),sweep.h};
                    if(SDL_IntersectRect(&stripe,&highlight,&stripe) && (!clipped || SDL_IntersectRect(&stripe,&previous,&stripe))){
                        SDL_RenderSetClipRect(renderer,&stripe);auto tint=colors_;
                        // Passata di luce sull'accento: alpha piu' alta della
                        // vecchia (era 4-8%), cosi' si vede su ogni tema.
                        const Uint8 alpha=Uint8(28+30*std::min(i,11-i)/11);
                        const auto ink=UiStyle::selectionInk(colors_);
                        tint.focus=SDL_Color{ink.r,ink.g,ink.b,alpha};
                        UiStyle::listFocus(renderer,highlight,tint,selectionWidth);
                    }
                }
                SDL_SetRenderDrawBlendMode(renderer,blend);
                SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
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
        const auto picture=consoleArtwork_.draw(renderer,selected.name,preview,animationAccent(),colors_.active);
        if(picture.w<=0){
            auto* texture=icon(renderer,static_cast<int>(selectedIndex_%icons_.size()),selected.name);
            const auto ink=icons_[selectedIndex_%icons_.size()].ink;
            const int labelSpace=line+gap*2;
            if(texture && ink.w>0 && ink.h>0){
                const float scale=std::min(float(preview.w)*0.70f/ink.w,float(std::max(1,preview.h-labelSpace))*0.8f/ink.h);
                SDL_Rect dest{0,0,std::max(1,int(ink.w*scale)),std::max(1,int(ink.h*scale))};
                dest.x=preview.x+(preview.w-dest.w)/2;dest.y=preview.y+(preview.h-labelSpace-dest.h)/2;
                SDL_SetTextureColorMod(texture,colors_.focus.r,colors_.focus.g,colors_.focus.b);
                SDL_RenderCopy(renderer,texture,&ink,&dest);SDL_SetTextureColorMod(texture,255,255,255);
            }
            textCache_[6].draw(renderer,itemFont_,tr(selected.fullName.c_str()),preview.x+preview.w/2,
                preview.y+preview.h-labelSpace/2,255,preview.w,line,TextAlign::Center,colors_.text);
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
    if(showPreview && !description.empty())drawDescription(renderer,tr(description.data()),
        {preview.x,preview.y+preview.h+gap,preview.w,captionHeight-gap});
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
    descriptionText_.clear();descriptionLines_.clear();descriptionWidth_=0;
    for(auto& text:descriptionTextures_)text.clear();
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
    const int lineHeight=TTF_FontLineSkip(smallFont_);
    if(bounds.h<lineHeight*2){
        descriptionTextures_[0].draw(renderer,smallFont_,text,bounds.x+bounds.w/2,bounds.y+lineHeight/2,255,bounds.w,lineHeight,TextAlign::Center,colors_.active);
        return;
    }
    if(descriptionText_!=text || descriptionWidth_!=bounds.w){
        descriptionText_=text;descriptionWidth_=bounds.w;
        descriptionLines_=wrapTextLines(smallFont_,text,bounds.w,4);
        if(descriptionLines_.size()>3){
            descriptionLines_.resize(3);auto& last=descriptionLines_.back();
            int w=0,h=0;
            while(!last.empty()){
                const auto candidate=last+"…";
                if(TTF_SizeUTF8(smallFont_,candidate.c_str(),&w,&h)==0 && w<=bounds.w)break;
                auto end=last.size()-1;while(end && (static_cast<unsigned char>(last[end])&0xc0)==0x80)--end;last.resize(end);
            }
            last+="…";
        }
    }
    for(std::size_t i=0;i<descriptionLines_.size();++i)
        descriptionTextures_[i].draw(renderer,smallFont_,descriptionLines_[i],bounds.x+bounds.w/2,
            bounds.y+int(i)*lineHeight+lineHeight/2,255,bounds.w,lineHeight,TextAlign::Center,colors_.active);
}
