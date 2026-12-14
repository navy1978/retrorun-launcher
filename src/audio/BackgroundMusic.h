#pragma once
#include <SDL.h>
#include <filesystem>
#include <memory>
#include <vector>

class BackgroundMusic {
public:
    BackgroundMusic();
    ~BackgroundMusic();
    bool start(std::vector<std::filesystem::path> tracks,int volume);
    void stop();
    void update();
    bool playing() const;
    void playCue(const std::vector<Uint8>& pcm,int volume);
    void clearCue();
    void fadeOut(unsigned milliseconds);
    void cancelFade();
private:
    struct Player;
    std::unique_ptr<Player> player_;
};
