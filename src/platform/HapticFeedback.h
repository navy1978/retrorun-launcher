#pragma once
#include <SDL.h>

// Borrows the existing SDL controller; no second input device or polling loop.
class HapticFeedback {
public:
    using Rumble=int (*)(SDL_GameController*,Uint16,Uint16,Uint32);
    explicit HapticFeedback(Rumble rumble=SDL_GameControllerRumble):rumble_(rumble) {}
    ~HapticFeedback() { shutdown(); }
    bool initialize(SDL_GameController* controller) {
        shutdown();
        if (!controller || rumble_(controller,0,0,0)!=0) return false;
        controller_=controller;return true;
    }
    bool supported() const { return controller_!=nullptr; }
    void setEnabled(bool enabled) {
        enabled_=enabled;
        if (!enabled && controller_) { rumble_(controller_,0,0,0);pulsed_=false; }
    }
    bool pulse(Uint32 now,bool diagnostic=false) {
        if ((!enabled_ && !diagnostic) || !controller_ || (pulsed_ && now-lastPulse_<150)) return false;
        if (rumble_(controller_,0xa000,0xa000,90)!=0) { shutdown();return false; }
        lastPulse_=now;pulsed_=true;return true;
    }
    void shutdown() {
        if (controller_) rumble_(controller_,0,0,0);
        controller_=nullptr;pulsed_=false;
    }
private:
    Rumble rumble_;
    SDL_GameController* controller_=nullptr;
    Uint32 lastPulse_=0;
    bool pulsed_=false,enabled_=true;
};
