#pragma once
#include <SDL.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <atomic>

// PCM generator shared by the device callback and deterministic signal tests.
// Retriggering fades the existing waveform before starting the latest request;
// rapid input never discards a nonzero sample or accumulates queued tests.
class DiagnosticSignal {
public:
    static constexpr unsigned frames=48000,ramp=480;
    bool start(int channel){
        if(channel<0 || channel>2)return false;
        if(waveform_.empty()){
            waveform_.resize(frames);
            for(unsigned frame=0;frame<frames;++frame){
                const float fade=std::min({1.0f,float(frame)/ramp,float(frames-1-frame)/ramp});
                waveform_[frame]=static_cast<Sint16>(24000*fade*std::sin(6.28318530718*440*frame/48000));
            }
        }
        if(playing_){pending_=channel;if(!fading_)fading_=ramp;}
        else{channel_=channel;frame_=0;playing_=true;pending_=-1;fading_=0;}
        return true;
    }
    void render(Sint16* output,unsigned count){
        for(unsigned index=0;index<count;++index){
            Sint16 value=0;
            if(playing_){
                value=waveform_[frame_];
                if(fading_)value=static_cast<Sint16>(int(value)*int(fading_)/int(ramp));
            }
            output[index*2]=playing_ && channel_!=1?value:0;
            output[index*2+1]=playing_ && channel_!=0?value:0;
            if(!playing_)continue;
            ++frame_;const bool fadeEnded=fading_ && --fading_==0;
            if(frame_==frames || fadeEnded){
                if(pending_>=0){channel_=pending_;pending_=-1;frame_=0;fading_=0;}
                else playing_=false;
            }
        }
    }
    void fadeOut(){pending_=-1;if(playing_ && !fading_)fading_=ramp;}
    bool playing()const{return playing_;}
    void stop(){playing_=false;pending_=-1;fading_=0;frame_=0;}
private:
    std::vector<Sint16> waveform_;
    unsigned frame_=0,fading_=0;
    int channel_=0,pending_=-1;
    bool playing_=false;
};

// Explicit test, separate from UI audio preferences. The device is reused only
// within the diagnostic session and released by Back, sleep or destruction.
class DiagnosticTone {
public:
    ~DiagnosticTone(){stop();}
    bool start(int channel){
        if(channel<0 || channel>2)return false;
        if(!device_){
            if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return false;
            initialized_=true;SDL_AudioSpec wanted{};wanted.freq=48000;wanted.format=AUDIO_S16SYS;wanted.channels=2;wanted.samples=512;
            wanted.callback=callback;wanted.userdata=this;
            device_=SDL_OpenAudioDevice(nullptr,0,&wanted,nullptr,0);if(!device_){stop();return false;}
        }
        SDL_LockAudioDevice(device_);
        const bool started=signal_.start(channel);
        playing_.store(started);finished_.store(false);closing_=false;draining_=false;
        SDL_UnlockAudioDevice(device_);
        SDL_PauseAudioDevice(device_,0);return started;
    }
    static std::vector<Sint16> makeSignal(int channel){
        DiagnosticSignal signal;if(!signal.start(channel))return {};
        std::vector<Sint16> samples(DiagnosticSignal::frames*2);signal.render(samples.data(),DiagnosticSignal::frames);return samples;
    }
    void fadeOutAndStop(){
        if(!device_ || closing_)return;
        SDL_LockAudioDevice(device_);signal_.fadeOut();SDL_UnlockAudioDevice(device_);
        closing_=true;draining_=false;
    }
    bool update(){
        if(closing_ && !playing_.load()){
            const Uint32 now=SDL_GetTicks();
            // The callback has produced the fade, but its final buffer may still
            // be queued in SDL/ALSA. Feed silence before releasing the device.
            if(!draining_){draining_=true;closeAfter_=now+64;}
            else if(SDL_TICKS_PASSED(now,closeAfter_)){stop();return true;}
        }
        return finished_.exchange(false);
    }
    bool playing()const{return playing_.load();}
    bool active()const{return device_!=0;}
    void stop(){
        if(device_){SDL_CloseAudioDevice(device_);device_=0;}
        signal_.stop();playing_.store(false);finished_.store(false);closing_=false;draining_=false;
        if(initialized_){SDL_QuitSubSystem(SDL_INIT_AUDIO);initialized_=false;}
    }
private:
    static void callback(void* data,Uint8* output,int bytes){
        auto& self=*static_cast<DiagnosticTone*>(data);
        const bool wasPlaying=self.signal_.playing();
        SDL_memset(output,0,bytes);
        self.signal_.render(reinterpret_cast<Sint16*>(output),static_cast<unsigned>(bytes)/4);
        self.playing_.store(self.signal_.playing());
        if(wasPlaying && !self.signal_.playing())self.finished_.store(true);
    }
    DiagnosticSignal signal_;
    SDL_AudioDeviceID device_=0;
    bool initialized_=false,closing_=false,draining_=false;
    Uint32 closeAfter_=0;
    std::atomic<bool> playing_{false},finished_{false};
};
