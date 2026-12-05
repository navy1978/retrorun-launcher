#include "ThemeFont.h"
#include "TextEntry.h"
#include "UiStyle.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <filesystem>
#include <cstring>
namespace {
const std::string letters="1234567890qwertyuiopasdfghjkl-zxcvbnm._@";
const std::string symbols="!@#$%^&*()[]{}<>+=?:;/'\"\\|~`,-._01234567";
}
void TextEntry::open(std::string title,std::string value,bool secret,std::size_t maximumLength){
    if(open_)close();
    maximumLength_=std::clamp<std::size_t>(maximumLength,1,1024);
    title_=std::move(title);value_=std::move(value);if(value_.size()>maximumLength_)value_.clear();
    cursor_=value_.size();previewWidth_=-1;
    secret_=secret;reveal_=false;selected_=0;upper_=symbols_=false;open_=true;clearTextures();SDL_StartTextInput();
}
void TextEntry::close(){deleteRepeat_=DeleteRepeat::None;submitting_=false;error_.clear();open_=false;reveal_=false;std::fill(value_.begin(),value_.end(),'\0');value_.clear();std::fill(preview_.begin(),preview_.end(),'\0');preview_.clear();cursor_=0;clearTextures();SDL_StopTextInput();}
void TextEntry::clearTextures(){for(auto& item:text_)item.clear();status_.clear();}
void TextEntry::reloadThemeFonts(){
    clearTextures();
    previewWidth_=-1;
    if(font_){TTF_CloseFont(font_);font_=nullptr;}
    if(statusFont_){TTF_CloseFont(statusFont_);statusFont_=nullptr;}
}
void TextEntry::shutdown(){if(open_)close();reloadThemeFonts();}
void TextEntry::setSubmitting(){
    submitting_=true;
    error_.clear();
    if(reveal_){reveal_=false;previewWidth_=-1;text_[51].clear();}
}
void TextEntry::showError(std::string message){
    submitting_=false;
    error_=std::move(message);
}
bool TextEntry::text(const char* data){
    if(!open_ || submitting_ || !data)return false;
    const auto size=strnlen(data,maximumLength_+1);if(!size || size>maximumLength_ || value_.size()+size>maximumLength_)return false;
    for(std::size_t i=0;i<size;++i)if(static_cast<unsigned char>(data[i])<32)return false;
    value_.insert(cursor_,data,size);cursor_+=size;previewWidth_=-1;return true;
}
void TextEntry::beginDeleteRepeat(bool virtualKey,Uint32 now){
    if(open_ && !submitting_ && (!virtualKey || selected_==41)){
        deleteRepeat_=virtualKey?DeleteRepeat::Virtual:DeleteRepeat::Shortcut;
        deleteRepeatAt_=now+350;
    }
}
bool TextEntry::updateDeleteRepeat(bool acceptHeld,bool deleteHeld,Uint32 now){
    if(deleteRepeat_==DeleteRepeat::None)return false;
    const bool held=deleteRepeat_==DeleteRepeat::Virtual?(acceptHeld && selected_==41):deleteHeld;
    if(!open_ || submitting_ || !held){deleteRepeat_=DeleteRepeat::None;return false;}
    if(!cursor_ || !SDL_TICKS_PASSED(now,deleteRepeatAt_))return false;
    deleteRepeatAt_=now+65;
    return key(SDLK_BACKSPACE)==Result::Changed;
}
TextEntry::Result TextEntry::key(SDL_Keycode key){
    if(!open_)return Result::None;
    if(key==SDLK_ESCAPE)return Result::Cancel;
    if(submitting_)return Result::None;
    const auto previous=[&](std::size_t at){if(!at)return at;--at;while(at>0 && (static_cast<unsigned char>(value_[at])&0xc0)==0x80)--at;return at;};
    const auto next=[&](std::size_t at){if(at>=value_.size())return at;++at;while(at<value_.size() && (static_cast<unsigned char>(value_[at])&0xc0)==0x80)++at;return at;};
    const auto erase=[&]{if(!cursor_)return;const auto at=previous(cursor_);value_.erase(at,cursor_-at);cursor_=at;previewWidth_=-1;};
    if(key==SDLK_HOME || key==SDLK_END || key==SDLK_F2 || (key==SDLK_F3 && !secret_)){
        cursor_=key==SDLK_HOME?0:key==SDLK_END?value_.size():key==SDLK_F2?previous(cursor_):next(cursor_);
        previewWidth_=-1;return Result::Changed;
    }
    if(key==SDLK_DELETE){value_.erase(cursor_,next(cursor_)-cursor_);previewWidth_=-1;return Result::Changed;}
    if(key==SDLK_BACKSPACE){erase();return Result::Changed;}
    if(key==SDLK_TAB){upper_=!upper_;return Result::Changed;}
    if(key==SDLK_F3 && secret_){reveal_=!reveal_;previewWidth_=-1;text_[51].clear();return Result::Changed;}
    const int actions=secret_?6:5,count=40+actions;
    if(key==SDLK_LEFT)selected_=(selected_+count-1)%count;
    else if(key==SDLK_RIGHT)selected_=(selected_+1)%count;
    else if(key==SDLK_UP)selected_=selected_<10?40+selected_*actions/10:selected_>=40?30+std::min(9,(selected_-40)*10/actions):selected_-10;
    else if(key==SDLK_DOWN)selected_=selected_>=40?std::min(9,(selected_-40)*10/actions):selected_>=30?40+(selected_-30)*actions/10:selected_+10;
    else if(key==SDLK_KP_ENTER)return Result::Accept;
    else if(key==SDLK_RETURN || key==SDLK_SPACE){
        if(selected_==45 && secret_){reveal_=!reveal_;previewWidth_=-1;text_[51].clear();return Result::Changed;}
        if(selected_==43)return Result::Accept;
        if(selected_==44)return Result::Cancel;
        if(selected_==40){text(" ");return Result::Changed;}
        if(selected_==41){erase();return Result::Changed;}
        if(selected_==42){symbols_=!symbols_;return Result::Changed;}
        const auto& keyboard=symbols_?symbols:letters;
        if(static_cast<std::size_t>(selected_)<keyboard.size()){
            char letter=keyboard[selected_];if(upper_ && letter>='a' && letter<='z')letter=char(letter-'a'+'A');
            char buffer[2]{letter,0};text(buffer);return Result::Changed;
        }
    }
    return Result::None;
}
void TextEntry::render(SDL_Renderer* renderer,int width,int height){
    if(!open_)return;
    if(!font_)for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})){
        if(std::filesystem::is_regular_file(path))font_=TTF_OpenFont(path,UiStyle::menu);
        if(font_){statusFont_=TTF_OpenFont(path,UiStyle::secondary);break;}
    }
    if(!font_)return;
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);UiStyle::color(renderer,{0,0,0,205});SDL_Rect shade{0,0,width,height};SDL_RenderFillRect(renderer,&shade);
    const int margin=std::max(8,width/24),top=std::max(8,height/12),bottom=height-std::max(8,height/12);
    SDL_Rect panel{margin,top,width-2*margin,bottom-top};UiStyle::dialog(renderer,panel,colors_);
    auto* statusFont=statusFont_?statusFont_:font_;
    const int statusHeight=submitting_ || !error_.empty()?2*TTF_FontLineSkip(statusFont):0;
    const int pad=std::max(6,width/64),row=std::max(1,(panel.h-4*pad-statusHeight)/8),inner=panel.w-2*pad;
    if(statusHeight)
        status_.draw(renderer,statusFont,submitting_?tr("Please wait..."):error_,
            {margin+pad,top+pad+2*row,inner,statusHeight},
            submitting_?colors_.label:colors_.focus,SDL_GetTicks(),colors_);
    text_[50].draw(renderer,font_,title_,width/2,top+pad+row/2,255,inner,row-2,TextAlign::Center,colors_.text);
    if(previewWidth_!=inner){
        // Keep a bounded, stationary viewport around the insertion cursor.
        // Recompute only after an edit, cursor movement or layout change.
        std::size_t first=cursor_>64?cursor_-64:0,last=std::min(value_.size(),cursor_+64);
        while(first<cursor_ && (static_cast<unsigned char>(value_[first])&0xc0)==0x80)++first;
        while(last<value_.size() && (static_cast<unsigned char>(value_[last])&0xc0)==0x80)++last;
        const auto build=[&]{
            const auto part=[&](std::size_t at,std::size_t count){return secret_ && !reveal_?std::string(count,'*'):value_.substr(at,count);};
            return std::string(first?"...":"")+part(first,cursor_-first)+"|"+part(cursor_,last-cursor_)+(last<value_.size()?"...":"");
        };
        preview_=build();int pixels=0;
        while(TTF_SizeUTF8(font_,preview_.c_str(),&pixels,nullptr)==0 && pixels>inner && (first<cursor_ || last>cursor_)){
            if(cursor_-first>=last-cursor_ && first<cursor_){++first;while(first<cursor_ && (static_cast<unsigned char>(value_[first])&0xc0)==0x80)++first;}
            else {--last;while(last>cursor_ && (static_cast<unsigned char>(value_[last])&0xc0)==0x80)--last;}
            preview_=build();
        }
        previewWidth_=inner;
    }
    text_[51].draw(renderer,font_,preview_,margin+pad,top+pad+row+row/2,255,inner,row-2,TextAlign::Left,colors_.active);
    const auto& keyboard=symbols_?symbols:letters;
    for(int i=0;i<(secret_?46:45);++i){
        const int columns=i<40?10:(secret_?6:5),col=i<40?i%10:i-40,line=i<40?i/10:4;
        SDL_Rect cell{margin+pad+col*inner/columns,top+pad+row*2+statusHeight+line*row,inner/columns-2,row-2};
        // Il carattere che sto per selezionare: riempimento d'accento e
        // lettera nell'inchiostro ad alto contrasto, altrimenti su Game Boy
        // era verde su verde e non si vedeva cosa si stava scegliendo.
        if(i==selected_){UiStyle::color(renderer,UiStyle::selectionFill(colors_));SDL_RenderFillRect(renderer,&cell);}
        std::string label;
        if(i<40 && static_cast<std::size_t>(i)<keyboard.size()){char c=keyboard[i];if(upper_ && c>='a' && c<='z')c=char(c-'a'+'A');label.assign(1,c);}
        else if(i==45)label=tr(reveal_?"Hide password":"Show password");
        else if(i>=40){const char* actions[]={"Space","Delete","Symbols","OK","Cancel"};label=tr(actions[i-40]);}
        text_[i].draw(renderer,font_,label,cell.x+cell.w/2,cell.y+cell.h/2,255,cell.w-4,cell.h-4,TextAlign::Center,
            i==selected_?UiStyle::selectionInk(colors_):colors_.text);
    }
    text_[52].draw(renderer,font_,tr(secret_?"A: Type   X: Delete   Y: Case   R1: Show/Hide   B: Back":"A: Type   X: Delete   Y: Case   L1/R1: Cursor   B: Back"),width/2,bottom-pad-row/2,180,inner,row-4,TextAlign::Center,colors_.label);
}
