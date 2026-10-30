#include "ThemeFont.h"
#include "UiStyle.h"
#include "LogMenu.h"
#include "QuickOverlayLayout.h"
#include "MenuItemVisual.h"
#include "ControlHints.h"
#include "TextWrap.h"
#include "ScrollBar.h"
#include "i18n/Messages.h"
#include <algorithm>

void LogMenu::open(const std::filesystem::path& config,const std::filesystem::path& testLog){
    close();open_=true;config_=config;testLog_=testLog;selected_=0;status_.clear();
    try{diagnostics_=RetroRunDiagnostics::load(config_);}catch(const std::exception&){status_=tr("RetroRun configuration is unavailable");}
}
void LogMenu::close(){open_=false;viewer_=false;triggerDirection_=0;reader_.close();page_={};lines_.clear();wrappedWidth_=0;for(auto& text:visible_)text.clear();}
bool LogMenu::scrollPage(int direction){
    const int maximum=std::max(0,int(lines_.size())-rows_),step=std::max(1,rows_-1);
    if(direction<0 && scroll_>0){scroll_=std::max(0,scroll_-step);return true;}
    if(direction>0 && scroll_<maximum){scroll_=std::min(maximum,scroll_+step);return true;}
    if(direction<0 && page_.older){loadPage(-1);return true;}
    if(direction>0 && page_.newer){loadPage(1);return true;}
    return false;
}
void LogMenu::setPageTriggers(bool up,bool down,Uint32 now){
    const int direction=isViewer() && up!=down?(up?-1:1):0;
    if(direction==triggerDirection_)return;
    triggerDirection_=direction;triggerAt_=now;triggerRepeating_=false;
    if(direction)scrollPage(direction);
}
bool LogMenu::updatePaging(Uint32 now){
    if(!isViewer() || !triggerDirection_ || now-triggerAt_<(triggerRepeating_?120u:350u))return false;
    triggerAt_=now;triggerRepeating_=true;return scrollPage(triggerDirection_);
}
void LogMenu::loadPage(int direction){
    page_=direction<0?reader_.older():direction>0?reader_.newer():reader_.latest();
    wrappedWidth_=0;scroll_=0;alignEnd_=direction<=0;
}
LogMenu::Result LogMenu::handle(Action action){
    if(!open_)return Result::None;
    if(viewer_){
        if(action==Action::Back){viewer_=false;triggerDirection_=0;reader_.close();lines_.clear();for(auto& text:visible_)text.clear();}
        else if(action==Action::Up)scroll_=std::max(0,scroll_-1);
        else if(action==Action::Down)scroll_=std::min(std::max(0,int(lines_.size())-rows_),scroll_+1);
        else if(action==Action::Left && page_.older)loadPage(-1);
        else if(action==Action::Right && page_.newer)loadPage(1);
        else if(action==Action::PageUp)scrollPage(-1);
        else if(action==Action::PageDown)scrollPage(1);
        else if(action==Action::Accept)loadPage(0);
        return Result::None;
    }
    if(action==Action::Back){close();return Result::None;}
    if(action==Action::Up || action==Action::Down)selected_=(selected_+(action==Action::Up?4:1))%5;
    if(action!=Action::Accept)return Result::None;
    if(selected_<2 || selected_==4){
        if(selected_==0)reader_.openSystem();
        else if(selected_==4)reader_.openFile(testLog_);
        else reader_.openFile(config_.empty()?std::filesystem::path{}:config_.parent_path()/"retrorun.log");
        viewer_=true;loadPage(0);return Result::None;
    }
    try{
        if(selected_==2)RetroRunDiagnostics::setLevel(config_,diagnostics_.level=="DEBUG"?"ERROR":"DEBUG");
        else RetroRunDiagnostics::setFileLogging(config_,!diagnostics_.fileLogging);
        diagnostics_=RetroRunDiagnostics::load(config_);status_=tr("Changes apply to the next game");return Result::Saved;
    }catch(const std::exception&){status_=tr("Could not save RetroRun settings");return Result::Failed;}
}
void LogMenu::prepareLines(int width){
    if(wrappedWidth_==width)return;
    wrappedWidth_=width;
    auto text=!page_.error.empty()?tr(page_.error.c_str()):page_.text.empty()?tr("No log entries"):page_.text;
    if(selected_==1 && page_.error=="Game log is not available yet"){text+='\n';text+=tr("Enable game logging, then launch a game.");}
    lines_=wrapTextLines(bodyFont_,text,width);
}
void LogMenu::render(SDL_Renderer* renderer,int width,int height){
    if(!open_)return;
    if(!fontAttempted_){
        fontAttempted_=true;
        for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}))
            if(std::filesystem::exists(path)){font_=TTF_OpenFont(path,QuickOverlayLayout::fontSize);bodyFont_=TTF_OpenFont(path,UiStyle::log);if(font_ && bodyFont_)break;
                if(font_)TTF_CloseFont(font_);if(bodyFont_)TTF_CloseFont(bodyFont_);font_=bodyFont_=nullptr;}
    }
    if(!font_ || !bodyFont_)return;
    if(!viewer_){
        const QuickOverlayLayout layout(width,height);
        UiStyle::dialog(renderer,layout.panel(6,height,ControlHints::height),colors_);
        labels_[0].draw(renderer,font_,tr("LOGS"),width/2,layout.titleY,255,layout.width-24,0,TextAlign::Center,colors_.text);
        const char* names[]={"System log","Last game log","RetroRun FE log level","Game logging","Emulator Test Suite log"};
        for(int row=0;row<5;++row){
            const auto rect=layout.row(row);const bool selected=row==selected_;
            drawMenuItem(renderer,rect,{selected,false,true},colors_);
            const int valueWidth=row<2 || row==4?0:rect.w*28/100;
            labels_[1+row].draw(renderer,font_,tr(names[row]),rect.x+12,rect.y+rect.h/2,255,rect.w-24-valueWidth,rect.h-4,TextAlign::Left,colors_.text);
            if(row==2 || row==3)labels_[6+row-2].draw(renderer,font_,row==2?diagnostics_.level:tr(diagnostics_.fileLogging?"On":"Off"),rect.x+rect.w-12,rect.y+rect.h/2,255,valueWidth-4,rect.h-4,TextAlign::Right,row==3 && !diagnostics_.fileLogging?colors_.label:colors_.active);
        }
        labels_[8].draw(renderer,bodyFont_,status_,width/2,layout.row(5).y+layout.rowHeight/2,200,layout.width);
        return;
    }
    labels_[0].draw(renderer,font_,tr(selected_==0?"SYSTEM LOG":selected_==4?"EMULATOR TEST SUITE LOG":"LAST GAME LOG"),width/2,height/8,255,width-32);
    const int margin=std::max(12,width/32),top=height/5;
    SDL_Rect viewport{margin,top,std::max(1,width-2*margin),std::max(1,height-ControlHints::height-12-top)};
    const SDL_Rect track{viewport.x+viewport.w-ScrollBar::thickness(width),viewport.y,ScrollBar::thickness(width),viewport.h};
    viewport.w=std::max(1,viewport.w-track.w-ScrollBar::gap);
    const int lineHeight=TTF_FontLineSkip(bodyFont_)+3;
    rows_=std::max(1,std::min(128,viewport.h/std::max(1,lineHeight)));prepareLines(viewport.w);
    if(alignEnd_){scroll_=std::max(0,int(lines_.size())-rows_);alignEnd_=false;}
    if(visible_.size()<std::size_t(rows_))visible_.resize(rows_);
    scroll_=std::clamp(scroll_,0,std::max(0,int(lines_.size())-rows_));
    SDL_Rect previous{};const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&previous);SDL_RenderSetClipRect(renderer,&viewport);
    for(int row=0;row<rows_ && scroll_+row<int(lines_.size());++row)
        visible_[row].draw(renderer,bodyFont_,lines_[scroll_+row],viewport.x,viewport.y+row*lineHeight+lineHeight/2,255,0,lineHeight,TextAlign::Left,colors_.text);
    SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
    // Continuation sentinels indicate unloaded older/newer chunks without
    // pretending to know the journal's total length or reading it eagerly.
    ScrollBar::draw(renderer,track,std::max(rows_,int(lines_.size()))+int(page_.older)+int(page_.newer),rows_,scroll_+int(page_.older),colors_);
}
void LogMenu::clearTextures(){for(auto& text:labels_)text.clear();for(auto& text:visible_)text.clear();wrappedWidth_=0;}
void LogMenu::shutdown(){close();clearTextures();if(font_)TTF_CloseFont(font_);if(bodyFont_)TTF_CloseFont(bodyFont_);font_=bodyFont_=nullptr;fontAttempted_=false;}
