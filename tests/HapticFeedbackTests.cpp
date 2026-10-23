#include "platform/HapticFeedback.h"
#include <iostream>
#include <stdexcept>

namespace {
unsigned calls=0;bool fail=false;Uint32 duration=0;Uint16 strength=0;
int rumble(SDL_GameController*,Uint16 low,Uint16,Uint32 ms) {
    ++calls;duration=ms;strength=low;return fail?-1:0;
}
void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
}
int main() {
    try {
        HapticFeedback feedback(rumble);
        require(!feedback.initialize(nullptr) && calls==0,"Absent controller must be a no-op");
        int token=0;auto* controller=reinterpret_cast<SDL_GameController*>(&token);
        fail=true;require(!feedback.initialize(controller),"Unsupported rumble accepted");
        const auto unsupportedCalls=calls;
        require(!feedback.pulse(0) && calls==unsupportedCalls,"Unsupported device retried every notification");
        fail=false;require(feedback.initialize(controller),"Rumble capability not detected");
        require(feedback.pulse(0) && duration==90 && strength==0xa000,"Wrong notification pulse");
        const auto first=calls;
        require(!feedback.pulse(149) && calls==first,"Rapid notifications must coalesce");
        require(feedback.pulse(150),"Next pulse suppressed too long");
        feedback.setEnabled(false);const auto mutedCalls=calls;
        require(feedback.supported() && !feedback.pulse(300) && calls==mutedCalls,"Vibration OFF must suppress all pulses without losing capability");
        require(feedback.pulse(450,true) && duration==1000 && strength==0xffff,"Explicit user diagnostic must work with notification vibration OFF");
        feedback.setEnabled(true);require(!feedback.pulse(600) && !feedback.pulse(1449),"Notifications must not truncate the explicit motor test");require(feedback.pulse(1450),"Vibration could not be reenabled");
        feedback.shutdown();require(duration==0 && strength==0,"Shutdown must stop the motor");
        feedback.initialize(controller);require(feedback.pulse(0xfffffff0u) && feedback.pulse(140),"Tick wrap broke pulse deadline");
        fail=true;require(!feedback.pulse(400) && !feedback.supported(),"Disconnected rumble must disable safely");
        feedback.shutdown();feedback.shutdown();
        std::cout<<"Notification rumble capability, coalescing, stop and failure passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n';return 1; }
}
