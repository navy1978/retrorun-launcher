#include "RetroRunDiagnostics.h"
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace {
std::string trim(const std::string& s){const auto a=s.find_first_not_of(" \t\r");return a==std::string::npos?"":s.substr(a,s.find_last_not_of(" \t\r")-a+1);}
std::string key(const std::string& line){const auto a=trim(line);if(a.empty() || a[0]=='#' || a[0]==';')return {};const auto p=a.find('=');return p==std::string::npos?"":trim(a.substr(0,p));}
struct Snapshot {
    std::filesystem::path path;
    std::string text;
    struct stat original{};
    explicit Snapshot(const std::filesystem::path& source){
        if(source.empty())throw std::runtime_error("RetroRun configuration is unavailable");
        path=std::filesystem::canonical(source);
        const int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_NOFOLLOW);
        if(fd<0)throw std::runtime_error("Cannot read RetroRun configuration");
        struct Close{int fd;~Close(){close(fd);}} guard{fd};
        if(fstat(fd,&original)!=0 || !S_ISREG(original.st_mode) || original.st_size<0 || original.st_size>1024*1024)
            throw std::runtime_error("Invalid RetroRun configuration");
        text.resize(static_cast<std::size_t>(original.st_size));std::size_t used=0;
        while(used<text.size()){
            const auto n=read(fd,text.data()+used,text.size()-used);
            if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot read RetroRun configuration");used+=n;
        }
        if(text.find('\0')!=std::string::npos)throw std::runtime_error("Invalid RetroRun configuration");
    }
};
void patch(const std::filesystem::path& path,const char* setting,const std::string& value){
    Snapshot source(path);std::istringstream in(source.text);std::string line,result;bool found=false;
    while(std::getline(in,line)){
        if(key(line)==setting){line=std::string(setting)+" = "+value;found=true;}
        result+=line;result+='\n';
    }
    if(!found)result+=std::string(setting)+" = "+value+"\n";
    if(result==source.text)return;
    std::string temporary=source.path.string()+".XXXXXX";int fd=mkstemp(temporary.data());
    if(fd<0)throw std::runtime_error("Cannot save RetroRun configuration");
    struct Cleanup{int fd;const std::string& path;~Cleanup(){if(fd>=0)close(fd);unlink(path.c_str());}} cleanup{fd,temporary};
    if(fchmod(fd,source.original.st_mode&0777)!=0)throw std::runtime_error("Cannot preserve RetroRun configuration permissions");
    std::size_t used=0;while(used<result.size()){
        const auto n=write(fd,result.data()+used,result.size()-used);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)throw std::runtime_error("Cannot save RetroRun configuration");used+=n;
    }
    if(fsync(fd)!=0)throw std::runtime_error("Cannot sync RetroRun configuration");
    struct stat current{};
    if(stat(source.path.c_str(),&current)!=0 || current.st_dev!=source.original.st_dev || current.st_ino!=source.original.st_ino ||
       current.st_size!=source.original.st_size || current.st_mtime!=source.original.st_mtime || current.st_ctime!=source.original.st_ctime)
        throw std::runtime_error("RetroRun configuration changed; reopen Logs");
    // Compare contents as well: sub-second edits can retain the same size/time.
    if(Snapshot(source.path).text!=source.text)throw std::runtime_error("RetroRun configuration changed; reopen Logs");
    const int closed=close(fd);cleanup.fd=-1;
    if(closed!=0 || rename(temporary.c_str(),source.path.c_str())!=0)throw std::runtime_error("Cannot replace RetroRun configuration");
}
}

RetroRunDiagnostics RetroRunDiagnostics::load(const std::filesystem::path& path){
    Snapshot source(path);RetroRunDiagnostics result;std::istringstream in(source.text);std::string line;
    while(std::getline(in,line)){
        const auto name=key(line);if(name!="retrorun_log_level" && name!="retrorun_log_to_file")continue;
        auto value=trim(line.substr(line.find('=')+1));const auto comment=value.find_first_of("#;");if(comment!=std::string::npos)value=trim(value.substr(0,comment));
        if(name=="retrorun_log_level")result.level=value;
        else result.fileLogging=value=="true" || value=="1" || value=="enabled" || value=="yes";
    }
    return result;
}
void RetroRunDiagnostics::setLevel(const std::filesystem::path& path,const std::string& level){
    if(level!="ERROR" && level!="DEBUG")throw std::runtime_error("Unsupported RetroRun log level");
    patch(path,"retrorun_log_level",level);
}
void RetroRunDiagnostics::setFileLogging(const std::filesystem::path& path,bool enabled){patch(path,"retrorun_log_to_file",enabled?"true":"false");}
