#include "BrightnessService.h"
#include <fstream>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <stdexcept>
#include <algorithm>

namespace {
unsigned number(const std::filesystem::path& path) {
    std::ifstream input(path);unsigned value=0;
    if (!(input>>value) || value>1000000) throw std::runtime_error("Cannot read backlight value");
    input>>std::ws;if (!input.eof()) throw std::runtime_error("Invalid backlight value");
    return value;
}
bool put(const std::filesystem::path& path,unsigned value) {
    const int fd=open(path.c_str(),O_WRONLY|O_TRUNC|O_CLOEXEC);if(fd<0)return false;
    const auto text=std::to_string(value)+"\n";
    ssize_t count;do{count=write(fd,text.data(),text.size());}while(count<0 && errno==EINTR);
    const bool ok=count==static_cast<ssize_t>(text.size());close(fd);return ok;
}
}
void BrightnessService::initialize(const std::filesystem::path& requested,const std::filesystem::path& persistence) {
    brightness_.clear();maximum_=0;persistence_=persistence;
    auto root=requested;
    if(root.empty()) {
#ifdef __linux__
        root="/sys/class/backlight";
        std::ifstream release("/etc/os-release");std::string line;
        while(std::getline(release,line))if(line=="ID=\"retrorunos\"" || line=="ID=retrorunos")
            persistence_="/storage/.config/retrorun-device/brightness";
#else
        return;
#endif
    }
    std::error_code error;
    for(std::filesystem::directory_iterator it(root,error),end;!error && it!=end;it.increment(error)) {
        try {
            const auto path=it->path()/"brightness";const auto max=number(it->path()/"max_brightness");
            if(max && number(path)<=max && access(path.c_str(),W_OK)==0) { brightness_=path;maximum_=max;break; }
        } catch(const std::exception&) { /* Ignore unavailable panels. */ }
    }
}
int BrightnessService::percent() const {
    if(!supported())throw std::runtime_error("Brightness unavailable");
    const auto value=number(brightness_);if(value>maximum_)throw std::runtime_error("Invalid brightness range");
    return static_cast<int>((value*100+maximum_/2)/maximum_);
}
int BrightnessService::setPercent(int value) {
    if(!supported() || value<5 || value>100)throw std::runtime_error("Invalid brightness request");
    const auto previous=number(brightness_);
    if(previous>maximum_)throw std::runtime_error("Invalid brightness range");
    // Round up so low-resolution panels never turn black through this setting.
    const unsigned raw=std::max(1u,(maximum_*static_cast<unsigned>(value)+99)/100);
    const unsigned actual=(raw*100+maximum_/2)/maximum_;
    std::string temporary;int fd=-1;
    try {
        if(!persistence_.empty()) {
            std::filesystem::create_directories(persistence_.parent_path());
            temporary=persistence_.string()+".XXXXXX";fd=mkstemp(temporary.data());
            if(fd<0)throw std::runtime_error("Cannot prepare brightness setting");
            const auto text=std::to_string(actual)+"\n";
            if(write(fd,text.data(),text.size())!=static_cast<ssize_t>(text.size()) || fsync(fd)!=0)
                throw std::runtime_error("Cannot save brightness setting");
            const int result=close(fd);fd=-1;if(result!=0)throw std::runtime_error("Cannot close brightness setting");
        }
        if(!put(brightness_,raw))throw std::runtime_error("Cannot apply brightness");
        if(!persistence_.empty() && rename(temporary.c_str(),persistence_.c_str())!=0) {
            const bool restored=put(brightness_,previous);
            throw std::runtime_error(restored?"Cannot persist brightness; restored previous value":"Cannot persist or restore brightness");
        }
    } catch(...) {
        if(fd>=0)close(fd);if(!temporary.empty())unlink(temporary.c_str());throw;
    }
    return static_cast<int>(actual);
}
