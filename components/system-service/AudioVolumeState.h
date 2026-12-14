#pragma once
#include <filesystem>
#include <algorithm>
#include <string>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

// Keep the last audible mixer level and the current master percentage in
// separate files. O_NOFOLLOW prevents reading a substituted symlink.
namespace audio_volume {
inline int remembered(const std::filesystem::path& path,int maximum=100){
    const int fallback=static_cast<int>((maximum*90LL+50)/100);
    const int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return fallback;
    struct stat st{};char data[12]{};
    const bool regular=fstat(fd,&st)==0 && S_ISREG(st.st_mode) && st.st_size>0 && st.st_size<12;
    const auto size=regular?read(fd,data,11):-1;close(fd);
    if(size<=0)return fallback;
    std::string value(data,static_cast<std::size_t>(size));
    if(!value.empty() && value.back()=='\n')value.pop_back();
    if(value.empty() || value.find_first_not_of("0123456789")!=std::string::npos)return fallback;
    const auto level=std::stoll(value);return level>0 && level<=maximum?static_cast<int>(level):fallback;
}
inline void remember(const std::filesystem::path& path,int level,int maximum=100,int minimum=1){
    if(level<minimum || level>maximum)return;
    auto name=path.string()+".tmp-XXXXXX";const int fd=mkstemp(name.data());
    if(fd<0)throw std::runtime_error("Cannot save audio volume");
    const auto value=std::to_string(level)+"\n";
    bool ok=fchmod(fd,0600)==0 && write(fd,value.data(),value.size())==static_cast<ssize_t>(value.size()) && fsync(fd)==0;
    if(close(fd)!=0)ok=false;
    if(!ok || rename(name.c_str(),path.c_str())!=0){unlink(name.c_str());throw std::runtime_error("Cannot save audio volume");}
}
}
