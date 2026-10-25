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
    maximumLength_=std::clamp<std::size_t>(maximumLength,1,1024);
    title_=std::move(title);value_=std::move(value);if(value_.size()>maximumLength_)value_.clear();
    secret_=secret;reveal_=false;selected_=0;upper_=symbols_=false;open_=true;clearTextures();SDL_StartTextInput();
}
void TextEntry::close(){open_=false;reveal_=false;std::fill(value_.begin(),value_.end(),'\0');value_.clear();clearTextures();SDL_StopTextInput();}
void TextEntry::clearTextures(){for(auto& item:text_)item.clear();}
void TextEntry::shutdown(){if(open_)close();clearTextures();if(font_){TTF_CloseFont(font_);font_=nullptr;}}
bool TextEntry::text(const char* data){
    if(!open_ || !data)return false;
    const auto size=strnlen(data,maximumLength_+1);if(!size || size>maximumLength_ || value_.size()+size>maximumLength_)return false;
    for(std::size_t i=0;i<size;++i)if(static_cast<unsigned char>(data[i])<32)return false;
    value_.append(data,size);return true;
}
TextEntry::Result TextEntry::key(SDL_Keycode key){
    if(!open_)return Result::None;
    if(key==SDLK_ESCAPE)return Result::Cancel;
    const auto erase=[&]{if(value_.empty())return;auto at=value_.size()-1;while(at>0 && (static_cast<unsigned char>(value_[at])&0xc0)==0x80)--at;value_.erase(at);};
    if(key==SDLK_BACKSPACE){erase();return Result::Changed;}
    if(key==SDLK_TAB){upper_=!upper_;return Result::Changed;}
    if(key==SDLK_F3 && secret_){reveal_=!reveal_;text_[51].clear();return Result::Changed;}
    const int actions=secret_?6:5,count=40+actions;
    if(key==SDLK_LEFT)selected_=(selected_+count-1)%count;
    else if(key==SDLK_RIGHT)selected_=(selected_+1)%count;
    else if(key==SDLK_UP)selected_=selected_<10?40+selected_*actions/10:selected_>=40?30+std::min(9,(selected_-40)*10/actions):selected_-10;
    else if(key==SDLK_DOWN)selected_=selected_>=40?std::min(9,(selected_-40)*10/actions):selected_>=30?40+(selected_-30)*actions/10:selected_+10;
    else if(key==SDLK_KP_ENTER)return Result::Accept;
    else if(key==SDLK_RETURN || key==SDLK_SPACE){
        if(selected_==45 && secret_){reveal_=!reveal_;text_[51].clear();return Result::Changed;}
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
        if(font_)break;
    }
    if(!font_)return;
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);UiStyle::color(renderer,{0,0,0,205});SDL_Rect shade{0,0,width,height};SDL_RenderFillRect(renderer,&shade);
    const int margin=std::max(8,width/24),top=std::max(8,height/12),bottom=height-std::max(8,height/12);
    SDL_Rect panel{margin,top,width-2*margin,bottom-top};UiStyle::dialog(renderer,panel,colors_);
    const int pad=std::max(6,width/64),row=std::max(1,(panel.h-4*pad)/8),inner=panel.w-2*pad;
    text_[50].draw(renderer,font_,title_,width/2,top+pad+row/2,255,inner,row-2,TextAlign::Center,colors_.text);
    std::string value=secret_ && !reveal_?std::string(value_.size(),'*'):value_;
    // Editing is append/backspace at the end. Bound the visible tail so a
    // long query/path never allocates an oversized font surface on handhelds.
    if(value.size()>128){auto start=value.size()-128;while(start<value.size() && (static_cast<unsigned char>(value[start])&0xc0)==0x80)++start;value="..."+value.substr(start);}
    if(value.empty())value="_";
    text_[51].draw(renderer,font_,value,margin+pad,top+pad+row+row/2,255,inner,row-2,TextAlign::Left,colors_.active);
    const auto& keyboard=symbols_?symbols:letters;
    for(int i=0;i<(secret_?46:45);++i){
        const int columns=i<40?10:(secret_?6:5),col=i<40?i%10:i-40,line=i<40?i/10:4;
        SDL_Rect cell{margin+pad+col*inner/columns,top+pad+row*2+line*row,inner/columns-2,row-2};
        if(i==selected_){UiStyle::color(renderer,colors_.focus);SDL_RenderFillRect(renderer,&cell);}
        std::string label;
        if(i<40 && static_cast<std::size_t>(i)<keyboard.size()){char c=keyboard[i];if(upper_ && c>='a' && c<='z')c=char(c-'a'+'A');label.assign(1,c);}
        else if(i==45)label=tr(reveal_?"Hide password":"Show password");
        else if(i>=40){const char* actions[]={"Space","Delete","Symbols","OK","Cancel"};label=tr(actions[i-40]);}
        text_[i].draw(renderer,font_,label,cell.x+cell.w/2,cell.y+cell.h/2,255,cell.w-4,cell.h-4,TextAlign::Center,colors_.text);
    }
    text_[52].draw(renderer,font_,tr(secret_?"A: Type   X: Delete   Y: Case   R1: Show/Hide   B: Back":"A: Type   X: Delete   Y: Case   B: Back"),width/2,bottom-pad-row/2,180,inner,row-4,TextAlign::Center,colors_.label);
}
