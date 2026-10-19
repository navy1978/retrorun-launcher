#include "MetadataIndex.h"
#include <algorithm>

namespace {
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
MetadataIndex::MetadataIndex(const std::vector<LibretroRecord>& records) {
    for (const auto& record:records) {
        hashes_[record.sha1].push_back(&record);
        if (!record.region.empty() && record.size) identities_[identity(record)].push_back(&record);
    }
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
