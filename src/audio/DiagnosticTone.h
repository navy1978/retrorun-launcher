#pragma once
#include <SDL.h>
#include <vector>
#include <cmath>
#include <algorithm>

// Explicit user-requested test, separate from UI sound preferences. The SDL
// device exists only for this short queued signal, never as a background mixer.
class DiagnosticTone {
public:
    ~DiagnosticTone(){stop();}
    bool start(int channel){
        stop();if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return false;initialized_=true;SDL_AudioSpec wanted{};wanted.freq=48000;wanted.format=AUDIO_S16SYS;wanted.channels=2;wanted.samples=512;
        device_=SDL_OpenAudioDevice(nullptr,0,&wanted,nullptr,0);if(!device_){stop();return false;}
        std::vector<Sint16> samples(48000);
        for(std::size_t frame=0;frame<samples.size()/2;++frame){
            const float fade=std::min(1.0f,std::min(float(frame)/480,float(samples.size()/2-frame)/480));
            const auto value=static_cast<Sint16>(1500*fade*std::sin(6.28318530718*440*frame/48000));
            samples[frame*2]=channel==1?0:value;samples[frame*2+1]=channel==0?0:value;
        }
        if(SDL_QueueAudio(device_,samples.data(),static_cast<Uint32>(samples.size()*sizeof(Sint16)))<0){stop();return false;}
        SDL_PauseAudioDevice(device_,0);return true;
    }
    bool update(){if(device_ && SDL_GetQueuedAudioSize(device_)==0){stop();return true;}return false;}
    bool playing()const{return device_!=0;}
    void stop(){if(device_){SDL_ClearQueuedAudio(device_);SDL_CloseAudioDevice(device_);device_=0;}if(initialized_){SDL_QuitSubSystem(SDL_INIT_AUDIO);initialized_=false;}}
private:
    SDL_AudioDeviceID device_=0;
    bool initialized_=false;
};
