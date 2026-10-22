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

namespace {
SDL_Surface* readPng(const std::filesystem::path& path) {
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(fd<0)return nullptr;
    struct stat info{};unsigned char header[24]{};
    if(fstat(fd,&info)!=0 || !S_ISREG(info.st_mode) || info.st_size>16*1024*1024 || pread(fd,header,sizeof(header),0)!=sizeof(header)) {close(fd);return nullptr;}
    const unsigned char signature[]={137,80,78,71,13,10,26,10};
    if(!std::equal(std::begin(signature),std::end(signature),header) || header[12]!='I' || header[13]!='H' || header[14]!='D' || header[15]!='R') {close(fd);return nullptr;}
    const auto number=[&](int offset){return (Uint32(header[offset])<<24)|(Uint32(header[offset+1])<<16)|(Uint32(header[offset+2])<<8)|header[offset+3];};
    const auto width=number(16),height=number(20);
    if(!width || !height || width>4096 || height>4096 || Uint64(width)*height>4*1024*1024) {close(fd);return nullptr;}
    FILE* file=fdopen(fd,"rb");if(!file){close(fd);return nullptr;}
    SDL_RWops* stream=SDL_RWFromFP(file,SDL_TRUE);if(!stream){fclose(file);return nullptr;}
    return IMG_Load_RW(stream,1); // SDL_image owns/closes the same checked file.
}
}
bool ScreenshotView::initialize() {
    if(font_)return true;
    for(const char* path:{"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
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
void ScreenshotView::previous(){move(-1);}
void ScreenshotView::next(){move(1);}
void ScreenshotView::move(int direction) {
    if(catalog_.entries.size()<2)return;
    selected_=static_cast<std::size_t>((int(selected_)+int(catalog_.entries.size())+(direction<0?-1:1))%int(catalog_.entries.size()));
    clearTextures();
}
void ScreenshotView::clearTextures() {
    SDL_DestroyTexture(image_);image_=nullptr;attempted_=false;detailsDirty_=true;
    for(auto& text:text_)text.clear();missing_.clear();
}
void ScreenshotView::shutdown() {clearTextures();if(font_){TTF_CloseFont(font_);font_=nullptr;}}
void ScreenshotView::loadImage(SDL_Renderer* renderer,int width,int height) {
    if(attempted_ && viewportWidth_==width && viewportHeight_==height)return;
    SDL_DestroyTexture(image_);image_=nullptr;attempted_=true;viewportWidth_=width;viewportHeight_=height;
    imageWidth_=imageHeight_=0;if(catalog_.entries.empty())return;
    SDL_Surface* source=readPng(catalog_.entries[selected_].path);if(!source)return;
    const float scale=std::min({1.0f,float(width)/source->w,float(height)/source->h});
    const int targetWidth=std::max(1,int(source->w*scale)),targetHeight=std::max(1,int(source->h*scale));
    SDL_Surface* scaled=SDL_CreateRGBSurfaceWithFormat(0,targetWidth,targetHeight,32,SDL_PIXELFORMAT_RGBA32);
    if(scaled){SDL_SetSurfaceBlendMode(source,SDL_BLENDMODE_NONE);if(SDL_BlitScaled(source,nullptr,scaled,nullptr)==0)image_=SDL_CreateTextureFromSurface(renderer,scaled);SDL_FreeSurface(scaled);}
    SDL_FreeSurface(source);if(image_)SDL_QueryTexture(image_,nullptr,nullptr,&imageWidth_,&imageHeight_);
}
void ScreenshotView::prepareDetails() {
    if(!detailsDirty_ || catalog_.entries.empty())return;detailsDirty_=false;
    const auto& entry=catalog_.entries[selected_];filename_=entry.path.filename().string();const auto* local=std::localtime(&entry.modified);
    detail_=local?displayDate(*local,dateFormat_)+"  "+displayTime(*local,clock24Hour_):"";
    position_=std::to_string(selected_+1)+" / "+std::to_string(catalog_.entries.size());
    const int count=visibleCount_,first=std::clamp(int(selected_)-count/2,0,int(catalog_.entries.size())-count);
    for(int row=0;row<count;++row)filenames_[row]=catalog_.entries[first+row].path.filename().string();
}
void ScreenshotView::render(SDL_Renderer* renderer,int width,int height) {
    const int margin=std::max(12,width/32),line=font_?TTF_FontHeight(font_):24;
    const int top=32+line+margin,footer=height-ControlHints::height-margin;
    if(catalog_.entries.empty()) {
        text_[0].draw(renderer,font_,tr("No screenshots found"),width/2,height/2,200,width-2*margin,line);
        return;
    }
    const int imageBottom=footer-line*2;
    const int count=std::min(int(catalog_.entries.size()),std::clamp((imageBottom-top)/std::max(1,line+4),1,5));
    if(visibleCount_!=count){visibleCount_=count;detailsDirty_=true;}
    prepareDetails();loadImage(renderer,width,height);
    SDL_Rect bounds{margin,top,std::max(1,expanded_?width-2*margin:width*3/5-2*margin),std::max(1,imageBottom-top)};
    if(image_) {
        auto image=fittedArtworkRect(bounds,imageWidth_,imageHeight_);image.y=bounds.y+(bounds.h-image.h)/2;
        SDL_RenderCopy(renderer,image_,nullptr,&image);drawArtworkFrame(renderer,image);
    }else missing_.draw(renderer,nullptr,bounds,font_,{4,3});
    if(!expanded_) {
        const int left=width*3/5,available=std::max(1,width-left-margin);
        const int first=std::clamp(int(selected_)-count/2,0,int(catalog_.entries.size())-count);
        const int rowHeight=std::max(1,std::min(line+8,(imageBottom-top)/count));
        for(int row=0;row<count;++row) {
            const SDL_Rect card{left,top+row*rowHeight,available,rowHeight-2};
            if(first+row==int(selected_)){SDL_SetRenderDrawColor(renderer,195,0,25,255);SDL_RenderFillRect(renderer,&card);}
            text_[row].draw(renderer,font_,filenames_[row],card.x+4,card.y+card.h/2,255,card.w-8,card.h-4,TextAlign::Left);
        }
    }else text_[0].draw(renderer,font_,filename_,width/2,footer-line*3/2,220,width-2*margin,line);
    text_[5].draw(renderer,font_,detail_,margin,footer-line/2,200,width*3/4,line,TextAlign::Left);
    text_[6].draw(renderer,font_,position_,width-margin,footer-line/2,180,width/5,line,TextAlign::Right);
    if(catalog_.limited || catalog_.unavailable)text_[7].draw(renderer,font_,tr("Some images could not be listed"),width/2,32+line/2,180,width-2*margin,line);
}
