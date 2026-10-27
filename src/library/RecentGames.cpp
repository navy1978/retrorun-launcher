#include "RecentGames.h"
#include <pugixml.hpp>
#include <algorithm>
#include <charconv>
#include <sstream>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <limits>

namespace {
std::uint64_t integer(const char* text,bool zero=false) {
    std::uint64_t value=0;const std::string input=text;
    const auto result=std::from_chars(input.data(),input.data()+input.size(),value);
    if(result.ec!=std::errc{} || result.ptr!=input.data()+input.size() || (!zero && !value))
        throw std::runtime_error("Invalid activity number");
    return value;
}
bool valid(const std::string& system,const std::string& path) {
    return !system.empty() && system.size()<=128 && !path.empty() && path.size()<=4096;
}
}
std::vector<RecentGame> RecentGames::load(const std::filesystem::path& file) {
    std::vector<RecentGame> entries;if(!std::filesystem::exists(file))return entries;
    pugi::xml_document doc;
    if(std::filesystem::file_size(file)>256*1024 || !doc.load_file(file.c_str()) || !doc.child("activity") ||
       std::string(doc.child("activity").attribute("version").value())!="1")throw std::runtime_error("Invalid activity file");
    for(const auto node:doc.child("activity").children("game")) {
        RecentGame entry{node.attribute("system").value(),node.attribute("path").value(),
            integer(node.attribute("launched").value()),integer(node.attribute("count").value())};
        if(!valid(entry.system,entry.path) || entries.size()>=limit || std::any_of(entries.begin(),entries.end(),[&](const RecentGame& old){return old.system==entry.system && old.path==entry.path;}))
            throw std::runtime_error("Invalid activity entry");
        if(node.attribute("lastSessionSeconds"))entry.lastSessionSeconds=integer(node.attribute("lastSessionSeconds").value(),true);
        if(node.attribute("totalSessionSeconds"))entry.totalSessionSeconds=integer(node.attribute("totalSessionSeconds").value(),true);
        entry.sessionPending=node.attribute("sessionPending").as_bool(false);
        entry.lastOutcome=node.attribute("lastOutcome").value();
        if(!entry.lastOutcome.empty() && entry.lastOutcome!="clean" && entry.lastOutcome!="crash" && entry.lastOutcome!="error" && entry.lastOutcome!="interrupted")throw std::runtime_error("Invalid activity outcome");
        entries.push_back(std::move(entry));
    }
    return entries;
}
namespace {
std::filesystem::path stageEntries(const std::filesystem::path& file,const std::vector<RecentGame>& entries){
    pugi::xml_document doc;auto root=doc.append_child("activity");root.append_attribute("version")="1";
    for(const auto& entry:entries){auto node=root.append_child("game");node.append_attribute("system")=entry.system.c_str();node.append_attribute("path")=entry.path.c_str();node.append_attribute("launched")=static_cast<unsigned long long>(entry.launched);node.append_attribute("count")=static_cast<unsigned long long>(entry.count);
        if(entry.lastSessionSeconds)node.append_attribute("lastSessionSeconds")=static_cast<unsigned long long>(*entry.lastSessionSeconds);
        node.append_attribute("totalSessionSeconds")=static_cast<unsigned long long>(entry.totalSessionSeconds);
        node.append_attribute("sessionPending")=entry.sessionPending;
        if(!entry.lastOutcome.empty())node.append_attribute("lastOutcome")=entry.lastOutcome.c_str();}
    std::ostringstream output;doc.save(output,"  ");const auto bytes=output.str();
    if(bytes.size()>256*1024)throw std::runtime_error("Activity file too large");
    if(!file.parent_path().empty())std::filesystem::create_directories(file.parent_path());
    const auto pending=file.string()+".pending";std::string temporary=pending+".XXXXXX";
    int fd=mkstemp(temporary.data());if(fd<0)throw std::runtime_error("Cannot prepare activity");
    struct Cleanup {int& fd;std::string& path;~Cleanup(){if(fd>=0)close(fd);unlink(path.c_str());}} cleanup{fd,temporary};
    std::size_t used=0;while(used<bytes.size()) {const auto n=write(fd,bytes.data()+used,bytes.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0)throw std::runtime_error("Cannot write activity");used+=static_cast<std::size_t>(n);}
    if(fsync(fd)!=0)throw std::runtime_error("Cannot sync activity");const int closed=close(fd);fd=-1;
    if(closed!=0 || rename(temporary.c_str(),pending.c_str())!=0)throw std::runtime_error("Cannot stage activity");return pending;
}
}
std::filesystem::path RecentGames::stage(const std::filesystem::path& file,const std::string& system,const std::string& rom,std::uint64_t when) {
    if(!valid(system,rom) || !when)throw std::runtime_error("Invalid activity launch");
    auto entries=load(file);std::uint64_t count=1;RecentGame next;
    const auto previous=std::find_if(entries.begin(),entries.end(),[&](const RecentGame& old){return old.system==system && old.path==rom;});
    if(previous!=entries.end()){next=*previous;count=previous->count==std::numeric_limits<std::uint64_t>::max()?previous->count:previous->count+1;entries.erase(previous);}
    next.system=system;next.path=rom;next.launched=when;next.count=count;next.lastSessionSeconds.reset();next.lastOutcome.clear();next.sessionPending=true;entries.insert(entries.begin(),std::move(next));if(entries.size()>limit)entries.resize(limit);
    return stageEntries(file,entries);
}

bool RecentGames::complete(const std::filesystem::path& file,const std::string& system,const std::string& rom,
    std::uint64_t launched,std::uint64_t seconds,const std::string& outcome){
    if(!valid(system,rom) || !launched || seconds>31ULL*24*60*60 ||
       (outcome!="clean" && outcome!="crash" && outcome!="error" && outcome!="interrupted"))throw std::runtime_error("Invalid activity completion");
    auto entries=load(file);
    auto found=std::find_if(entries.begin(),entries.end(),[&](const RecentGame& entry){return entry.system==system && entry.path==rom && entry.launched==launched;});
    if(found==entries.end())return false;
    // A completed launch may be reported only once. stage() resets completion ownership
    // for the next launch while keeping its previous session statistics.
    if(!found->sessionPending)return false;
    found->sessionPending=false;found->lastSessionSeconds=seconds;
    found->totalSessionSeconds=std::numeric_limits<std::uint64_t>::max()-found->totalSessionSeconds<seconds?
        std::numeric_limits<std::uint64_t>::max():found->totalSessionSeconds+seconds;
    found->lastOutcome=outcome;
    const auto pending=stageEntries(file,entries);std::filesystem::rename(pending,file);return true;
}

std::size_t RecentGames::remove(const std::filesystem::path& file,const std::string& system,const std::string& rom,bool all){
    if(!all && !valid(system,rom))throw std::runtime_error("Invalid activity entry");
    auto entries=load(file);const auto before=entries.size();
    entries.erase(std::remove_if(entries.begin(),entries.end(),[&](const RecentGame& entry){return all || (entry.system==system && entry.path==rom);}),entries.end());
    if(entries.size()!=before){const auto pending=stageEntries(file,entries);std::filesystem::rename(pending,file);}
    return before-entries.size();
}
