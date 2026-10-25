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
        require(entry.key(SDLK_F3)==TextEntry::Result::Changed && entry.value()=="q","Reveal changed the actual password");
        require(capture()!=masked,"Show password did not reveal the field");entry.key(SDLK_F3);
        require(capture()==masked,"Hide password did not restore masking");
        entry.close();entry.open("WI-FI PASSWORD","q",true);
        entry.key(SDLK_DOWN);require(capture()==masked,"Reopened password field must start hidden");
        entry.key(SDLK_UP);entry.key(SDLK_LEFT);entry.key(SDLK_RETURN);
        require(capture()!=masked && entry.value()=="q","Keyboard Show password button did not toggle visibility");
        require(entry.key(SDLK_ESCAPE)==TextEntry::Result::Cancel,"Back must cancel");entry.close();
        const std::string longQuery(1000,'W');entry.open("LONG QUERY",longQuery,false,1024);capture();
        require(entry.value()==longQuery,"Bounded editing preview changed the submitted query");entry.close();
        entry.open("SEARCH");require(entry.key(SDLK_F3)==TextEntry::Result::None,"Non-secret field acquired password controls");require(!entry.text(std::string(129,'x').c_str()),"Input bound missing");
        require(entry.key(SDLK_KP_ENTER)==TextEntry::Result::Accept,"Physical keyboard submit failed");entry.close();
    }
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);TTF_Quit();SDL_Quit();
    std::cout<<"Controller text entry, UTF-8 deletion, modal ownership, secret cleanup and 640/320 rendering passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
