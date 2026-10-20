#pragma once
#include <cstddef>
#include <cstdint>

// Stereo PCM16 envelope. Owned by the audio callback; callers hold SDL's lock.
class AudioFade {
public:
    void start(unsigned frames) { total_=remaining_=frames?frames:1;active_=true; }
    void cancel() { active_=false; }
    bool finished() const { return active_ && remaining_==0; }
    void apply(std::int16_t* pcm,std::size_t frames) {
        if (!active_) return;
        for (std::size_t frame=0;frame<frames;++frame) {
            for (unsigned channel=0;channel<2;++channel)
                pcm[frame*2+channel]=static_cast<std::int16_t>(static_cast<std::int64_t>(pcm[frame*2+channel])*remaining_/total_);
            if (remaining_) --remaining_;
        }
    }
private:
    unsigned total_=1,remaining_=0;
    bool active_=false;
};
