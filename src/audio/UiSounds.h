#pragma once
#include <SDL.h>
#include <array>
#include <filesystem>
#include <vector>
#include <atomic>
#include "AudioFade.h"

// Cached theme WAVs. Silent PCM between cues avoids repeated codec restarts;
// OFF, standby and gameplay release the device through suspend().
class UiSounds {
public:
    enum class Cue { Navigation, Button, Startup, ArtworkGlitch, ArtworkScan, ArtworkDetail };
    ~UiSounds() { shutdown(); }
    void initialize(std::filesystem::path directory) { directory_=std::move(directory); }
    void setThemeSources(std::array<std::vector<std::filesystem::path>,6> sources){sources_=std::move(sources);themeSources_=true;reloadPending_=device_!=0;if(!device_)loaded_=false;}
    bool setEnabled(bool enabled,bool ownDevice=true);
    void setVolume(int percent);
    bool enabled() const { return enabled_; }
    bool available() const { return device_!=0; }
    bool playing() const { return playing_; }
    bool play(Cue cue);
    const std::vector<Uint8>& clip(Cue cue) { if(!loaded_)load(); return clips_[static_cast<unsigned>(cue)]; }
    void update();
    void stop();
    void fadeOut(unsigned milliseconds);
    void cancelFade();
    void suspend();
    void resume();
    void shutdown();
private:
    bool open();
    bool load();
    static void callback(void* data,Uint8* output,int length);
    std::filesystem::path directory_;
    std::array<std::vector<Uint8>,6> clips_;
    std::array<std::vector<std::filesystem::path>,6> sources_;
    bool themeSources_=false,reloadPending_=false;
    SDL_AudioDeviceID device_=0;
    bool enabled_=false,initialized_=false,loaded_=false,playing_=false;
    const std::vector<Uint8>* current_=nullptr;
    std::size_t offset_=0;
    std::atomic<bool> finished_{false};
    std::atomic<int> gain_{80*SDL_MIX_MAXVOLUME/100};
    AudioFade fade_;
    AudioAttack attack_;
    Sint16 lastOutput_[2]{};
};
