#pragma once
#include "LibretroScraper.h"
#include <cstdint>
#include <vector>

struct ZipIdentity {
    std::string sha1, nesPayloadSha1, snesPayloadSha1, member;
    std::uint64_t size=0;
};
// Backend-only, bounded streaming hash. No extracted file or ROM-sized buffer.
void validateNativeZip(const std::filesystem::path& path,const ScrapeCancelled& cancelled={});

ZipIdentity identifyZipRom(const std::filesystem::path& path,
    const std::vector<std::string>& extensions, bool nes,
    const ScrapeCancelled& cancelled = {}, bool snes = false);
