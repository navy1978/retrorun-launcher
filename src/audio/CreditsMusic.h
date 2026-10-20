#pragma once
#include <SDL.h>
#include <filesystem>
#include <memory>
#include <vector>

// Optional decoder is dynamically loaded only while Credits owns audio.
class CreditsMusic {
public:
    CreditsMusic();
    ~CreditsMusic();
    bool start(const std::filesystem::path& module,const std::filesystem::path& libraryDirectory={});
    void stop();
    bool playing() const;
    bool playCue(const std::vector<Uint8>& pcm);
    void fadeOut(unsigned milliseconds);
    void cancelFade();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
