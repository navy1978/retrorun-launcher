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
std::uint64_t integer(const char* text) {
    std::uint64_t value=0;const std::string input=text;
    const auto result=std::from_chars(input.data(),input.data()+input.size(),value);
    if(result.ec!=std::errc{} || result.ptr!=input.data()+input.size() || !value)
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
        entries.push_back(std::move(entry));
    }
    return entries;
}
std::filesystem::path RecentGames::stage(const std::filesystem::path& file,const std::string& system,const std::string& rom,std::uint64_t when) {
    if(!valid(system,rom) || !when)throw std::runtime_error("Invalid activity launch");
    auto entries=load(file);std::uint64_t count=1;
    const auto previous=std::find_if(entries.begin(),entries.end(),[&](const RecentGame& old){return old.system==system && old.path==rom;});
    if(previous!=entries.end()){count=previous->count==std::numeric_limits<std::uint64_t>::max()?previous->count:previous->count+1;entries.erase(previous);}
    entries.insert(entries.begin(),{system,rom,when,count});if(entries.size()>limit)entries.resize(limit);
    pugi::xml_document doc;auto root=doc.append_child("activity");root.append_attribute("version")="1";
    for(const auto& entry:entries){auto node=root.append_child("game");node.append_attribute("system")=entry.system.c_str();node.append_attribute("path")=entry.path.c_str();node.append_attribute("launched")=static_cast<unsigned long long>(entry.launched);node.append_attribute("count")=static_cast<unsigned long long>(entry.count);}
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
