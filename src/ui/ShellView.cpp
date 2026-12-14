#include "ThemeFont.h"
#include "UiStyle.h"
#include "ShellView.h"
#include "i18n/Messages.h"
#include "ThemeAssets.h"
#include <algorithm>
#include <filesystem>
#include <cmath>

bool ShellView::initialize() {
    heading_.initialize();
    if (font_ && notificationFont_ && activeTabFont_) return true;
    for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
        if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path,UiStyle::footer);
        if (font_) { notificationFont_=TTF_OpenFont(path,UiStyle::secondary);activeTabFont_=TTF_OpenFont(path,UiStyle::footer+2);return notificationFont_ && activeTabFont_; }
    }
    return false;
}

void ShellView::renderNavigation(SDL_Renderer* renderer,int width,int height,Navigation::Section section,unsigned hiddenTabs) {
    (void)height;
    hiddenTabs=Navigation::validHiddenTabs(hiddenTabs);
    int visible=0;
    for(std::size_t i=0;i<Navigation::tabs.size();++i)
        if(!(hiddenTabs&Navigation::tabBit(i)))++visible;
    const int margin=std::max(12,width/32), cell=(width-2*margin)/visible;
    const int railY=::navigationHeight(activeThemeMetrics())-5;
    const SDL_Rect rail{margin,railY,width-2*margin,1};
    const SDL_Color railColor{colors_.focus.r,colors_.focus.g,colors_.focus.b,95};
    UiStyle::roundedRect(renderer,rail,railColor);
    const auto active=Navigation::tabIndex(section);
    for(std::size_t tab=0,i=0;tab<Navigation::tabs.size();++tab) {
        if(hiddenTabs&Navigation::tabBit(tab))continue;
        const bool selected=tab==active;
        const int center=margin+cell*static_cast<int>(i)+cell/2;
        text_[tab].draw(renderer,selected?activeTabFont_:font_,tr(Navigation::tabs[tab].label),center,::navigationHeight(activeThemeMetrics())/2,selected?255:175,cell-12,0,TextAlign::Center,colors_.text);
        if(selected) {
            // Same tab cells and hit/navigation model; only the active page has
            // an accent. No border closes it off from the content below.
            UiStyle::color(renderer,colors_.focus);
            SDL_Rect underline{margin+cell*static_cast<int>(i)+cell/8,railY-1,cell*3/4,std::max(2,UiStyle::footer/7)};
            SDL_RenderFillRect(renderer,&underline);
        }
        ++i;
    }
}

void ShellView::renderSection(SDL_Renderer* renderer,int width,int height,Navigation::Section section) {
    if (section!=Navigation::Section::Tools && section!=Navigation::Section::Extra) {
        if (section==Navigation::Section::Activity) {
            heading_.draw(renderer,width,tr("LAST PLAYED"),colors_.text);
            text_[5].draw(renderer,font_,tr("Play a game to start your activity."),width/2,height/2,160,width-32);
        }
        return;
    }
    setExtraMode(section==Navigation::Section::Extra);
    if (!toolsInitialized_) {
        toolsList_.initialize();
        toolsList_.configureConsoleArtwork(defaultThemeDirectory(),"tools");
        toolsList_.useMenuLabels(defaultThemeDirectory());
        toolsInitialized_=true; // Attempt font/theme discovery only once, even if unavailable.
    }
    if(toolsContentDirty_){
        tools_.resize(activeCount());
        const char* names[]={"settings","file-manager","internet-archive","media","scripts","backup","diagnostics","emulator-tests","logs","about","free-games","demoscene","ports","updates"};
        for(int row=0;row<activeCount();++row)tools_[row].name=names[activeId(row)];
        toolsList_.setSystems(&tools_);toolsContentDirty_=false;
    }
    // Labels follow the existing title case; action IDs do not depend on order.
    const char* labels[]={"Settings","File Manager","Internet Archive","Media","Scripts","Backup & Restore","Diagnostics","Emulator Test Suite","Logs","About","Free Games","Demo Scene","Ports","Updates"};
    for(int row=0;row<activeCount();++row)tools_[row].fullName=tr(labels[activeId(row)]);
    const auto position=toolPosition();
    if(toolsList_.selectedSystem()!=&tools_[position])toolsList_.selectSystem(tools_[position].name);
    toolsList_.setArtworkDirection(toolDirection_);
    toolsList_.render(renderer,width,height);
    toolDirection_=0;
}
void ShellView::renderBackground(SDL_Renderer* renderer,int width,int height,SDL_Color tint,Uint32 now,bool animate)
{
    if(!tint.a || width<=0 || height<=0)return;
    if(!backgroundGradient_){
        constexpr int size=96;
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,size,size,32,SDL_PIXELFORMAT_RGBA32);
        if(!surface)return;
        for(int y=0;y<size;++y){
            auto* row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(surface->pixels)+y*surface->pitch);
            for(int x=0;x<size;++x){
                const float u=float(x)/(size-1),v=float(y)/(size-1);
                const float phase=.65f*u+.35f*(1-v);
                const float sweep=.5f-.5f*std::cos(phase*6.2831853f);
                const float dx=(u-.56f)/.23f,dy=(v-.39f)/.22f;
                const float glow=std::exp(-.5f*(dx*dx+dy*dy));
                row[x]=SDL_MapRGBA(surface->format,255,255,255,Uint8((8+sweep*30+glow*155)*.78f));
            }
        }
        backgroundGradient_=SDL_CreateTextureFromSurface(renderer,surface);
        SDL_FreeSurface(surface);
        if(!backgroundGradient_)return;
        SDL_SetTextureBlendMode(backgroundGradient_,SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(2,0,12)
        SDL_SetTextureScaleMode(backgroundGradient_,SDL_ScaleModeLinear);
#endif
    }
    constexpr Uint32 cycleDuration=18000;
    constexpr float diagonal=.70710678f;
    constexpr float directions[8][2]={{0,-1},{diagonal,-diagonal},{1,0},{diagonal,diagonal},
        {0,1},{-diagonal,diagonal},{-1,0},{-diagonal,-diagonal}};
    const Uint32 cycle=now/cycleDuration;
    if(animate && backgroundDirection_<0){
        backgroundDirection_=std::uniform_int_distribution<int>(0,7)(backgroundRandom_);
    }else if(animate && cycle!=backgroundCycle_){
        backgroundDirection_=(backgroundDirection_+std::uniform_int_distribution<int>(1,7)(backgroundRandom_))%8;
    }
    backgroundCycle_=cycle;
    const Uint32 elapsed=now%cycleDuration;
    const float phase=std::min(elapsed,cycleDuration-elapsed)*6.2831853f/cycleDuration;
    const int driftX=std::max(1,width*48/100);
    const int driftY=std::max(1,height*54/100);
    // Each direction starts and ends at the same origin with zero velocity.
    const float travel=animate?.5f-.5f*std::cos(phase):0.f;
    const auto& direction=directions[std::max(0,backgroundDirection_)];
    const SDL_Rect destination{-driftX+int(std::lround(driftX*travel*direction[0])),
        -driftY+int(std::lround(driftY*travel*direction[1])),width+2*driftX,height+2*driftY};
    SDL_SetTextureColorMod(backgroundGradient_,tint.r,tint.g,tint.b);
    SDL_SetTextureAlphaMod(backgroundGradient_,tint.a);
    SDL_RenderCopy(renderer,backgroundGradient_,nullptr,&destination);
    if(animate)TextMotion::request(now,100);
}
void ShellView::clearTextures() {SDL_DestroyTexture(backgroundGradient_);backgroundGradient_=nullptr;heading_.clear(); toolsList_.clearTextures(); toast_.clearTextures(); footer_.clear(); for (auto& text:text_) text.clear(); }
void ShellView::shutdown() {heading_.shutdown();
    clearTextures();
    toolsList_.shutdown();
    toolsInitialized_=false;toolsContentDirty_=true;
    if (font_) { TTF_CloseFont(font_); font_=nullptr; }
    if(notificationFont_){TTF_CloseFont(notificationFont_);notificationFont_=nullptr;}
    if(activeTabFont_){TTF_CloseFont(activeTabFont_);activeTabFont_=nullptr;}
}

void ShellView::renderLocation(SDL_Renderer* renderer,int width,int height,const std::string& path){
    if(ControlHints::height==0)return;
    text_[8].draw(renderer,font_,path,width/2,height-ControlHints::height+std::max(10,UiStyle::footer/2+3),255,width-24,UiStyle::footer+2,TextAlign::Center,colors_.text);
}
