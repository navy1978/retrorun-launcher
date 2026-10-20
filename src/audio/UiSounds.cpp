#include "UiSounds.h"
#include <cstring>

bool UiSounds::load()
{
    const char* files[]={"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"};
    for (std::size_t i=0;i<clips_.size();++i) {
        const auto path=directory_/files[i];std::error_code error;
        const auto size=std::filesystem::file_size(path,error);
        if (error || size>1024*1024) return false;
        SDL_AudioSpec source{};Uint8* bytes=nullptr;Uint32 length=0;
        if (!SDL_LoadWAV(path.c_str(),&source,&bytes,&length)) return false;
        SDL_AudioCVT conversion{};
        const int result=SDL_BuildAudioCVT(&conversion,source.format,source.channels,source.freq,AUDIO_S16SYS,2,48000);
        if (result<0 || conversion.len_mult<1 || conversion.len_mult>32 ||
            length>1024*1024/static_cast<unsigned>(conversion.len_mult)) { SDL_FreeWAV(bytes);return false; }
        auto& clip=clips_[i];clip.resize(static_cast<std::size_t>(length)*conversion.len_mult);
        std::memcpy(clip.data(),bytes,length);SDL_FreeWAV(bytes);
        if (result>0) {
            conversion.buf=clip.data();conversion.len=static_cast<int>(length);
            if (SDL_ConvertAudio(&conversion)!=0) return false;
            clip.resize(conversion.len_cvt);
        } else clip.resize(length);
        if (clip.empty() || clip.size()>48000*2*2*2) return false;
    }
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
    device_=SDL_OpenAudioDevice(nullptr,0,&wanted,nullptr,0);
    return device_!=0; // New devices start paused.
}
bool UiSounds::setEnabled(bool enabled)
{
    enabled_=enabled;
    if (!enabled) { suspend();return true; }
    return open();
}
bool UiSounds::play(Cue cue)
{
    if (!enabled_ || !device_) return false;
    const auto& clip=clips_[static_cast<unsigned>(cue)];
    SDL_ClearQueuedAudio(device_); // New feedback replaces old feedback; never build a backlog.
    if (SDL_QueueAudio(device_,clip.data(),static_cast<Uint32>(clip.size()))!=0) return false;
    SDL_PauseAudioDevice(device_,0);playing_=true;return true;
}
void UiSounds::update()
{
    if (playing_ && device_ && SDL_GetQueuedAudioSize(device_)==0) stop();
}
void UiSounds::stop()
{
    if (device_) { SDL_PauseAudioDevice(device_,1);SDL_ClearQueuedAudio(device_); }
    playing_=false;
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
