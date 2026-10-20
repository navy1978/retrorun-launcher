#include "RetroRunMedia.h"
#include <fstream>
#include <sstream>
#include <set>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#include <optional>

namespace fs=std::filesystem;
namespace {
std::string trim(const std::string& value) {
    const auto first=value.find_first_not_of(" \t\r\n");
    return first==std::string::npos?"":value.substr(first,value.find_last_not_of(" \t\r\n")-first+1);
}
fs::path profilePath(const std::string& value,const fs::path& base) {
    fs::path path=value;
    if(value.rfind("~/",0)==0) {const char* home=std::getenv("HOME");if(!home)return {};path=fs::path(home)/value.substr(2);}
    return fs::absolute(path.is_relative()?base/path:path).lexically_normal();
}
std::optional<std::string> parseValue(const std::string& raw) {
    auto value=trim(raw);if(value.empty())return value;
    if(value[0]=='"' || value[0]=='\'') {
        const char quote=value[0];std::string decoded;std::size_t i=1;
        for(;i<value.size();++i) {
            char c=value[i];if(c==quote)break;
            if(c=='\\') {
                if(++i==value.size())return {};
                c=value[i];
                if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';
                else if(c!='\\' && c!='"' && c!='\'')decoded+='\\';
            }
            decoded+=c;
        }
        if(i==value.size())return {};
        const auto tail=trim(value.substr(i+1));if(!tail.empty() && tail[0]!='#' && tail[0]!=';')return {};
        return decoded;
    }
    char quote=0;bool escaped=false;
    for(std::size_t i=0;i<value.size();++i) {
        const char c=value[i];if(escaped){escaped=false;continue;}
        if(quote && c=='\\'){escaped=true;continue;}
        if(quote){if(c==quote)quote=0;continue;}
        if(c=='"' || c=='\''){quote=c;continue;}
        if((c=='#' || c==';') && (!i || value[i-1]==' ' || value[i-1]=='\t'))return trim(value.substr(0,i));
    }
    return value;
}
std::optional<std::string> screenshotSetting(const fs::path& config) {
    const int fd=open(config.c_str(),O_RDONLY|O_NONBLOCK|O_CLOEXEC);if(fd<0)return {};
    struct Close{int fd;~Close(){close(fd);}} closeFile{fd};struct stat info{};
    if(fstat(fd,&info)!=0 || !S_ISREG(info.st_mode) || info.st_size<0 || info.st_size>1024*1024)return {};
    std::string text(static_cast<std::size_t>(info.st_size),'\0');std::size_t used=0;
    while(used<text.size()) {const auto count=read(fd,text.data()+used,text.size()-used);if(count<0 && errno==EINTR)continue;if(count<=0)return {};used+=static_cast<std::size_t>(count);}
    if(text.find('\0')!=std::string::npos)return {};
    if(text.rfind("\xef\xbb\xbf",0)==0)text.erase(0,3);
    std::istringstream input(text);std::string line;std::optional<std::string> result;
    while(std::getline(input,line)) {
        const auto separator=line.find('=');if(separator==std::string::npos || trim(line.substr(0,separator))!="retrorun_screenshot_folder")continue;
        if(auto value=parseValue(line.substr(separator+1)))result=std::move(*value);
    }
    return result;
}
}
std::vector<fs::path> screenshotDirectories(const std::vector<System>& systems,const fs::path& configDirectory) {
    std::set<fs::path> roots;std::set<std::pair<fs::path,fs::path>> profiles;
    for(const auto& system:systems) {
        if(!system.retroRun || system.retroRun->config.empty())continue;
        const auto& profile=*system.retroRun;
        const auto config=profilePath(profile.config,configDirectory);
        const auto working=profile.workingDirectory.empty()?fs::absolute(configDirectory):profilePath(profile.workingDirectory,configDirectory);
        if(config.empty() || working.empty() || !profiles.emplace(config,working).second)continue;
        const auto value=screenshotSetting(config);if(!value || value->empty())continue;
        fs::path path=*value;if(path.is_relative())path=working/path;
        std::error_code error;path=fs::canonical(path,error);
        if(!error && fs::is_directory(path,error) && !error)roots.insert(std::move(path));
    }
    return {roots.begin(),roots.end()};
}
