#include "TimeService.h"
#include <algorithm>
#include <cerrno>
#include <ctime>
#include <cstdlib>
#include <fstream>
#include <fcntl.h>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace fs=std::filesystem;
namespace {
std::string readSmall(const fs::path& path){
    std::error_code error;const auto size=fs::file_size(path,error);
    if(error)return {};
    if(size>1024*1024)throw std::runtime_error("Invalid timezone data");
    std::ifstream file(path,std::ios::binary);if(!file)throw std::runtime_error("Cannot read timezone data");
    std::string text(static_cast<std::size_t>(size),'\0');file.read(text.data(),text.size());
    if(!file && !text.empty())throw std::runtime_error("Cannot read timezone data");return text;
}
struct AtomicFile {
    std::string path;int fd=-1;
    explicit AtomicFile(const fs::path& destination):path(destination.string()+".XXXXXX"){
        fd=mkstemp(path.data());if(fd<0)throw std::runtime_error("Cannot prepare timezone setting");
    }
    ~AtomicFile(){if(fd>=0)close(fd);if(!path.empty())unlink(path.c_str());}
    void write(const std::string& text){
        std::size_t used=0;while(used<text.size()){
            const auto n=::write(fd,text.data()+used,text.size()-used);if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot save timezone setting");used+=n;
        }
        if(fsync(fd)!=0)throw std::runtime_error("Cannot sync timezone setting");
    }
    void commit(const fs::path& target){
        if(rename(path.c_str(),target.c_str())!=0)throw std::runtime_error("Cannot apply timezone setting");path.clear();
    }
};
}
TimeService::TimeService(){
#ifdef __linux__
    // Reuse the existing RetroRun OS/AmberELEC tz-data.service persistence.
    std::ifstream release("/etc/os-release");std::string line;
    while(std::getline(release,line))if(line=="ID=\"retrorunos\"" || line=="ID=retrorunos")
        paths_={"/usr/share/zoneinfo","/storage/.cache/timezone","/var/run/localtime",true,true};
#endif
}
bool TimeService::valid(const std::string& zone)const{
    if(zone.empty() || zone.size()>128 || zone.front()=='/' || zone.find("..")!=std::string::npos ||
       zone.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-/+")!=std::string::npos)return false;
    std::error_code error;const auto root=fs::canonical(paths_.zones,error);if(error)return false;
    const auto file=fs::canonical(paths_.zones/zone,error);if(error)return false;
    const auto relative=file.lexically_relative(root);if(relative.empty() || *relative.begin()=="..")return false;
    if(!fs::is_regular_file(file,error) || error)return false;
    std::ifstream data(file,std::ios::binary);char magic[4]{};data.read(magic,4);return data.gcount()==4 && std::string(magic,4)=="TZif";
}
const std::vector<std::string>& TimeService::zones(){
    if(!zones_.empty() || !supported())return zones_;
    if(valid("UTC"))zones_.push_back("UTC");
    auto tab=readSmall(paths_.zones/"zone1970.tab");if(tab.empty())tab=readSmall(paths_.zones/"zone.tab");
    std::istringstream input(tab);std::string line;
    while(std::getline(input,line)){
        if(line.empty() || line[0]=='#')continue;
        std::istringstream fields(line);std::string country,coordinates,zone;
        if(fields>>country>>coordinates>>zone && valid(zone))zones_.push_back(zone);
        if(zones_.size()>1024)throw std::runtime_error("Invalid timezone list");
    }
    std::sort(zones_.begin(),zones_.end());zones_.erase(std::unique(zones_.begin(),zones_.end()),zones_.end());return zones_;
}
std::string TimeService::timezone(){
    if(!supported())return {};
    std::istringstream cache(readSmall(paths_.cache));std::string line;
    while(std::getline(cache,line))if(line.rfind("TIMEZONE=",0)==0){
        auto value=line.substr(9);if(value.size()>=2 && value.front()=='"' && value.back()=='"')value=value.substr(1,value.size()-2);
        if(valid(value))return value;
    }
    std::error_code error;auto link=fs::read_symlink(paths_.localtime,error);if(error)return "UTC";
    if(link.is_relative())link=paths_.localtime.parent_path()/link;
    auto relative=link.lexically_normal().lexically_relative(paths_.zones.lexically_normal()).generic_string();
    return valid(relative)?relative:"UTC";
}
void TimeService::setTimezone(const std::string& zone){
    if(!supported() || !valid(zone))throw std::runtime_error("Timezone is unavailable");
    const auto& available=zones();if(std::find(available.begin(),available.end(),zone)==available.end())throw std::runtime_error("Timezone is unavailable");
    fs::create_directories(paths_.cache.parent_path());
    const bool existed=fs::exists(paths_.cache);const auto old=readSmall(paths_.cache);
    AtomicFile prepared(paths_.cache);prepared.write("TIMEZONE="+zone+"\n");
    // Prepare the runtime symlink before touching persistent configuration.
    AtomicFile link(paths_.localtime);close(link.fd);link.fd=-1;unlink(link.path.c_str());
    const auto target=fs::absolute(paths_.zones/zone).lexically_normal();
    if(symlink(target.c_str(),link.path.c_str())!=0)throw std::runtime_error("Cannot prepare timezone link");
    prepared.commit(paths_.cache);
    try{link.commit(paths_.localtime);}catch(...){
        if(existed){AtomicFile rollback(paths_.cache);rollback.write(old);rollback.commit(paths_.cache);}
        else unlink(paths_.cache.c_str());
        throw;
    }
    if(paths_.updateProcess){const auto value=":"+target.string();setenv("TZ",value.c_str(),1);tzset();}
}
