#include "DisplaySleep.h"
#include <fstream>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>

namespace {
bool readValue(const std::filesystem::path& path,unsigned& value) {
    std::ifstream input(path);unsigned result=0;
    if (!(input>>result) || result>1000000) return false;
    input>>std::ws;if (!input.eof()) return false;
    value=result;return true;
}
bool writeValue(const std::filesystem::path& path,unsigned value) {
    const int fd=open(path.c_str(),O_WRONLY|O_CLOEXEC);
    if (fd<0) return false;
    const auto text=std::to_string(value)+"\n";
    ssize_t count;
    do { count=write(fd,text.data(),text.size()); } while(count<0 && errno==EINTR);
    const bool success=count==static_cast<ssize_t>(text.size());
    close(fd);return success;
}
}
void DisplaySleep::initialize(const std::filesystem::path& requested) {
    if (!resume()) return;
    power_.clear();brightness_.clear();
    auto root=requested;
    if (root.empty()) {
#ifdef __linux__
        root="/sys/class/backlight";
#else
        return;
#endif
    }
    std::error_code error;
    for (std::filesystem::directory_iterator it(root,error),end;!error && it!=end;it.increment(error)) {
        const auto path=it->path()/"bl_power";unsigned value=0;
        if (readValue(path,value) && value<=4 && access(path.c_str(),W_OK)==0) {
            power_=path;brightness_=it->path()/"brightness";break;
        }
    }
}
bool DisplaySleep::recover() {
    if (!supported()) return false;
    unsigned power=0;
    return readValue(power_,power) && (power==0 || writeValue(power_,0));
}
bool DisplaySleep::suspend() {
    if (suspended_) return true;
    if (!supported() || !readValue(power_,oldPower_) || oldPower_>4) return false;
    haveBrightness_=readValue(brightness_,oldBrightness_);
    if (!writeValue(power_,4)) return false;
    suspended_=true;return true;
}
bool DisplaySleep::resume() {
    if (!suspended_) return true;
    // Always try to restore panel power, even if restoring brightness fails.
    const bool brightness=!haveBrightness_ || writeValue(brightness_,oldBrightness_);
    const bool power=writeValue(power_,oldPower_);
    if (power) suspended_=false;
    return power && brightness;
}
