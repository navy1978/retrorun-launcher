#pragma once
#include <SDL.h>
#include <array>
#include <filesystem>
#include <vector>

// Cached theme WAVs. SDL's audio device is paused whenever the queue drains.
class UiSounds {
public:
    enum class Cue { Navigation, Button, Startup };
    ~UiSounds() { shutdown(); }
    void initialize(std::filesystem::path directory) { directory_=std::move(directory); }
    bool setEnabled(bool enabled);
    bool enabled() const { return enabled_; }
    bool available() const { return device_!=0; }
    bool playing() const { return playing_; }
    bool play(Cue cue);
    const std::vector<Uint8>& clip(Cue cue) const { return clips_[static_cast<unsigned>(cue)]; }
    void update();
    void stop();
    void suspend();
    void resume();
    void shutdown();
private:
    bool open();
    bool load();
    std::filesystem::path directory_;
    std::array<std::vector<Uint8>,3> clips_;
    SDL_AudioDeviceID device_=0;
    bool enabled_=false,initialized_=false,loaded_=false,playing_=false;
};
