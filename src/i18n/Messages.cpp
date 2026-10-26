#include "Messages.h"
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string_view>
#include <vector>

namespace {
using Entry=std::pair<std::string,std::string>;
std::vector<Entry> catalog;
std::string selected="en";

bool load(const std::filesystem::path& path, std::vector<Entry>& entries)
{
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if (!file) return false;
    const auto size=file.tellg();
    if (size<28 || size>262144) return false;
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()),bytes.size())) return false;
    const bool little=bytes[0]==0xde && bytes[1]==0x12 && bytes[2]==0x04 && bytes[3]==0x95;
    const bool big=bytes[0]==0x95 && bytes[1]==0x04 && bytes[2]==0x12 && bytes[3]==0xde;
    if (!little && !big) return false;
    const auto word=[&](std::size_t offset) {
        std::uint32_t result=0;
        for (int i=0;i<4;++i) result|=std::uint32_t(bytes[offset+i])<<((little?i:3-i)*8);
        return result;
    };
    if (word(4)!=0) return false; // Revision 0; no plural/context APIs yet.
    const auto count=word(8), originals=word(12), translations=word(16);
    if (count>4096 || originals>bytes.size() || translations>bytes.size() ||
        count>(bytes.size()-originals)/8 || count>(bytes.size()-translations)/8) return false;
    entries.reserve(count);
    bool utf8=false;
    const auto read=[&](std::size_t table, std::string& value) {
        const auto length=word(table), offset=word(table+4);
        if (offset>=bytes.size() || length>=bytes.size()-offset || bytes[offset+length]!=0) return false;
        value.assign(reinterpret_cast<const char*>(bytes.data()+offset),length);
        return true;
    };
    for (std::uint32_t i=0;i<count;++i) {
        Entry entry;
        if (!read(originals+i*8,entry.first) || !read(translations+i*8,entry.second)) return false;
        if (entry.first.empty()) { // gettext header, require an explicit UTF-8 catalog.
            if (entry.second.find("charset=UTF-8")==std::string::npos) return false;
            utf8=true;
            continue;
        }
        if (entry.first.find('\0')!=std::string::npos || entry.second.find('\0')!=std::string::npos ||
            entry.first.find('\004')!=std::string::npos) return false;
        if (!entry.second.empty()) entries.push_back(std::move(entry));
    }
    std::sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){return a.first<b.first;});
    return utf8 && std::adjacent_find(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){
        return a.first==b.first;
    })==entries.end();
}
}

const std::vector<Messages::Language>& Messages::languages()
{
    static const std::vector<Language> supported(launcherLanguages.begin(),launcherLanguages.end());
    return supported;
}

bool Messages::select(const std::string& language,const std::filesystem::path& directory)
{
    if (language=="en") { catalog.clear(); selected="en"; return true; }
    if (std::none_of(languages().begin(),languages().end(),[&](const Language& value){
        return language==value.id;
    })) return false;
    std::vector<Entry> candidate;
    if (!load(directory/language/"LC_MESSAGES/retrorun-launcher.mo",candidate)) return false;
    catalog=std::move(candidate); selected=language;
    return true;
}

const char* Messages::translate(const char* message)
{
    const std::string_view id(message);
    const auto found=std::lower_bound(catalog.begin(),catalog.end(),id,
        [](const Entry& entry,std::string_view value){return entry.first<value;});
    return found!=catalog.end() && found->first==id ? found->second.c_str() : message;
}

const std::string& Messages::language() { return selected; }
