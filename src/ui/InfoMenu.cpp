#include "InfoMenu.h"
#include "platform/SystemInfo.h"
#include "ThemeAssets.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace {
std::filesystem::path executableDirectory()
{
    char* base=SDL_GetBasePath();
    std::filesystem::path directory=base ? base : ".";
    SDL_free(base);
    return directory;
}
}

void InfoMenu::open()
{
    clearBodyTextures(); content_.clear(); page_=Page::Menu; selected_=0;
    position_=0; fast_=false; lastTick_=SDL_GetTicks();
}
const std::vector<std::string>& InfoMenu::staticInformation()
{
    if (staticInfo_.empty()) staticInfo_=readSystemInformation(executableDirectory());
    return staticInfo_;
}
void InfoMenu::openQuickInfo()
{
    close(); page_=Page::QuickInfo; sampledOnce_=false;
    update(SDL_GetTicks());
}
bool InfoMenu::update(Uint32 now)
{
    if (page_!=Page::QuickInfo || (sampledOnce_ && now-sampled_<5000)) return false;
    sampled_=now; sampledOnce_=true;
    const auto status=readQuickInfoStatus();
    std::vector<std::string> lines{
        status.localTime.empty()?"Unavailable":status.localTime,
        status.localDate.empty()?"Unavailable":status.localDate,
        status.ipAddress.empty()?"Offline":status.ipAddress,
        status.batteryPercent<0?"Unavailable":std::to_string(status.batteryPercent)+"%"+(status.charging?" (charging)":"")
    };
    if (lines==content_) return false;
    content_=std::move(lines);
    return true;
}
void InfoMenu::close() { page_=Page::Closed; clearBodyTextures(); content_.clear(); }

void InfoMenu::handle(Action action)
{
    if (!isOpen()) return;
    if (action==Action::Back) { close(); return; }
    if (page_==Page::QuickInfo) return;
    if (page_==Page::Menu) {
        if (action==Action::Up || action==Action::Down) selected_=1-selected_;
        else if (action==Action::Accept) {
            page_=selected_==0 ? Page::Info : Page::Credits;
            clearBodyTextures(); loadContent(); position_=0; lastTick_=SDL_GetTicks(); fast_=false;
        }
    } else if (page_==Page::Credits && action==Action::Accept) {
        // Account for elapsed time at the old speed before changing it.
        const Uint32 now=SDL_GetTicks();
        position_+=(now-lastTick_)*(fast_ ? 0.072 : 0.018);
        lastTick_=now; fast_=!fast_;
    }
}

void InfoMenu::loadContent()
{
    if (page_==Page::Info) { content_=staticInformation(); return; }
    const auto base=executableDirectory();
    for (const auto& path : {base/"resources/credits.txt",base/"../resources/credits.txt",
                            std::filesystem::path("/usr/share/retrorun-launcher/credits.txt")}) {
        std::ifstream file(path);
        if (!file) continue;
        std::string line;
        while (std::getline(file,line) && content_.size()<512) {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (line.size()>2048) line.resize(2048);
            content_.push_back(line);
        }
        break;
    }
    if (content_.empty()) content_.emplace_back("Credits file not available.");
}

void InfoMenu::prepareBody(SDL_Renderer* renderer,int width)
{
    if (bodyWidth_==width) return;
    for (auto& line : body_) SDL_DestroyTexture(line.texture);
    body_.clear(); bodyHeight_=0; bodyWidth_=width;
    for (const auto& text : content_) {
        Line line; line.y=bodyHeight_;
        if (!text.empty()) {
            SDL_Surface* surface=TTF_RenderUTF8_Blended_Wrapped(font_,text.c_str(),SDL_Color{225,225,230,255},width);
            if (surface) {
                line.width=surface->w; line.height=surface->h;
                line.texture=SDL_CreateTextureFromSurface(renderer,surface);
                SDL_FreeSurface(surface);
            }
        }
        bodyHeight_+=std::max(24,line.height)+10;
        body_.push_back(line);
    }
}

void InfoMenu::render(SDL_Renderer* renderer,int width,int height)
{
    if (!isOpen()) return;
    if (!fontAttempted_) {
        fontAttempted_=true;
        for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
            if (std::filesystem::exists(path)) font_=TTF_OpenFont(path,18);
            if (font_) break;
        }
    }
    if (!font_) return;
    if (page_==Page::QuickInfo) {
        if (!iconsAttempted_) {
            iconsAttempted_=true;
            const auto theme=defaultThemeDirectory();
            const char* names[]={"clock.png","calendar.png","wifi.png","battery.png"};
            if (!theme.empty()) for (int i=0;i<4;++i)
                quickIcons_[i]=IMG_LoadTexture(renderer,(theme/"icons/status"/names[i]).c_str());
        }
        const int panel=std::max(1,std::min(460,width-32));
        const int left=(width-panel)/2, top=std::max(16,(height-300)/2);
        SDL_SetRenderDrawColor(renderer,24,24,29,255);
        SDL_Rect background{left,top,panel,300}; SDL_RenderFillRect(renderer,&background);
        labels_[0].draw(renderer,font_,"QUICK INFO",width/2,top+27,255,panel-32);
        static const std::string names[]={"Time","Date","IP address","Battery"};
        for (int row=0;row<4;++row) {
            const int y=top+53+row*49;
            SDL_SetRenderDrawColor(renderer,33,33,39,255);
            SDL_Rect card{left+12,y,panel-24,43}; SDL_RenderFillRect(renderer,&card);
            if (quickIcons_[row]) {
                SDL_Rect icon{left+24,y+7,28,28};
                SDL_RenderCopy(renderer,quickIcons_[row],nullptr,&icon);
            }
            quickText_[row].draw(renderer,font_,names[row],left+panel/4,y+21,145,panel/4-20);
            if (content_.size()==4)
                quickText_[4+row].draw(renderer,font_,content_[row],left+panel*71/100,y+21,255,panel*48/100-20);
        }
        labels_[4].draw(renderer,font_,"B / SELECT: close",width/2,top+276,145,panel-32);
        return;
    }
    const int panelWidth=std::max(1,std::min(400,width-32));
    labels_[0].draw(renderer,font_,page_==Page::Menu ? "ABOUT" : page_==Page::Info ? "SYSTEM INFO" : "CREDITS",
                    width/2,height/7,255,width-32);
    if (page_==Page::Menu) {
        for (int row=0;row<2;++row) {
            SDL_Rect rect{(width-panelWidth)/2,height*28/100+row*35,panelWidth,32};
            if (row==selected_) SDL_SetRenderDrawColor(renderer,195,0,25,255);
            else SDL_SetRenderDrawColor(renderer,30,30,30,255);
            SDL_RenderFillRect(renderer,&rect);
            labels_[1+row].draw(renderer,font_,row==0 ? "Info" : "Credits",width/2,rect.y+16);
        }
    } else {
        const int margin=std::max(16,width/32);
        SDL_Rect viewport{margin,height/4,width-2*margin,height*3/5};
        prepareBody(renderer,viewport.w);
        const Uint32 now=SDL_GetTicks();
        if (page_==Page::Credits) {
            position_+=(now-lastTick_)*(fast_ ? 0.072 : 0.018);
            if (position_>bodyHeight_+48) position_=-viewport.h/2.0;
        }
        lastTick_=now;
        SDL_Rect oldClip; SDL_RenderGetClipRect(renderer,&oldClip);
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        SDL_RenderSetClipRect(renderer,&viewport);
        for (const auto& line : body_) {
            const int y=viewport.y+line.y-(page_==Page::Credits ? static_cast<int>(position_) : 0);
            if (!line.texture || y+line.height<=viewport.y || y>=viewport.y+viewport.h) continue;
            SDL_Rect dest{viewport.x+(viewport.w-line.width)/2,y,line.width,line.height};
            SDL_RenderCopy(renderer,line.texture,nullptr,&dest);
        }
        SDL_RenderSetClipRect(renderer,clipped ? &oldClip : nullptr);
    }
    labels_[4].draw(renderer,font_,page_==Page::Credits ? (fast_ ? "A: normal speed   B: back" : "A: faster   B: back") :
                    page_==Page::Menu ? "A: select   B: back" : "B: back",width/2,height*94/100,145,width-32);
}

void InfoMenu::clearBodyTextures()
{
    for (auto& label : labels_) label.clear();
    for (auto& line : body_) SDL_DestroyTexture(line.texture);
    body_.clear(); bodyWidth_=0; bodyHeight_=0;
}
void InfoMenu::clearTextures()
{
    clearBodyTextures();
    for (auto& text:quickText_) text.clear();
    for (auto& icon:quickIcons_) { SDL_DestroyTexture(icon); icon=nullptr; }
    iconsAttempted_=false;
}
void InfoMenu::shutdown()
{
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_=nullptr; }
    fontAttempted_=false;
}
