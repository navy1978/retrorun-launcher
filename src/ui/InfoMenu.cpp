#include "ThemeFont.h"
#include "UiStyle.h"
#include "MenuItemVisual.h"
#include "i18n/Messages.h"
#include "InfoMenu.h"
#include "QuickOverlayLayout.h"
#include "TextWrap.h"
#include "ScrollBar.h"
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
bool InfoMenu::setInformation(SystemInformation information)
{
    bool same=information.fields.size()==information_.fields.size() && information.capacities.size()==information_.capacities.size();
    if(same)for(std::size_t i=0;i<information.fields.size();++i)
        same&=information.fields[i].label==information_.fields[i].label && information.fields[i].value==information_.fields[i].value;
    if(same)for(std::size_t i=0;i<information.capacities.size();++i){
        const auto& a=information.capacities[i];const auto& b=information_.capacities[i];
        same&=a.label==b.label && a.total==b.total && a.used==b.used && a.available==b.available && a.readOnly==b.readOnly && a.kind==b.kind;
    }
    if(same)return false;
    bool sameLayout=information.fields.size()==information_.fields.size() && information.capacities.size()==information_.capacities.size();
    if(sameLayout)for(std::size_t i=0;i<information.fields.size();++i)
        sameLayout&=information.fields[i].label==information_.fields[i].label && information.fields[i].value==information_.fields[i].value;
    if(sameLayout)for(std::size_t i=0;i<information.capacities.size();++i)
        sameLayout&=information.capacities[i].label==information_.capacities[i].label && information.capacities[i].readOnly==information_.capacities[i].readOnly && information.capacities[i].total>0 && information.capacities[i].kind==information_.capacities[i].kind;
    information_=std::move(information);
    if(sameLayout && page_==Page::Info && bodyWidth_>0){
        std::size_t index=0;for(auto& row:infoRows_)if(row.capacity && index<information_.capacities.size())setCapacityRow(row,information_.capacities[index++]);
        return true; // Preserve static text/label scroll timers and layout caches.
    }
    clearBodyTextures();
    if(page_==Page::Info)loadContent();
    return true;
}
void InfoMenu::openQuickInfo()
{
    close();page_=Page::QuickInfo;setQuickStatus({});
}
bool InfoMenu::setQuickStatus(const QuickInfoStatus& status)
{
    quickStatus_=status;
    std::vector<std::string> lines{
        status.localTime.empty()?tr("Unavailable"):status.localTime,
        status.localDate.empty()?tr("Unavailable"):status.localDate,
        status.ipAddress.empty()?tr("Offline"):status.ipAddress,
        status.batteryPercent<0?tr("Unavailable"):std::to_string(status.batteryPercent)+"%"+(status.charging?tr(" (charging)"):"")
    };
    if(lines==content_)return false;
    quickBatteryTextWidth_=-1;content_=std::move(lines);return true;
}
void InfoMenu::close() { ++revision_;page_=Page::Closed;clearBodyTextures();content_.clear();gameHeadings_.clear();gameArtwork_={};gameImage_.clear();expandedArtwork_=false; }

void InfoMenu::openGame(const Game& game,const std::string& system,bool favorite,
                        std::function<SDL_Texture*(SDL_Renderer*)> artwork,SDL_Point reference,const GameFileInfo& file)
{
    close();page_=Page::GameInfo;position_=0;gameArtwork_=std::move(artwork);gameShape_=reference;
    const auto add=[&](const char* label,const std::string& value) {
        if(value.empty())return;
        if(label){content_.push_back(tr(label));gameHeadings_.push_back(true);}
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
    descriptionBegin_=content_.size();
    add(nullptr,game.description);
    descriptionEnd_=content_.size();
    add("Image",game.image);add("Marquee",game.marquee);add("Video",game.video);
    for(const auto& core:file.savedCores)add("Saved-state core",core);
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
        else if(page_==Page::Info || page_==Page::Credits){
            page_=Page::Menu;clearBodyTextures();position_=0;fast_=false;lastTick_=SDL_GetTicks();++revision_;
        }else close();return;
    }
    if(page_==Page::GameInfo){
        if(action==Action::Accept)expandedArtwork_=!expandedArtwork_;
        else if(!expandedArtwork_ && (action==Action::Up || action==Action::Down))
            position_=std::clamp(position_+(action==Action::Up?-48:48),0.0,double(std::max(0,bodyHeight_-gameViewportHeight_)));
        return;
    }
    if (page_==Page::QuickInfo) return;
    if (page_==Page::Info) {
        if(action==Action::Up || action==Action::Down)
            position_=std::clamp(position_+(action==Action::Up?-48:48),0.0,double(std::max(0,bodyHeight_-infoViewportHeight_)));
        return;
    }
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
    if(page_==Page::Info){
        content_.clear();
        for(const auto& field:information_.fields)content_.push_back(std::string(tr(field.label.c_str()))+": "+field.value);
        return;
    }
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
    body_.clear(); infoRows_.clear(); bodyHeight_=0; infoLabelWidth_=0; bodyWidth_=width;
    for (std::size_t index=0;index<content_.size();++index) {
        const auto& text=content_[index];
        if(page_==Page::GameInfo && descriptionBegin_!=descriptionEnd_ &&
           (index==descriptionBegin_ || index==descriptionEnd_))bodyHeight_+=8;
        Line line; line.y=bodyHeight_;
        if (!text.empty()) {
            const bool prefix=page_==Page::Credits && text.compare(0,2,"# ")==0;
            const bool heading=prefix || (page_==Page::GameInfo && index<gameHeadings_.size() && gameHeadings_[index]);
            const auto color=heading?colors_.heading:colors_.text;
            const auto separator=page_==Page::Info?text.find(": "):std::string::npos;
            if(page_==Page::Info){
                infoRows_.emplace_back();auto& row=infoRows_.back();
                row.label=separator==std::string::npos?text:text.substr(0,separator+1);
                if(separator!=std::string::npos)row.value=text.substr(separator+2);
                int measured=0;if(TTF_SizeUTF8(font_,row.label.c_str(),&measured,nullptr)==0)infoLabelWidth_=std::max(infoLabelWidth_,measured);
                bodyHeight_+=std::max(24,TTF_FontHeight(font_))+10;
                continue;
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
    std::optional<CapacityKind> lastKind;
    if(page_==Page::Info)for(const auto& capacity:information_.capacities){
        if(!capacity.total)continue;
        if(!lastKind || *lastKind!=capacity.kind){
            infoRows_.emplace_back();auto& header=infoRows_.back();header.section=true;
            header.label=tr(capacity.kind==CapacityKind::Memory?"MEMORY":"STORAGE");
            bodyHeight_+=std::max(24,TTF_FontHeight(font_))+10+8;lastKind=capacity.kind;
        }
        infoRows_.emplace_back();auto& row=infoRows_.back();setCapacityRow(row,capacity);
        int measured=0;if(TTF_SizeUTF8(font_,row.label.c_str(),&measured,nullptr)==0)infoLabelWidth_=std::max(infoLabelWidth_,measured);
        bodyHeight_+=2*(std::max(24,TTF_FontHeight(font_))+10)+6;
    }
}

void InfoMenu::setCapacityRow(InfoRow& row,const CapacityInfo& capacity)
{
    const auto bytes=[](std::uint64_t value){std::ostringstream out;const bool gib=value>=1024ull*1024*1024;
        out<<std::fixed<<std::setprecision(gib?2:0)<<double(value)/(gib?1024.*1024*1024:1024.*1024)<<(gib?" GiB":" MiB");return out.str();};
    row.capacity=capacity;
    row.label=std::string(tr(capacity.label.c_str()))+(capacity.readOnly?" ("+std::string(tr("read-only"))+")":"");
    row.value=std::string(tr("Used"))+": "+bytes(capacity.used)+" / "+bytes(capacity.total);
    row.available=std::string(tr("Available"))+": "+bytes(capacity.available);
}

void InfoMenu::render(SDL_Renderer* renderer,int width,int height)
{
    if (!isOpen()) return;
    auto*& pageFont=page_==Page::QuickInfo?quickFont_:font_;
    auto& attempted=page_==Page::QuickInfo?quickFontAttempted_:fontAttempted_;
    if (!attempted) {
        attempted=true;
        for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
            if (std::filesystem::exists(path)) pageFont=TTF_OpenFont(path,UiStyle::menu);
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
                quickIcons_[i]=loadThemeTexture(renderer,std::string("icons/status/")+names[i],theme/"icons/status"/names[i]);
        }
        const QuickOverlayLayout layout(width,height);
        static const char* names[]={"Time","Date","IP address","Battery"};
        const auto panel=layout.panel(4,height,ControlHints::height);
        UiStyle::dialog(renderer,panel,colors_);
        labels_[0].draw(renderer,pageFont,tr("QUICK INFO"),width/2,layout.titleY,255,layout.width-24,0,TextAlign::Center,colors_.text);
        for (int row=0;row<4;++row) {
            const SDL_Rect card=layout.row(row);
            if(row>0){
                SDL_SetRenderDrawColor(renderer,colors_.separator.r,colors_.separator.g,colors_.separator.b,colors_.separator.a);
                SDL_RenderDrawLine(renderer,card.x+12,card.y-2,card.x+card.w-13,card.y-2);
            }
            const auto columns=layout.infoColumns(row);
            if (quickIcons_[row]) {
                SDL_SetTextureColorMod(quickIcons_[row],colors_.text.r,colors_.text.g,colors_.text.b);
                SDL_RenderCopy(renderer,quickIcons_[row],nullptr,&columns.icon);
                SDL_SetTextureColorMod(quickIcons_[row],255,255,255);
            }
            quickText_[row].draw(renderer,pageFont,tr(names[row]),columns.labelX,card.y+card.h/2,
                                 255,columns.labelWidth,card.h-6,TextAlign::Left,colors_.label);
            int valueWidth=columns.valueWidth;
            if(row==3 && quickStatus_.batteryPercent>=0) {
                const bool critical=quickStatus_.batteryPercent<=20;
                const int barWidth=std::min(48,valueWidth/3),barHeight=std::max(6,std::min(12,card.h/2));
                if(quickBatteryTextWidth_<0){quickBatteryTextWidth_=0;if(content_.size()==4)TTF_SizeUTF8(pageFont,content_[row].c_str(),&quickBatteryTextWidth_,nullptr);}
                const int textWidth=quickBatteryTextWidth_;
                const int rightTextWidth=std::min(std::max(1,textWidth),std::max(1,valueWidth-barWidth-8));
                const SDL_Rect bar{columns.valueRight-rightTextWidth-8-barWidth,card.y+(card.h-barHeight)/2,barWidth,barHeight};
                SDL_SetRenderDrawColor(renderer,colors_.label.r,colors_.label.g,colors_.label.b,255);SDL_RenderDrawRect(renderer,&bar);
                SDL_Rect terminal{bar.x+bar.w,bar.y+bar.h/3,2,std::max(1,bar.h/3)};SDL_RenderFillRect(renderer,&terminal);
                UiStyle::progress(renderer,{bar.x+2,bar.y+2,std::max(1,bar.w-4),std::max(1,bar.h-4)},quickStatus_.batteryPercent,colors_,critical);
                valueWidth=std::max(1,valueWidth-barWidth-8);
            }
            if (content_.size()==4)
                quickText_[4+row].draw(renderer,pageFont,content_[row],columns.valueRight,card.y+card.h/2,
                                       255,valueWidth,card.h-6,TextAlign::Right,colors_.text);
        }
        return;
    }
    const QuickOverlayLayout layout(width,height);
    if(page_==Page::Menu)UiStyle::dialog(renderer,layout.panel(2,height,ControlHints::height),colors_);
    else if(page_==Page::Info || page_==Page::Credits){
        const int margin=std::max(8,width/48),top=height/7-UiStyle::heading;
        UiStyle::dialog(renderer,{margin,top,width-2*margin,height-ControlHints::height-8-top},colors_);
    }
    labels_[0].draw(renderer,font_,page_==Page::Menu ? tr("ABOUT") : page_==Page::Info ? tr("SYSTEM INFO") : page_==Page::GameInfo?tr("GAME METADATA"):tr("CREDITS"),
                    width/2,page_==Page::Menu?layout.titleY:page_==Page::GameInfo?UiStyle::heading:height/7,255,width-32,0,TextAlign::Center,colors_.text);
    if (page_==Page::Menu) {
        for (int row=0;row<2;++row) {
            const auto rect=layout.row(row);
            drawMenuItem(renderer,rect,{row==selected_,false,true},colors_);
            labels_[1+row].draw(renderer,font_,row==0 ? tr("Info") : tr("Credits"),rect.x+12,rect.y+rect.h/2,255,rect.w-24,rect.h-4,TextAlign::Left,row==selected_?UiStyle::selectionInk(colors_):colors_.text);
        }
    } else {
        const int margin=std::max(16,width/32);
        SDL_Rect viewport{margin,height/4,width-2*margin,height*3/5};
        if(page_==Page::Credits)
            viewport.h=std::max(1,height-ControlHints::height-14-viewport.y);
        if(page_==Page::GameInfo){
            const int top=UiStyle::heading+TTF_FontHeight(font_)/2+UiStyle::rowGap,bottom=height-ControlHints::height-margin;
            const int available=std::max(1,bottom-top),coverWidth=(width-3*margin)*45/100;
            SDL_Rect cover{margin,top,expandedArtwork_?width-2*margin:coverWidth,available};
            gameImage_.draw(renderer,gameArtwork_?gameArtwork_(renderer):nullptr,cover,font_,gameShape_,false,0,colors_.focus);
            if(expandedArtwork_)return;
            viewport={margin*2+coverWidth,top,width-coverWidth-3*margin,available};
            gameViewportHeight_=available;
        }
        if(page_==Page::GameInfo){viewport.x+=6;viewport.w-=12;}
        const int scrollWidth=page_==Page::Info?ScrollBar::subduedThickness(width):ScrollBar::thickness(width);
        const SDL_Rect scrollTrack{viewport.x+viewport.w-scrollWidth,viewport.y,scrollWidth,viewport.h};
        if(page_!=Page::Credits)viewport.w=std::max(1,viewport.w-scrollTrack.w-ScrollBar::gap);
        prepareBody(renderer,viewport.w);
        if(page_==Page::Info){infoViewportHeight_=viewport.h;position_=std::clamp(position_,0.0,double(std::max(0,bodyHeight_-viewport.h)));}
        if(page_==Page::GameInfo)position_=std::clamp(position_,0.0,double(std::max(0,bodyHeight_-viewport.h)));
        const Uint32 now=SDL_GetTicks();
        if (page_==Page::Credits) {
            position_+=(now-lastTick_)*(fast_ ? 0.072 : 0.018);
            if (position_>bodyHeight_+viewport.h+48) position_=0;
        }
        lastTick_=now;
        SDL_Rect oldClip; SDL_RenderGetClipRect(renderer,&oldClip);
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        const SDL_Rect bodyClip=page_==Page::GameInfo?
            SDL_Rect{viewport.x-6,viewport.y,viewport.w+12,viewport.h}:viewport;
        SDL_RenderSetClipRect(renderer,&bodyClip);
        if(page_==Page::Info){
            const int rowHeight=std::max(24,TTF_FontHeight(font_))+10;
            const int labelWidth=std::min(infoLabelWidth_,viewport.w*40/100),valueWidth=std::max(1,viewport.w-labelWidth-UiStyle::padding);
            int y=viewport.y-static_cast<int>(position_);
            for(auto& row:infoRows_){
                const int itemHeight=row.section?rowHeight+8:row.capacity?2*rowHeight+6:rowHeight;
                if(y+itemHeight>viewport.y && y<viewport.y+viewport.h){
                    if(row.section){
                        row.labelText.draw(renderer,font_,row.label,viewport.x,y+rowHeight/2,255,viewport.w,rowHeight-10,TextAlign::Left,colors_.text,now);
                        UiStyle::color(renderer,colors_.separator);SDL_RenderDrawLine(renderer,viewport.x,y+rowHeight,viewport.x+viewport.w-1,y+rowHeight);
                        y+=itemHeight;continue;
                    }
                    row.labelText.draw(renderer,font_,row.label,viewport.x,y+rowHeight/2,255,row.value.empty()?viewport.w:labelWidth,rowHeight-10,TextAlign::Left,colors_.label,now);
                    row.valueText.draw(renderer,font_,row.value,viewport.x+viewport.w,y+rowHeight/2,255,valueWidth,rowHeight-10,TextAlign::Right,colors_.text,now);
                    if(row.capacity){
                        row.availableText.draw(renderer,font_,row.available,viewport.x+viewport.w,y+rowHeight+rowHeight/2,255,viewport.w,rowHeight-10,TextAlign::Right,colors_.label,now);
                        const auto& capacity=*row.capacity;
                        const int percent=static_cast<int>(100.*std::min(capacity.used,capacity.total)/capacity.total);
                        UiStyle::progress(renderer,{viewport.x,y+2*rowHeight,viewport.w,6},percent,colors_);
                    }
                }
                y+=itemHeight;
            }
        }
        if(page_==Page::GameInfo && !body_.empty()){
            const auto drawGroup=[&](std::size_t first,std::size_t end){
                if(first==end)return;
                const int top=body_[first].y;
                const auto& last=body_[end-1];
                const int bottom=last.y+std::max(24,last.height)+4;
                const SDL_Rect card{viewport.x-6,viewport.y+top-static_cast<int>(position_)-3,viewport.w+12,bottom-top+6};
                UiStyle::detailCard(renderer,card,colors_);
            };
            if(descriptionBegin_==descriptionEnd_)drawGroup(0,body_.size());
            else{
                drawGroup(0,descriptionBegin_);
                drawGroup(descriptionBegin_,descriptionEnd_);
                drawGroup(descriptionEnd_,body_.size());
            }
        }
        for (const auto& line : body_) {
            const int y=viewport.y+line.y+(page_==Page::Credits ? viewport.h-static_cast<int>(position_) : page_==Page::GameInfo?-static_cast<int>(position_):0);
            if (!line.texture || y+line.height<=viewport.y || y>=viewport.y+viewport.h) continue;
            SDL_Rect dest{viewport.x+((page_==Page::GameInfo || page_==Page::Info)?0:(viewport.w-line.width)/2),y,line.width,line.textHeight};
            SDL_RenderCopy(renderer,line.texture,nullptr,&dest);
            if(line.value){SDL_Rect value{viewport.x+viewport.w-line.valueWidth,y,line.valueWidth,line.valueHeight};SDL_RenderCopy(renderer,line.value,nullptr,&value);}
        }
        SDL_RenderSetClipRect(renderer,clipped ? &oldClip : nullptr);
        if(page_==Page::Info || page_==Page::GameInfo)
            ScrollBar::draw(renderer,scrollTrack,bodyHeight_,viewport.h,static_cast<int>(position_),colors_,page_==Page::Info);
    }

}

void InfoMenu::clearBodyTextures()
{
    for (auto& label : labels_) label.clear();
    for (auto& line : body_) {SDL_DestroyTexture(line.texture);SDL_DestroyTexture(line.value);}
    body_.clear(); infoRows_.clear(); bodyWidth_=0; bodyHeight_=0;
}
void InfoMenu::clearTextures()
{
    quickBatteryTextWidth_=-1;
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
