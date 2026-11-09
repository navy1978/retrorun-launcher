#include "catalog/SystemCatalog.h"
#include "MetadataIndex.h"
#include <algorithm>
#include <cctype>

namespace {
std::string serialKey(std::string value,const std::string& system);
std::string archiveKey(std::string name){
    if(name.empty() || name.size()>255 || name.find_first_of("/\\")!=std::string::npos)return {};
    for(auto& c:name){if(static_cast<unsigned char>(c)<32)return {};if(c>='A' && c<='Z')c+= 'a'-'A';}
    if(name.size()<5 || name.substr(name.size()-4)!=".zip")return {};
    return name;
}
std::string identity(const LibretroRecord& record) {
    // Length prefixes prevent separator collisions in untrusted database text.
    return std::to_string(record.name.size())+":"+record.name+
        std::to_string(record.region.size())+":"+record.region+":"+std::to_string(record.size);
}
template<class Value> struct Consensus { Value value{}; bool conflict=false; std::string hash; };
template<class Group,class Value>
Consensus<Value> consensus(const Group& group,Value LibretroRecord::*field) {
    Consensus<Value> result;
    for (const auto* record:group) {
        const auto& value=record->*field;
        if (value==Value{}) continue;
        if (result.value!=Value{} && result.value!=value) { result.conflict=true;result.value={};return result; }
        result.value=value;
        if (result.hash.empty() || record->sha1<result.hash) result.hash=record->sha1;
    }
    return result;
}
}
MetadataIndex::MetadataIndex(const std::vector<LibretroRecord>& records,const std::string& system) : serialSystem_(system) {
    const bool arcade=isArcadeSystem(system);
    for (const auto& record:records) {
        if(arcade){const auto key=archiveKey(record.romName);if(!key.empty())archiveNames_[key].push_back(&record);}
        if (!record.sha1.empty()) hashes_[record.sha1].push_back(&record);
        if (!record.serial.empty() && record.serial.size()<=64) {
            serialRecords_.push_back(&record);
            if (!system.empty()) serials_[serialKey(record.serial,system)].push_back(&record);
        }
        if (!record.region.empty() && record.size) identities_[identity(record)].push_back(&record);
    }
}
std::optional<MetadataMatch> MetadataIndex::findArchiveName(const std::string& filename,std::uint64_t size) const {
    const auto found=archiveNames_.find(archiveKey(filename));if(found==archiveNames_.end())return {};
    const auto& group=found->second;const auto& first=*group.front();
    for(const auto* record:group)if(record->name!=first.name)return {}; // Ambiguous set: never guess.
    MetadataMatch result{first,{}};result.record.size=size;
    result.record.region=consensus(group,&LibretroRecord::region).value;
    result.record.developer=consensus(group,&LibretroRecord::developer).value;
    result.record.genre=consensus(group,&LibretroRecord::genre).value;
    result.record.year=consensus(group,&LibretroRecord::year).value;
    for(const auto* record:group)if(!record->sha1.empty())result.sourceHashes.push_back(record->sha1);
    std::sort(result.sourceHashes.begin(),result.sourceHashes.end());
    result.sourceHashes.erase(std::unique(result.sourceHashes.begin(),result.sourceHashes.end()),result.sourceHashes.end());
    return result;
}
std::optional<MetadataMatch> MetadataIndex::find(const std::string& sha1,std::uint64_t size) const {
    const auto found=hashes_.find(sha1);
    if (found==hashes_.end()) return {};
    const auto& exact=found->second;
    const auto& first=*exact.front();
    for (const auto* record:exact)
        if (record->name!=first.name || (record->size && record->size!=size)) return {};
    MetadataMatch result{first,{sha1}};
    result.record.size=size;
    const auto region=consensus(exact,&LibretroRecord::region);
    result.record.region=region.value; // Conflicting regions prohibit variant enrichment.
    const Group* variants=nullptr;
    if (!region.conflict && !region.value.empty()) {
        const auto group=identities_.find(identity(result.record));
        if (group!=identities_.end()) variants=&group->second;
    }
    const auto merge=[&](auto member) {
        auto value=consensus(exact,member);
        // Never replace exact data, nor resolve a conflict by selecting a variant.
        if (!value.conflict && value.value==decltype(value.value){} && variants) value=consensus(*variants,member);
        result.record.*member=value.value;
        if (!value.conflict && value.value!=decltype(value.value){} && !value.hash.empty())
            result.sourceHashes.push_back(value.hash);
    };
    merge(&LibretroRecord::developer);merge(&LibretroRecord::genre);merge(&LibretroRecord::year);
    std::sort(result.sourceHashes.begin(),result.sourceHashes.end());
    result.sourceHashes.erase(std::unique(result.sourceHashes.begin(),result.sourceHashes.end()),result.sourceHashes.end());
    return result;
}

namespace {
std::string serialKey(std::string value,const std::string& system) {
    value.erase(std::remove_if(value.begin(),value.end(),[](unsigned char c){return std::isspace(c) || c==0;}),value.end());
    for (auto& c:value) c=std::toupper(static_cast<unsigned char>(c));
    if(system=="psp")value.erase(std::remove_if(value.begin(),value.end(),[](char c){return c=='-' || c=='_';}),value.end());
    // Normalize documented Sega product-number formatting, never game filenames.
    // Saturn boot headers use MK_8120050 while labels use MK81200-50.
    // Dreamcast boot headers use T1401N while labels use T-1401N.
    if(system=="dreamcast" || system=="saturn" || system=="segacd"){
        const bool mk=value.rfind("MK",0)==0;
        if(mk){value.erase(0,2);if(!value.empty() && (value[0]=='-' || value[0]=='_'))value.erase(0,1);}
        if(system=="dreamcast" || system=="saturn"){
            const auto suffix=value.find_last_of("-_");
            if(suffix!=std::string::npos && value.size()-suffix==3 &&
               std::isdigit(static_cast<unsigned char>(value[suffix+1])) && std::isdigit(static_cast<unsigned char>(value[suffix+2])))value.resize(suffix);
            if(system=="saturn" && mk && value.size()==7 && std::all_of(value.begin(),value.end(),[](unsigned char c){return std::isdigit(c);}))value.resize(5);
            value.erase(std::remove_if(value.begin(),value.end(),[](char c){return c=='-' || c=='_';}),value.end());
        }
    }
    return value;
}
}
std::optional<MetadataMatch> MetadataIndex::findSerial(const std::string& serial,const std::string& system,
    std::uint64_t bytes,const std::string& region) const {
    const auto key=serialKey(serial,system);if (key.empty()) return {};
    Group group;
    if (system==serialSystem_) {
        const auto found=serials_.find(key);if(found!=serials_.end())group=found->second;
    } else for (const auto* record:serialRecords_) if (serialKey(record->serial,system)==key) group.push_back(record);
    if (group.empty()) return {};
    // The region comes from the disc's boot header. Filter it before comparing
    // data-track sizes: redumps/repacked tracks may coincide with another region.
    if (!region.empty()) {
        Group exact;for (const auto* record:group) if (record->region==region) exact.push_back(record);
        if (exact.empty()) return {};
        group=std::move(exact);
    }
    if (bytes) {
        Group exact;for (const auto* record:group) if (record->size==bytes) exact.push_back(record);
        if (!exact.empty()) group=std::move(exact);
    }
    const auto& first=*group.front();
    for (const auto* record:group) if (record->name!=first.name || record->region!=first.region) return {};
    MetadataMatch result{first,{}};result.record.size=0;
    result.record.developer=consensus(group,&LibretroRecord::developer).value;
    result.record.genre=consensus(group,&LibretroRecord::genre).value;
    result.record.year=consensus(group,&LibretroRecord::year).value;
    for (const auto* record:group) if (!record->sha1.empty()) result.sourceHashes.push_back(record->sha1);
    std::sort(result.sourceHashes.begin(),result.sourceHashes.end());result.sourceHashes.erase(std::unique(result.sourceHashes.begin(),result.sourceHashes.end()),result.sourceHashes.end());
    return result;
}
