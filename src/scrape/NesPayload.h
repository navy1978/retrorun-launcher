#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>

// Conservative trainer-free iNES/NES2 payload policy shared by raw and ZIP ROMs.
inline bool completeNesPayload(const std::array<unsigned char,16>& header, std::uint64_t fileSize)
{
    if (std::memcmp(header.data(), "NES\x1a", 4) || (header[6]&4)) return false;
    const auto version = header[7]&12;
    if (version != 0 && version != 8) return false;
    const bool nes2 = version == 8;
    if (nes2 && (header[14]&3)) return false;
    auto size = [&](unsigned low,unsigned high,std::uint64_t unit) -> std::uint64_t {
        if (!nes2) return low*unit;
        if (high != 15) return (low+(high<<8))*unit;
        const unsigned exponent = low>>2, multiplier = (low&3)*2+1;
        if (multiplier > (std::numeric_limits<std::uint64_t>::max()>>exponent))
            return std::numeric_limits<std::uint64_t>::max();
        return static_cast<std::uint64_t>(multiplier)<<exponent;
    };
    const auto prg = size(header[4],header[9]&15,16384);
    const auto chr = size(header[5],header[9]>>4,8192);
    return fileSize > 16 && prg && prg <= fileSize-16 && chr == fileSize-16-prg;
}
