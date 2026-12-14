#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

inline int uiSoundGain(int percent)
{
    const int level = std::clamp(percent, 0, 100);
    return level * level;
}

inline void applyUiSoundGain(std::uint8_t* pcm, std::size_t size, int gain)
{
    constexpr int fullGain = 10000;
    if (gain == fullGain) return;
    for (std::size_t offset = 0; offset + sizeof(std::int16_t) <= size; offset += sizeof(std::int16_t)) {
        std::int16_t sample;
        std::memcpy(&sample, pcm + offset, sizeof sample);
        sample = static_cast<std::int16_t>(sample * gain / fullGain);
        std::memcpy(pcm + offset, &sample, sizeof sample);
    }
}
