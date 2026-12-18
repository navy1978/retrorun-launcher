#include "BackgroundMusic.h"
#include "UiSoundGain.h"
#include <algorithm>
#include <cstdlib>
#include <string_view>
#include <dlfcn.h>

struct BackgroundMusic::Player {
    struct Music;
    struct Chunk;
    void* library=nullptr;
    bool initialized=false,opened=false,fading=false,rk817Device=false;
    Music* music=nullptr;
    Chunk* cue=nullptr;
    std::vector<Uint8> cuePcm;
    int volume=90;
    std::size_t next=0;
    std::vector<std::filesystem::path> tracks;
    int (*open)(int,Uint16,int,int)=nullptr;
    void (*close)()=nullptr;
    Music* (*load)(const char*)=nullptr;
    void (*freeMusic)(Music*)=nullptr;
    int (*play)(Music*,int)=nullptr;
    int (*fadeIn)(Music*,int,int)=nullptr;
    int (*halt)()=nullptr;
    int (*isPlaying)()=nullptr;
    int (*gain)(int)=nullptr;
    int (*fade)(int)=nullptr;
    Chunk* (*loadCue)(Uint8*,Uint32)=nullptr;
    void (*freeCue)(Chunk*)=nullptr;
    int (*playChannel)(int,Chunk*,int,int)=nullptr;
    int (*haltChannel)(int)=nullptr;
    int (*channelVolume)(int,int)=nullptr;

    ~Player(){
        if(opened){clearCue();halt();if(music)freeMusic(music);close();}
        if(initialized)SDL_QuitSubSystem(SDL_INIT_AUDIO);
        if(library)dlclose(library);
    }
    bool initialize(){
#ifdef __APPLE__
        const char* candidates[]={"libSDL2_mixer-2.0.0.dylib","/opt/homebrew/lib/libSDL2_mixer-2.0.0.dylib","/usr/local/lib/libSDL2_mixer-2.0.0.dylib"};
#else
        const char* candidates[]={"libSDL2_mixer-2.0.so.0"};
#endif
        for(const auto* candidate:candidates)if((library=dlopen(candidate,RTLD_NOW|RTLD_LOCAL)))break;
        if(!library)return false;
#define MIX(member,symbol) member=reinterpret_cast<decltype(member)>(dlsym(library,#symbol));if(!member)return false
        MIX(open,Mix_OpenAudio);MIX(close,Mix_CloseAudio);MIX(load,Mix_LoadMUS);
        MIX(freeMusic,Mix_FreeMusic);MIX(play,Mix_PlayMusic);MIX(fadeIn,Mix_FadeInMusic);MIX(halt,Mix_HaltMusic);
        MIX(isPlaying,Mix_PlayingMusic);MIX(gain,Mix_VolumeMusic);MIX(fade,Mix_FadeOutMusic);
        MIX(loadCue,Mix_QuickLoad_RAW);MIX(freeCue,Mix_FreeChunk);
        MIX(playChannel,Mix_PlayChannelTimed);MIX(haltChannel,Mix_HaltChannel);MIX(channelVolume,Mix_Volume);
#undef MIX
        initialized=SDL_InitSubSystem(SDL_INIT_AUDIO)==0;
        if(!initialized)return false;
        const auto* device=std::getenv("DEVICE_NAME");
        rk817Device=device && (std::string_view(device)=="RG353" || std::string_view(device)=="RG503");
        opened=open(48000,AUDIO_S16SYS,2,rk817Device?2048:1024)==0;
        return opened;
    }
    bool advance(){
        if(music){freeMusic(music);music=nullptr;}
        for(std::size_t attempt=0;attempt<tracks.size();++attempt){
            const auto& path=tracks[next];
            next=(next+1)%tracks.size();
            music=load(path.c_str());
            if(!music)continue;
            gain(std::clamp(volume,0,100)*SDL_MIX_MAXVOLUME/100);
            const int loops=tracks.size()==1?-1:0;
            if((rk817Device?fadeIn(music,loops,80):play(music,loops))==0)return true;
            freeMusic(music);music=nullptr;
        }
        return false;
    }
    void clearCue(){
        if(!cue)return;
        haltChannel(0);freeCue(cue);cue=nullptr;
    }
};
BackgroundMusic::BackgroundMusic()=default;
BackgroundMusic::~BackgroundMusic()=default;
bool BackgroundMusic::start(std::vector<std::filesystem::path> tracks,int volume){
    stop();
    if(tracks.empty())return false;
    auto player=std::make_unique<Player>();player->tracks=std::move(tracks);player->volume=volume;
    if(!player->initialize() || !player->advance())return false;
    player_=std::move(player);return true;
}
void BackgroundMusic::stop(){player_.reset();}
bool BackgroundMusic::playing()const{return player_!=nullptr;}
void BackgroundMusic::update(){
    if(player_ && !player_->fading && !player_->isPlaying() && !player_->advance())stop();
}
void BackgroundMusic::playCue(const std::vector<Uint8>& pcm,int volume){
    if(!player_ || pcm.empty())return;
    player_->clearCue();
    const int gain=uiSoundGain(volume);
    if(gain==0)return;
    player_->cuePcm=pcm;
    applyUiSoundGain(player_->cuePcm.data(),player_->cuePcm.size(),gain);
    player_->cue=player_->loadCue(player_->cuePcm.data(),static_cast<Uint32>(player_->cuePcm.size()));
    if(player_->cue){player_->channelVolume(0,SDL_MIX_MAXVOLUME);player_->playChannel(0,player_->cue,0,-1);}
}
void BackgroundMusic::clearCue(){if(player_)player_->clearCue();}
void BackgroundMusic::fadeOut(unsigned ms){if(player_){player_->fading=true;player_->fade(static_cast<int>(ms));}}
void BackgroundMusic::cancelFade(){
    if(!player_ || !player_->fading)return;
    player_->fading=false;
    player_->halt();update();
}
