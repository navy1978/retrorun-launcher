#include "audio/DiagnosticTone.h"
#include <iostream>
int main(){
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    DiagnosticTone tone;
    // UI sounds may be OFF: the explicit test owns its own short-lived audio reference.
    if(SDL_WasInit(SDL_INIT_AUDIO))return 1;
    for(int channel=0;channel<3;++channel){
        if(!tone.start(channel) || !tone.playing())return 2;
        const auto started=SDL_GetTicks();
        while(tone.playing() && SDL_GetTicks()-started<2000){SDL_Delay(10);tone.update();}
        if(tone.playing() || SDL_WasInit(SDL_INIT_AUDIO))return 3;
    }
    if(SDL_InitSubSystem(SDL_INIT_AUDIO))return 4;
    if(!tone.start(2))return 5;
    tone.stop();if(!SDL_WasInit(SDL_INIT_AUDIO))return 6;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    std::cout<<"Diagnostic tones work with UI audio OFF, finish and preserve other audio owners\n";
}
