#include "ui/TextEntry.h"
#include <iostream>
#include <stdexcept>
#include <vector>
static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){
 try{
    if(SDL_Init(SDL_INIT_VIDEO)!=0 || TTF_Init()!=0)throw std::runtime_error(SDL_GetError());
    SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(surface);
    {
        TextEntry entry;entry.open("SEARCH ALL GAMES","Mario");
        require(entry.text(" café"),"UTF-8 keyboard input rejected");
        entry.key(SDLK_BACKSPACE);require(entry.value()=="Mario caf","UTF-8 deletion split a character");
        require(entry.key(SDLK_F1)==TextEntry::Result::None && entry.isOpen(),"Unrelated menu shortcut stole modal input");
        entry.render(renderer,640,480);entry.render(renderer,320,240);
        entry.close();require(!entry.isOpen() && entry.value().empty(),"Closing must discard text");
        entry.open("WI-FI PASSWORD",{},true);entry.key(SDLK_DOWN);entry.key(SDLK_RETURN);
        require(entry.value()=="q","Controller keyboard selection failed");
        const auto capture=[&]{
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);entry.render(renderer,640,480);SDL_RenderPresent(renderer);
            std::vector<Uint32> pixels(640*480);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_RGBA32,pixels.data(),640*4)==0,"Secret field readback failed");return pixels;
        };
        const auto masked=capture();
        require(entry.key(SDLK_F2)==TextEntry::Result::Changed && entry.value()=="q","Moving left altered the password");
        require(capture()!=masked,"Password cursor did not move left");
        require(entry.key(SDLK_F3)==TextEntry::Result::Changed && entry.value()=="q","Moving right altered the password");
        require(capture()==masked,"Password cursor did not move right");
        entry.setSubmitting();
        require(entry.key(SDLK_KP_ENTER)==TextEntry::Result::None && !entry.text("x"),"Pending submission allowed edits or duplicate submits");
        entry.showError("Password must be 8 to 64 characters");
        require(entry.isOpen() && entry.value()=="q","Rejection discarded the input");
        const auto rejected=capture();
        require(rejected!=masked,"Rejection must be visible in the editor");
        entry.reloadThemeFonts();
        require(entry.isOpen() && capture()==rejected,"Font reload discarded a rejected input or its error");
        require(entry.text(" corrected") && entry.key(SDLK_KP_ENTER)==TextEntry::Result::Accept,"Rejected input cannot be corrected and resubmitted");
        entry.render(renderer,320,240);
        entry.close();entry.open("WI-FI PASSWORD","q",true);
        entry.key(SDLK_DOWN);require(capture()==masked,"Reopened password field must start hidden");
        entry.key(SDLK_UP);entry.key(SDLK_LEFT);entry.key(SDLK_RETURN);
        require(capture()!=masked && entry.value()=="q","Keyboard Show password button did not toggle visibility");
        require(entry.key(SDLK_ESCAPE)==TextEntry::Result::Cancel,"Back must cancel");entry.close();
        const std::string longQuery(1000,'W');entry.open("LONG QUERY",longQuery,false,1024);capture();
        require(entry.value()==longQuery,"Bounded editing preview changed the submitted query");entry.close();
        entry.open("RENAME","café-long-name.zip",false,255);
        entry.key(SDLK_HOME);require(entry.text("X"),"Insert at start failed");
        require(entry.value()=="Xcafé-long-name.zip","Insertion must preserve the existing suffix");
        entry.key(SDLK_DELETE);require(entry.value()=="Xafé-long-name.zip","Forward delete removed the wrong character");
        entry.key(SDLK_F3);entry.key(SDLK_F3);entry.key(SDLK_F3);entry.key(SDLK_BACKSPACE);
        require(entry.value()=="Xaf-long-name.zip","Cursor/backspace must preserve UTF-8 boundaries");
        entry.key(SDLK_END);entry.key(SDLK_F2);entry.text("!");
        require(entry.value()=="Xaf-long-name.zi!p","L1 must move insertion before the final character");
        entry.key(SDLK_HOME);entry.key(SDLK_F2);entry.key(SDLK_BACKSPACE);
        require(entry.value()=="Xaf-long-name.zi!p","Cursor must clamp at the start");
        entry.key(SDLK_END);entry.key(SDLK_F3);entry.text("?");
        require(entry.value()=="Xaf-long-name.zi!p?","Cursor must clamp at the end");
        entry.close();entry.open("LONG RENAME",longQuery,false,1024);
        entry.key(SDLK_HOME);capture();entry.key(SDLK_END);capture();
        require(entry.value()==longQuery,"Cursor viewport must never modify a long filename");entry.close();
        entry.open("DELETE", "abcd");
        entry.key(SDLK_UP);
        entry.key(SDLK_RIGHT);
        entry.beginDeleteRepeat(true,100);
        entry.key(SDLK_RETURN);
        require(entry.value()=="abc","Virtual Delete should erase immediately");
        require(!entry.updateDeleteRepeat(true,false,449),"Virtual Delete repeated before the hold delay");
        require(entry.updateDeleteRepeat(true,false,450) && entry.value()=="ab","Virtual Delete hold did not repeat");
        require(entry.updateDeleteRepeat(true,false,515) && entry.value()=="a","Virtual Delete cadence stopped");
        require(!entry.updateDeleteRepeat(false,false,580),"Virtual Delete repeated after release");
        entry.beginDeleteRepeat(false,600);
        entry.key(SDLK_BACKSPACE);
        require(!entry.updateDeleteRepeat(false,true,950) && entry.value().empty(),"Shortcut Delete must stop at an empty field");
        entry.close();
        entry.open("SEARCH");require(entry.key(SDLK_F3)==TextEntry::Result::Changed && entry.value().empty(),"Cursor at an empty field must remain bounded");require(!entry.text(std::string(129,'x').c_str()),"Input bound missing");
        require(entry.key(SDLK_KP_ENTER)==TextEntry::Result::Accept,"Physical keyboard submit failed");entry.close();
    }
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);TTF_Quit();SDL_Quit();
    std::cout<<"Controller text entry, UTF-8 deletion, modal ownership, secret cleanup and 640/320 rendering passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
