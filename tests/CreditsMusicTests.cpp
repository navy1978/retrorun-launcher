#include "audio/CreditsMusic.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
int main(int argc,char** argv) {
    try {
        require(argc==3,"Missing module/library fixtures");
        SDL_setenv("SDL_AUDIODRIVER","dummy",0);require(SDL_Init(0)==0,"SDL init failed");
        CreditsMusic music;
        require(!music.playing() && SDL_WasInit(SDL_INIT_AUDIO)==0,"Closed Credits must not initialize audio");
        require(!music.start("/missing/menu.mod",argv[2]),"Missing music accepted");
        require(music.start(argv[1],argv[2]) && music.playing(),"Credits MOD playback failed");
        std::vector<Uint8> cue(4096,0);
        require(music.playCue(cue),"UI cue could not mix with music");
        SDL_Delay(100);require(music.playing(),"Module callback failed");
        music.fadeOut(50);SDL_Delay(100);require(music.playing(),"Fade must not destroy the decoder before sleep");
        music.cancelFade();require(music.playCue(cue),"Cancelling sleep must restore the mixer");
        music.stop();music.stop();require(!music.playing() && SDL_WasInit(SDL_INIT_AUDIO)==0,"Credits exit leaked decoder/audio");
        require(music.start(argv[1],argv[2]),"Reopening Credits failed");music.stop();
        const auto corrupt=std::filesystem::temp_directory_path()/("retrorun-corrupt-music-"+std::to_string(getpid()));
        {std::ofstream out(corrupt);out<<"invalid module";}
        const bool accepted=music.start(corrupt,argv[2]);std::filesystem::remove(corrupt);
        require(!accepted && !music.playing(),"Invalid module must fail safely");
        SDL_Quit();std::cout<<"On-demand credits music, cue mix, close/reopen and invalid module passed\n";
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
