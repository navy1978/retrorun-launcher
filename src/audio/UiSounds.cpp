#include "UiSounds.h"
#include <cstring>
#include <algorithm>

void UiSounds::callback(void* data,Uint8* output,int length)
{
    auto& self=*static_cast<UiSounds*>(data);
    std::memset(output,0,length);
    if (self.current_ && self.offset_<self.current_->size()) {
        const auto size=std::min<std::size_t>(length,self.current_->size()-self.offset_);
        SDL_MixAudioFormat(output,self.current_->data()+self.offset_,AUDIO_S16SYS,
                           static_cast<Uint32>(size),self.gain_.load(std::memory_order_relaxed));
        self.offset_+=size;
        self.attack_.apply(reinterpret_cast<std::int16_t*>(output),length/4);
        self.fade_.apply(reinterpret_cast<std::int16_t*>(output),length/4);
        if (self.offset_>=self.current_->size() || self.fade_.finished()) self.finished_.store(true);
    }
    if(length>=4)std::memcpy(self.lastOutput_,output+length-4,4);
}

bool UiSounds::load()
{
    const char* files[]={"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav","artwork-glitch.wav","artwork-scan.wav","artwork-detail.wav"};
    std::array<std::vector<Uint8>,6> decoded;
    for(std::size_t i=0;i<decoded.size();++i){
        auto candidates=sources_[i];if(candidates.empty() && !themeSources_)candidates.push_back(directory_/files[i]);bool success=false;
        for(const auto& path:candidates){
            std::error_code error;const auto size=std::filesystem::file_size(path,error);if(error || size>1024*1024)continue;
            SDL_AudioSpec source{};Uint8* bytes=nullptr;Uint32 length=0;
            if(!SDL_LoadWAV(path.c_str(),&source,&bytes,&length))continue;
            SDL_AudioCVT conversion{};const int result=SDL_BuildAudioCVT(&conversion,source.format,source.channels,source.freq,AUDIO_S16SYS,2,48000);
            if(result<0 || conversion.len_mult<1 || conversion.len_mult>32 || length>8*1024*1024/static_cast<unsigned>(conversion.len_mult)){SDL_FreeWAV(bytes);continue;}
            auto& clip=decoded[i];clip.resize(static_cast<std::size_t>(length)*conversion.len_mult);std::memcpy(clip.data(),bytes,length);SDL_FreeWAV(bytes);
            if(result>0){conversion.buf=clip.data();conversion.len=static_cast<int>(length);if(SDL_ConvertAudio(&conversion)!=0)continue;clip.resize(conversion.len_cvt);}else clip.resize(length);
            if(clip.empty() || clip.size()>48000*4*5)continue;success=true;break;
        }
        if(!success){if(i<3 && !themeSources_)return false;decoded[i].clear();}
    }
    // Smooth both edges once in the cached PCM, without changing theme WAVs.
    for(auto& clip:decoded){
        const std::size_t frames=clip.size()/4,ramp=std::min<std::size_t>(240,frames/2);
        for(std::size_t frame=0;frame<ramp;++frame)for(unsigned channel=0;channel<2;++channel){
            Sint16 first,last;const auto head=(frame*2+channel)*2,tail=((frames-1-frame)*2+channel)*2;
            std::memcpy(&first,clip.data()+head,2);std::memcpy(&last,clip.data()+tail,2);
            first=static_cast<Sint16>(int(first)*int(frame)/int(ramp));last=static_cast<Sint16>(int(last)*int(frame)/int(ramp));
            std::memcpy(clip.data()+head,&first,2);std::memcpy(clip.data()+tail,&last,2);
        }
    }
    if(device_)SDL_LockAudioDevice(device_);clips_.swap(decoded);if(device_)SDL_UnlockAudioDevice(device_);
    loaded_=true;return true;
}
bool UiSounds::open()
{
    if (device_) return true;
    if (!initialized_) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return false;
        initialized_=true;
    }
    if (!loaded_ && !load()) return false;
    SDL_AudioSpec wanted{};wanted.freq=48000;wanted.format=AUDIO_S16SYS;wanted.channels=2;wanted.samples=512;
    wanted.callback=callback;wanted.userdata=this;
    device_=SDL_OpenAudioDevice(nullptr,0,&wanted,nullptr,0);
    return device_!=0; // New devices start paused.
}
bool UiSounds::setEnabled(bool enabled,bool ownDevice)
{
    enabled_=enabled;
    if (!enabled) { suspend();return true; }
    if(!ownDevice){suspend();return loaded_ || load();}
    return open();
}
void UiSounds::setVolume(int percent)
{
    gain_.store(std::clamp(percent,0,100)*SDL_MIX_MAXVOLUME/100,std::memory_order_relaxed);
}
bool UiSounds::play(Cue cue)
{
    if (!enabled_ || !device_) return false;
    const auto& clip=clips_[static_cast<unsigned>(cue)];
    if(clip.empty())return false;
    SDL_LockAudioDevice(device_);
    current_=&clip;offset_=0;fade_.cancel();attack_.start(240,lastOutput_[0],lastOutput_[1]);finished_.store(false);
    SDL_UnlockAudioDevice(device_);
    SDL_PauseAudioDevice(device_,0);playing_=true;return true;
}
void UiSounds::update()
{
    if (playing_ && device_ && finished_.load()) {
        SDL_LockAudioDevice(device_);
        current_=nullptr;offset_=0;fade_.cancel();finished_.store(false);playing_=false;
        SDL_UnlockAudioDevice(device_);
        // Keep PCM running between cues, like ES/SDL_mixer, instead of repeatedly
        // pausing/restarting the codec. OFF, standby and game handoff still close it.
    }
    if(reloadPending_ && !playing_){reloadPending_=false;load();}
}
void UiSounds::stop()
{
    if (device_) SDL_PauseAudioDevice(device_,1);
    current_=nullptr;offset_=0;fade_.cancel();finished_.store(false);
    lastOutput_[0]=lastOutput_[1]=0;playing_=false;
}
void UiSounds::fadeOut(unsigned milliseconds)
{
    if (!playing_ || !device_) return;
    SDL_LockAudioDevice(device_);fade_.start(std::min(1000u,std::max(1u,milliseconds))*48);SDL_UnlockAudioDevice(device_);
}
void UiSounds::cancelFade()
{
    if (!device_) return;
    SDL_LockAudioDevice(device_);fade_.cancel();SDL_UnlockAudioDevice(device_);
}
void UiSounds::suspend()
{
    stop();if (device_) SDL_CloseAudioDevice(device_);device_=0;
}
void UiSounds::resume() { if (enabled_) open(); }
void UiSounds::shutdown()
{
    suspend();for (auto& clip:clips_) std::vector<Uint8>().swap(clip);
    loaded_=false;enabled_=false;
    if (initialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    initialized_=false;
}
