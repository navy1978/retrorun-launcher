#include "BackupLog.h"
#include <filesystem>
#include <regex>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
namespace backup_log {
namespace {std::filesystem::path destination;}
void configure(const std::string& config){
 const auto path=std::filesystem::path(config);if(path.is_absolute())destination=path.parent_path().parent_path().parent_path()/"logs/backup.log";
}
std::string redact(const std::string& text){
 std::string value=text.substr(0,2048);
 value=std::regex_replace(value,std::regex("[a-zA-Z][a-zA-Z0-9+.-]*://[^ \\t\\r\\n\"<>]*"),"[address omitted]");
 value=std::regex_replace(value,std::regex("(token|password|secret|authorization|access_token|refresh_token)[^\\r\\n]*",std::regex::icase),"[private details omitted]");
 value=std::regex_replace(value,std::regex("(code|state)[ \t]*[:=][^\\r\\n]*",std::regex::icase),"[private details omitted]");
 for(char& c:value)if(static_cast<unsigned char>(c)<32)c=' ';
 return value;
}
void write(const std::string& event,const std::string& detail){
 if(destination.empty())return;
 try{
  std::error_code error;std::filesystem::create_directories(destination.parent_path(),error);if(error)return;
  struct stat info{};if(!lstat(destination.c_str(),&info) && (!S_ISREG(info.st_mode) || info.st_uid!=geteuid()))return;
  if(!lstat(destination.c_str(),&info) && info.st_size>1024*1024){auto old=destination.string()+".1";if(rename(destination.c_str(),old.c_str()))return;}
  const int fd=open(destination.c_str(),O_WRONLY|O_APPEND|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)return;
  fchmod(fd,0600);
  char time[32];auto now=std::time(nullptr);std::tm tm{};localtime_r(&now,&tm);std::strftime(time,sizeof(time),"%Y-%m-%d %H:%M:%S",&tm);
  const auto line=std::string(time)+" "+redact(event)+" "+redact(detail)+"\n";
  const auto ignored=::write(fd,line.data(),line.size());(void)ignored;close(fd);
 }catch(...){}
}
}
