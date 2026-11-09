#include "audio/DiagnosticTone.h"
#include <iostream>
int main(){
    SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    DiagnosticTone tone;
    for(int channel=0;channel<3;++channel){
        const auto samples=DiagnosticTone::makeSignal(channel);if(samples.size()!=96000)return 10;
        int peak=0;double energy=0;
        for(std::size_t i=0;i<samples.size()/2;++i){
            const auto left=samples[i*2],right=samples[i*2+1];
            if((channel==0 && right!=0) || (channel==1 && left!=0) || (channel==2 && left!=right))return 11;
            const int signal=channel==1?right:left;peak=std::max(peak,std::abs(signal));energy+=double(signal)*signal;
        }
        if(peak<23600 || peak>24000 || std::sqrt(energy/48000)<16000)return 12;
        if(samples[0] || samples[1] || samples[samples.size()-1] || samples[samples.size()-2])return 13;
    }
    // Retrigger at a nonzero phase, across callback boundaries and channel changes.
    DiagnosticSignal signal;signal.start(0);
    std::vector<Sint16> prefix(1211*2);signal.render(prefix.data(),1211);
    signal.start(1);
    std::vector<Sint16> transition(480*2);signal.render(transition.data(),173);signal.render(transition.data()+173*2,307);
    const auto reference=DiagnosticTone::makeSignal(0);
    for(unsigned frame=0;frame<480;++frame){
        const auto expected=static_cast<Sint16>(int(reference[(1211+frame)*2])*int(480-frame)/480);
        if(transition[frame*2]!=expected || transition[frame*2+1])return 16;
    }
    std::vector<Sint16> right(1000*2);signal.render(right.data(),1000);
    const auto rightReference=DiagnosticTone::makeSignal(1);
    if(!std::equal(right.begin(),right.end(),rightReference.begin()))return 17;
    // The latest rapid request wins without resetting the fade or building a queue.
    signal.start(0);std::vector<Sint16> tail(200*2);signal.render(tail.data(),200);
    for(int request=0;request<1000;++request)signal.start(request%3);
    signal.start(2);std::vector<Sint16> remaining(280*2);signal.render(remaining.data(),280);
    std::vector<Sint16> stereo(48000*2);signal.render(stereo.data(),48000);
    if(stereo!=DiagnosticTone::makeSignal(2) || signal.playing())return 18;
    Sint16 silence[16];signal.render(silence,8);for(auto sample:silence)if(sample)return 19;
    // Leaving while a retrigger is pending must fade to silence, not start it.
    signal.start(0);signal.render(prefix.data(),1211);signal.start(1);signal.fadeOut();
    signal.render(transition.data(),480);
    for(unsigned frame=0;frame<480;++frame){
        const auto expected=static_cast<Sint16>(int(reference[(1211+frame)*2])*int(480-frame)/480);
        if(transition[frame*2]!=expected || transition[frame*2+1])return 22;
    }
    if(signal.playing())return 23;
    signal.render(silence,8);for(auto sample:silence)if(sample)return 24;
    if(!DiagnosticTone::makeSignal(-1).empty() || tone.start(3))return 14;
    // UI sounds may be OFF: the explicit test owns its own short-lived audio reference.
    if(SDL_WasInit(SDL_INIT_AUDIO))return 1;
    for(int channel=0;channel<3;++channel){
        if(!tone.start(channel) || !tone.playing())return 2;
        const auto started=SDL_GetTicks();
        while(tone.playing() && SDL_GetTicks()-started<2000){SDL_Delay(10);tone.update();}
        if(tone.playing() || !tone.active() || !SDL_WasInit(SDL_INIT_AUDIO))return 3;
    }
    for(int request=0;request<24;++request){if(!tone.start(request%3))return 20;SDL_Delay(5);}
    const auto retriggered=SDL_GetTicks();
    while(tone.playing() && SDL_GetTicks()-retriggered<2000){SDL_Delay(10);tone.update();}
    if(tone.playing() || !tone.active())return 21;
    tone.stop();if(tone.active() || SDL_WasInit(SDL_INIT_AUDIO))return 15;
    if(!tone.start(0))return 25;SDL_Delay(30);tone.fadeOutAndStop();tone.fadeOutAndStop();
    if(!tone.active())return 26; // Exit request must not close a live device abruptly.
    const auto leaving=SDL_GetTicks();
    while(tone.active() && SDL_GetTicks()-leaving<1500){SDL_Delay(5);tone.update();}
    if(tone.active() || tone.playing() || SDL_WasInit(SDL_INIT_AUDIO))return 27;
    // Re-entering during the drain reuses ownership and cancels pending close.
    if(!tone.start(0))return 28;tone.fadeOutAndStop();SDL_Delay(30);tone.update();
    if(!tone.start(1))return 29;SDL_Delay(90);tone.update();
    if(!tone.active() || !tone.playing())return 30;
    tone.stop();
    if(SDL_InitSubSystem(SDL_INIT_AUDIO))return 4;
    if(!tone.start(2))return 5;
    tone.stop();if(!SDL_WasInit(SDL_INIT_AUDIO))return 6;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    std::cout<<"Diagnostic tones work with UI audio OFF, finish and preserve other audio owners\n";
}
