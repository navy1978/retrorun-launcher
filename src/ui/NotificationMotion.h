#pragma once
#include <SDL.h>

// Monotonic animation/lifetime shared by cached notification overlays.
class NotificationMotion {
public:
    explicit NotificationMotion(Uint32 lifetime):lifetime_(lifetime) {}
    void show(Uint32 now) {
        from_=visible_?hiddenFraction():1.0f;
        shown_=now;elapsed_=0;visible_=true;
    }
    void setLifetime(Uint32 lifetime) { lifetime_=lifetime; }
    void hide() { visible_=false; }
    bool update(Uint32 now) {
        if (!visible_) return false;
        const bool moving=isAnimating();
        elapsed_=now-shown_;
        if (elapsed_>=lifetime_) { visible_=false;return true; }
        return moving || isAnimating();
    }
    void setAnimationsEnabled(bool enabled) { animations_=enabled; }
    bool visible() const { return visible_; }
    bool isAnimating() const {
        return visible_ && animations_ && ((elapsed_<slideTime && from_>0) || elapsed_>=lifetime_-slideTime);
    }
    float hiddenFraction() const {
        if (!animations_) return 0;
        if (elapsed_<slideTime) {
            const float remaining=1.0f-elapsed_/static_cast<float>(slideTime);
            return from_*remaining*remaining*remaining;
        }
        if (elapsed_>=lifetime_-slideTime) {
            const float progress=(elapsed_-(lifetime_-slideTime))/static_cast<float>(slideTime);
            return progress*progress*progress;
        }
        return 0;
    }
private:
    static constexpr Uint32 slideTime=180;
    Uint32 lifetime_,shown_=0,elapsed_=0;
    float from_=1;
    bool visible_=false,animations_=true;
};
