#include "ThemeFont.h"
#include "ScrollBar.h"
#include "UiStyle.h"
#include "ScreenshotView.h"
#include "ControlHints.h"
#include "i18n/Messages.h"
#include <SDL_image.h>
#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#include "PreviewPng.h"

bool ScreenshotView::initialize() {
    heading_.initialize();
    if(font_)return true;
    for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
        if(std::filesystem::exists(path))font_=TTF_OpenFont(path,UiStyle::menu);if(font_)break;
    }
    return font_!=nullptr;
}
void ScreenshotView::refresh(const std::vector<std::filesystem::path>& roots) {
    const auto old=selected_<catalog_.entries.size()?catalog_.entries[selected_].path:std::filesystem::path{};
    auto catalog=ScreenshotCatalog::scan(roots);const auto found=std::find_if(catalog.entries.begin(),catalog.entries.end(),[&](const ScreenshotEntry& entry){return entry.path==old;});
    selected_=found!=catalog.entries.end()?std::size_t(found-catalog.entries.begin()):std::min(selected_,catalog.entries.empty()?0:catalog.entries.size()-1);
    catalog_=std::move(catalog);loaded_=true;clearTextures();
}
void ScreenshotView::zoom(int direction){if(expanded_){zoom_=std::clamp(zoom_+direction,0,2);if(!zoom_)panX_=panY_=0;}}
void ScreenshotView::pan(int x,int y){if(zoomed()){panX_+=x*24;panY_+=y*24;}}
void ScreenshotView::previous(){move(-1);}
void ScreenshotView::next(){move(1);}
void ScreenshotView::move(int direction) {
    if(catalog_.entries.size()<2)return;
    selected_=static_cast<std::size_t>((int(selected_)+int(catalog_.entries.size())+(direction<0?-1:1))%int(catalog_.entries.size()));
    clearTextures();
}
void ScreenshotView::clearTextures() {heading_.clear();
    SDL_DestroyTexture(image_);image_=nullptr;attempted_=false;detailsDirty_=true;zoom_=panX_=panY_=0;
    for(auto& text:text_)text.clear();missing_.clear();
}
void ScreenshotView::shutdown() {heading_.shutdown();clearTextures();if(font_){TTF_CloseFont(font_);font_=nullptr;}}
void ScreenshotView::loadImage(SDL_Renderer* renderer,int width,int height) {
    if(attempted_ && viewportWidth_==width && viewportHeight_==height)return;
    SDL_DestroyTexture(image_);image_=nullptr;attempted_=true;viewportWidth_=width;viewportHeight_=height;
    imageWidth_=imageHeight_=0;if(catalog_.entries.empty())return;
    SDL_Surface* source=readPreviewPng(catalog_.entries[selected_].path);if(!source)return;
    image_=SDL_CreateTextureFromSurface(renderer,source);
    SDL_FreeSurface(source);if(image_)SDL_QueryTexture(image_,nullptr,nullptr,&imageWidth_,&imageHeight_);
}
void ScreenshotView::prepareDetails() {
    if(!detailsDirty_ || catalog_.entries.empty())return;detailsDirty_=false;
    const auto& entry=catalog_.entries[selected_];filename_=entry.gameLabel.empty()?entry.path.filename().string():entry.gameLabel;const auto* local=std::localtime(&entry.modified);
    detail_=local?displayDate(*local,dateFormat_)+"  "+displayTime(*local,clock24Hour_):"";
    position_=std::to_string(selected_+1)+" / "+std::to_string(catalog_.entries.size());
    const int count=visibleCount_,first=std::clamp(int(selected_)-count/2,0,int(catalog_.entries.size())-count);
    for(int row=0;row<count;++row)filenames_[row]=catalog_.entries[first+row].gameLabel.empty()?catalog_.entries[first+row].path.filename().string():catalog_.entries[first+row].gameLabel;
}
void ScreenshotView::render(SDL_Renderer* renderer,int width,int height) {
    const int margin=std::max(12,width/32),line=font_?TTF_FontHeight(font_):24;
    const int top=32+line+margin,footer=height-ControlHints::height-margin;
    if(!expanded_ || catalog_.entries.empty())heading_.draw(renderer,width,tr("SCREENSHOTS"),colors_.text);
    if(catalog_.entries.empty()) {
        text_[0].draw(renderer,font_,tr("No screenshots found"),width/2,height/2,200,width-2*margin,line,TextAlign::Center,colors_.text);
        return;
    }
    const int imageBottom=footer-line*2;
    const int count=std::min(int(catalog_.entries.size()),std::clamp((imageBottom-top)/std::max(1,line+4),1,5));
    if(visibleCount_!=count){visibleCount_=count;detailsDirty_=true;}
    prepareDetails();loadImage(renderer,width,height);
    SDL_Rect bounds{margin,top,std::max(1,expanded_?width-2*margin:width*3/5-2*margin),std::max(1,imageBottom-top)};
    if(image_) {
        auto image=fittedArtworkRect(bounds,imageWidth_,imageHeight_);image.y=bounds.y+(bounds.h-image.h)/2;
        const int multiplier=expanded_?(1<<zoom_):1;
        image.w*=multiplier;image.h*=multiplier;
        const int maxX=std::max(0,(image.w-bounds.w)/2),maxY=std::max(0,(image.h-bounds.h)/2);
        panX_=std::clamp(panX_,-maxX,maxX);panY_=std::clamp(panY_,-maxY,maxY);
        image.x=bounds.x+(bounds.w-image.w)/2-panX_;image.y=bounds.y+(bounds.h-image.h)/2-panY_;
        const auto clipped=SDL_RenderIsClipEnabled(renderer);SDL_Rect previous;SDL_RenderGetClipRect(renderer,&previous);
        SDL_Rect clip=bounds;if(clipped)SDL_IntersectRect(&bounds,&previous,&clip);SDL_RenderSetClipRect(renderer,&clip);
        SDL_RenderCopy(renderer,image_,nullptr,&image);drawArtworkFrame(renderer,image);
        SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
    }else missing_.draw(renderer,nullptr,bounds,font_,{4,3});
    if(!expanded_) {
        const int bar=ScrollBar::thickness(width);
        const int left=width*3/5,available=std::max(1,width-left-margin-(int(catalog_.entries.size())>count?bar+ScrollBar::gap:0));
        const int first=std::clamp(int(selected_)-count/2,0,int(catalog_.entries.size())-count);
        const int rowHeight=std::max(1,std::min(line+8,(imageBottom-top)/count));
        for(int row=0;row<count;++row) {
            const SDL_Rect card{left,top+row*rowHeight,available,rowHeight-2};
            if(first+row==int(selected_)){UiStyle::color(renderer,colors_.focus);SDL_RenderFillRect(renderer,&card);SelectionLight::draw(renderer,card);}
            text_[row].draw(renderer,font_,filenames_[row],card.x+4,card.y+card.h/2,255,card.w-8,card.h-4,TextAlign::Left,colors_.text);
        }
        ScrollBar::draw(renderer,{width-margin-bar,top,bar,count*rowHeight-2},catalog_.entries.size(),count,first,colors_);
    }else text_[0].draw(renderer,font_,filename_,width/2,footer-line*3/2,220,width-2*margin,line,TextAlign::Center,colors_.text);
    text_[5].draw(renderer,font_,detail_,margin,footer-line/2,200,width*3/4,line,TextAlign::Left,colors_.text);
    text_[6].draw(renderer,font_,position_,width-margin,footer-line/2,180,width/5,line,TextAlign::Right,colors_.text);
    if(catalog_.limited || catalog_.unavailable)text_[7].draw(renderer,font_,tr("Some images could not be listed"),width/2,top+line/2,180,width-2*margin,line,TextAlign::Center,colors_.text);
}
