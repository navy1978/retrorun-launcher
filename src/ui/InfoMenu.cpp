#include "MenuItemVisual.h"
#include "i18n/Messages.h"
#include "InfoMenu.h"
#include "QuickOverlayLayout.h"
#include "TextWrap.h"
#include "platform/SystemInfo.h"
#include "platform/GameFileInfo.h"
#include "ControlHints.h"
#include <sstream>
#include <iomanip>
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
    close();page_=Page::Menu; selected_=0;
    position_=0; fast_=false; lastTick_=SDL_GetTicks();
}
void InfoMenu::setThemeColors(const ThemeColors& colors)
{
    colors_=colors;clearBodyTextures();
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
    const auto status=statusProvider_?statusProvider_(clock24Hour_,dateFormat_):readQuickInfoStatus(clock24Hour_,dateFormat_);
    quickStatus_=status;
    std::vector<std::string> lines{
        status.localTime.empty()?tr("Unavailable"):status.localTime,
        status.localDate.empty()?tr("Unavailable"):status.localDate,
        status.ipAddress.empty()?tr("Offline"):status.ipAddress,
        status.batteryPercent<0?tr("Unavailable"):std::to_string(status.batteryPercent)+"%"+(status.charging?tr(" (charging)"):"")
    };
    if (lines==content_) return false;
    content_=std::move(lines);
    return true;
}
void InfoMenu::close() { page_=Page::Closed;clearBodyTextures();content_.clear();gameHeadings_.clear();gameArtwork_={};gameImage_.clear();expandedArtwork_=false; }

void InfoMenu::openGame(const Game& game,const std::string& system,bool favorite,
                        std::function<SDL_Texture*(SDL_Renderer*)> artwork,SDL_Point reference,const std::filesystem::path& romRoot)
{
    close();page_=Page::GameInfo;position_=0;gameArtwork_=std::move(artwork);gameShape_=reference;
    const auto add=[&](const char* label,const std::string& value) {
        if(value.empty())return;
        content_.push_back(tr(label));gameHeadings_.push_back(true);
        // Small independently wrapped textures also handle long descriptions.
        const std::size_t limit=std::min<std::size_t>(value.size(),65536);
        for(std::size_t at=0;at<limit;){
            auto end=std::min(at+512,limit);
            if(end<value.size())while(end>at && (static_cast<unsigned char>(value[end])&0xc0)==0x80)--end;
            if(end<=at)break;
            content_.push_back(value.substr(at,end-at));gameHeadings_.push_back(false);at=end;
        }
        if(value.size()>limit){content_.push_back(tr("Display truncated"));gameHeadings_.push_back(false);}
    };
    const auto bytes=[](std::uintmax_t value){std::ostringstream out;out<<std::fixed<<std::setprecision(2)<<double(value)/(1024*1024)<<" MiB ("<<value<<" B)";return out.str();};
    add("Name",game.name);add("System",system);
    add("Developer",game.developer);add("Publisher",game.publisher);add("Genre",game.genre);
    add("Release date",game.releaseDate);add("Players",game.players);
    if(game.rating>=0){std::ostringstream out;out<<std::fixed<<std::setprecision(2)<<game.rating;add("Rating",out.str());}
    add("Play count",std::to_string(game.playCount));add("Favorite",tr(favorite?"Yes":"No"));
    add("Description",game.description);add("Image",game.image);add("Marquee",game.marquee);add("Video",game.video);
    const auto file=readGameFileInfo(game.path,romRoot);
    add("Filename",file.filename);add("Format",file.format);add("Path",game.path);
    add("File size",file.bytes?bytes(*file.bytes):tr("Unavailable"));
    if(file.allocatedBytes)add("Allocated size",bytes(*file.allocatedBytes));
    if(!file.folder.empty()){
        add("Game folder",file.folder.string());
        add("Folder size",file.folderBytes?bytes(*file.folderBytes)+(file.folderPartial?std::string(" ")+tr("(partial; links excluded)"):""):tr("Unavailable"));
    }
}

void InfoMenu::handle(Action action)
{
    if (!isOpen()) return;
    if (action==Action::Back) {
        if(page_==Page::GameInfo && expandedArtwork_)expandedArtwork_=false;
        else close();return;
    }
    if(page_==Page::GameInfo){
        if(action==Action::Accept)expandedArtwork_=!expandedArtwork_;
        else if(!expandedArtwork_ && (action==Action::Up || action==Action::Down))
            position_=std::clamp(position_+(action==Action::Up?-48:48),0.0,double(std::max(0,bodyHeight_-gameViewportHeight_)));
        return;
    }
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
    if (content_.empty()) content_.emplace_back(tr("Credits file not available."));
}

void InfoMenu::prepareBody(SDL_Renderer* renderer,int width)
{
    if (bodyWidth_==width) return;
    for (auto& line : body_) {SDL_DestroyTexture(line.texture);SDL_DestroyTexture(line.value);}
    body_.clear(); bodyHeight_=0; bodyWidth_=width;
    for (std::size_t index=0;index<content_.size();++index) {
        const auto& text=content_[index];
        Line line; line.y=bodyHeight_;
        if (!text.empty()) {
            const bool prefix=page_==Page::Credits && text.compare(0,2,"# ")==0;
            const bool heading=prefix || (page_==Page::GameInfo && index<gameHeadings_.size() && gameHeadings_[index]);
            const auto color=heading?colors_.heading:colors_.text;
            const auto separator=page_==Page::Info?text.find(": "):std::string::npos;
            if(separator!=std::string::npos){
                const auto make=[&](const std::string& value,SDL_Color tint,int available,int& w,int& h){
                    std::string wrapped;
                    for(const auto& part:wrapTextLines(font_,value,available)){if(!wrapped.empty())wrapped+='\n';wrapped+=part;}
                    auto* surface=TTF_RenderUTF8_Blended_Wrapped(font_,wrapped.c_str(),tint,available);
                    if(!surface)return static_cast<SDL_Texture*>(nullptr);
                    w=surface->w;h=surface->h;auto* texture=SDL_CreateTextureFromSurface(renderer,surface);SDL_FreeSurface(surface);return texture;
                };
                line.texture=make(text.substr(0,separator+1),colors_.label,std::max(1,width*40/100),line.width,line.textHeight);
                line.value=make(text.substr(separator+2),colors_.text,std::max(1,width*57/100),line.valueWidth,line.valueHeight);
                line.height=std::max(line.textHeight,line.valueHeight);
                bodyHeight_+=std::max(24,line.height)+10;body_.push_back(line);continue;
            }
            std::string wrapped;
            for(const auto& part:wrapTextLines(font_,std::string_view(text).substr(prefix?2:0),width)) {if(!wrapped.empty())wrapped+='\n';wrapped+=part;}
            SDL_Surface* surface=TTF_RenderUTF8_Blended_Wrapped(font_,wrapped.c_str(),color,width);
            if (surface) {
                line.width=surface->w; line.height=line.textHeight=surface->h;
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
    auto*& pageFont=page_==Page::QuickInfo?quickFont_:font_;
    auto& attempted=page_==Page::QuickInfo?quickFontAttempted_:fontAttempted_;
    if (!attempted) {
        attempted=true;
        for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
            if (std::filesystem::exists(path)) pageFont=TTF_OpenFont(path,page_==Page::QuickInfo?QuickOverlayLayout::fontSize:18);
            if (pageFont) break;
        }
    }
    if (!pageFont) return;
    if (page_==Page::QuickInfo) {
        if (!iconsAttempted_) {
            iconsAttempted_=true;
            const auto theme=defaultThemeDirectory();
            const char* names[]={"clock.png","calendar.png","wifi.png","battery.png"};
            if (!theme.empty()) for (int i=0;i<4;++i)
                quickIcons_[i]=IMG_LoadTexture(renderer,(theme/"icons/status"/names[i]).c_str());
        }
        const QuickOverlayLayout layout(width,height);
        labels_[0].draw(renderer,pageFont,tr("QUICK INFO"),width/2,layout.titleY,255,layout.width-24,0,TextAlign::Center,colors_.text);
        static const char* names[]={"Time","Date","IP address","Battery"};
        const auto last=layout.row(3);
        SDL_Rect panel{layout.left,layout.rowTop-8,layout.width,last.y+last.h-layout.rowTop+16};
        SDL_SetRenderDrawColor(renderer,colors_.panel.r,colors_.panel.g,colors_.panel.b,colors_.panel.a);
        SDL_RenderFillRect(renderer,&panel);
        for (int row=0;row<4;++row) {
            const SDL_Rect card=layout.row(row);
            if(row>0){
                SDL_SetRenderDrawColor(renderer,colors_.separator.r,colors_.separator.g,colors_.separator.b,colors_.separator.a);
                SDL_RenderDrawLine(renderer,card.x+12,card.y-2,card.x+card.w-13,card.y-2);
            }
            const auto columns=layout.infoColumns(row);
            if (quickIcons_[row]) {
                SDL_SetTextureColorMod(quickIcons_[row],colors_.active.r,colors_.active.g,colors_.active.b);
                SDL_RenderCopy(renderer,quickIcons_[row],nullptr,&columns.icon);
                SDL_SetTextureColorMod(quickIcons_[row],255,255,255);
            }
            quickText_[row].draw(renderer,pageFont,tr(names[row]),columns.labelX,card.y+card.h/2,
                                 255,columns.labelWidth,card.h-6,TextAlign::Left,colors_.label);
            int valueWidth=columns.valueWidth;
            if(row==3 && quickStatus_.batteryPercent>=0) {
                const bool critical=quickStatus_.batteryPercent<=5 && !quickStatus_.charging;
                const auto accent=critical?colors_.focus:colors_.active;
                const int barWidth=std::min(48,valueWidth/3),barHeight=std::max(6,std::min(12,card.h/2));
                const SDL_Rect bar{columns.valueRight-valueWidth,card.y+(card.h-barHeight)/2,barWidth,barHeight};
                SDL_SetRenderDrawColor(renderer,colors_.label.r,colors_.label.g,colors_.label.b,255);SDL_RenderDrawRect(renderer,&bar);
                SDL_Rect terminal{bar.x+bar.w,bar.y+bar.h/3,2,std::max(1,bar.h/3)};SDL_RenderFillRect(renderer,&terminal);
                SDL_SetRenderDrawColor(renderer,accent.r,accent.g,accent.b,255);
                const int filled=(bar.w-4)*std::clamp(quickStatus_.batteryPercent,0,100)/100;
                if(filled>0){SDL_Rect fill{bar.x+2,bar.y+2,filled,std::max(1,bar.h-4)};SDL_RenderFillRect(renderer,&fill);}
                valueWidth=std::max(1,valueWidth-barWidth-8);
            }
            if (content_.size()==4)
                quickText_[4+row].draw(renderer,pageFont,content_[row],columns.valueRight,card.y+card.h/2,
                                       255,valueWidth,card.h-6,TextAlign::Right,colors_.text);
        }
        return;
    }
    const int panelWidth=std::max(1,std::min(400,width-32));
    labels_[0].draw(renderer,font_,page_==Page::Menu ? tr("ABOUT") : page_==Page::Info ? tr("SYSTEM INFO") : page_==Page::GameInfo?tr("GAME METADATA"):tr("CREDITS"),
                    width/2,height/7,255,width-32,0,TextAlign::Center,colors_.text);
    if (page_==Page::Menu) {
        for (int row=0;row<2;++row) {
            SDL_Rect rect{(width-panelWidth)/2,height*28/100+row*35,panelWidth,32};
            drawMenuItem(renderer,rect,{row==selected_,false,true},colors_);
            labels_[1+row].draw(renderer,font_,row==0 ? tr("Info") : tr("Credits"),rect.x+12,rect.y+16,255,rect.w-24,0,TextAlign::Left,colors_.text);
        }
    } else {
        const int margin=std::max(16,width/32);
        SDL_Rect viewport{margin,height/4,width-2*margin,height*3/5};
        if(page_==Page::GameInfo){
            const int top=height/5,bottom=height-ControlHints::height-margin;
            const int available=std::max(1,bottom-top),coverWidth=(width-3*margin)*45/100;
            SDL_Rect cover{margin,top,expandedArtwork_?width-2*margin:coverWidth,available};
            gameImage_.draw(renderer,gameArtwork_?gameArtwork_(renderer):nullptr,cover,font_,gameShape_);
            if(expandedArtwork_)return;
            viewport={margin*2+coverWidth,top,width-coverWidth-3*margin,available};
            gameViewportHeight_=available;
        }
        prepareBody(renderer,viewport.w);
        if(page_==Page::GameInfo)position_=std::clamp(position_,0.0,double(std::max(0,bodyHeight_-viewport.h)));
        const Uint32 now=SDL_GetTicks();
        if (page_==Page::Credits) {
            position_+=(now-lastTick_)*(fast_ ? 0.072 : 0.018);
            if (position_>bodyHeight_+viewport.h+48) position_=0;
        }
        lastTick_=now;
        SDL_Rect oldClip; SDL_RenderGetClipRect(renderer,&oldClip);
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        SDL_RenderSetClipRect(renderer,&viewport);
        for (const auto& line : body_) {
            const int y=viewport.y+line.y+(page_==Page::Credits ? viewport.h-static_cast<int>(position_) : page_==Page::GameInfo?-static_cast<int>(position_):0);
            if (!line.texture || y+line.height<=viewport.y || y>=viewport.y+viewport.h) continue;
            SDL_Rect dest{viewport.x+((page_==Page::GameInfo || page_==Page::Info)?0:(viewport.w-line.width)/2),y,line.width,line.textHeight};
            SDL_RenderCopy(renderer,line.texture,nullptr,&dest);
            if(line.value){SDL_Rect value{viewport.x+viewport.w-line.valueWidth,y,line.valueWidth,line.valueHeight};SDL_RenderCopy(renderer,line.value,nullptr,&value);}
        }
        SDL_RenderSetClipRect(renderer,clipped ? &oldClip : nullptr);
    }

}

void InfoMenu::clearBodyTextures()
{
    for (auto& label : labels_) label.clear();
    for (auto& line : body_) {SDL_DestroyTexture(line.texture);SDL_DestroyTexture(line.value);}
    body_.clear(); bodyWidth_=0; bodyHeight_=0;
}
void InfoMenu::clearTextures()
{
    clearBodyTextures();gameImage_.clear();
    for(auto& label:labels_)label.clear();
    for (auto& text:quickText_) text.clear();
    for (auto& icon:quickIcons_) { SDL_DestroyTexture(icon); icon=nullptr; }
    iconsAttempted_=false;
}
void InfoMenu::shutdown()
{
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_=nullptr; }
    if (quickFont_) { TTF_CloseFont(quickFont_); quickFont_=nullptr; }
    fontAttempted_=false; quickFontAttempted_=false;
}
