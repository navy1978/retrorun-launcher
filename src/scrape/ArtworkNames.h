#pragma once
#include "LibretroScraper.h"
#include <unordered_map>
#include <vector>

// Names attested by an exact ROM SHA-1 and byte count in an upstream DAT.
// No filename matching, punctuation guessing or region/revision stripping.
class ArtworkNames {
public:
    explicit ArtworkNames(const std::filesystem::path& dat,const ScrapeCancelled& cancelled={});
    std::vector<std::string> find(const std::string& sha1,std::uint64_t size) const;
private:
    struct Entry {std::uint64_t size=0;std::string game;std::vector<std::string> names;bool ambiguous=false;};
    std::unordered_map<std::string,std::vector<Entry>> entries_;
};
