#pragma once
#include "RdbReader.h"
#include <optional>
#include <unordered_map>

inline constexpr const char* LibretroMetadataPolicy="libretro-consensus-v1";
struct MetadataMatch {
    LibretroRecord record;
    std::vector<std::string> sourceHashes;
};
// One index per explicit scrape job/system. References the provider's records;
// no file/network access, fuzzy matching or UI dependency.
class MetadataIndex {
public:
    explicit MetadataIndex(const std::vector<LibretroRecord>& records,const std::string& discSystem={});
    bool contains(const std::string& sha1) const { return hashes_.find(sha1)!=hashes_.end(); }
    std::optional<MetadataMatch> find(const std::string& sha1,std::uint64_t size) const;
    std::optional<MetadataMatch> findArchiveName(const std::string& filename,std::uint64_t size) const;
    std::optional<MetadataMatch> findSerial(const std::string& serial,const std::string& system,
        std::uint64_t trackBytes=0,const std::string& region={}) const;
private:
    using Group=std::vector<const LibretroRecord*>;
    std::unordered_map<std::string,Group> hashes_,identities_,archiveNames_;
    Group serialRecords_;
    std::unordered_map<std::string,Group> serials_;
    std::string serialSystem_;
};
