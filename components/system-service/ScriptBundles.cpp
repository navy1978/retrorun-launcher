#include "ScriptBundles.h"
#include "SafeText.h"
#include <openssl/evp.h>
#include <filesystem>
#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
namespace script_bundles {
namespace {
namespace fs=std::filesystem;
struct Fd{int value=-1;explicit Fd(int n=-1):value(n){}~Fd(){if(value>=0)close(value);}Fd(const Fd&)=delete;Fd& operator=(const Fd&)=delete;};
[[noreturn]]void fail(const char* message){throw std::runtime_error(message);}
bool safe(const std::string& name){return !name.empty() && name.size()<=128 && name!="." && name!=".." && name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==std::string::npos && name.front()!='.';}
bool text(const std::string& value,std::size_t maximum){return service_text::validUtf8(value) && !value.empty() && value.find_first_not_of(' ')!=std::string::npos && value.size()<=maximum && std::none_of(value.begin(),value.end(),[](unsigned char c){return c<32 || c==127;});}
int directory(const fs::path& path){
 if(!path.is_absolute() || path.lexically_normal()==path.root_path())fail("Script storage unavailable");
 std::error_code error;const auto resolved=fs::canonical(path,error);if(error || resolved==resolved.root_path())fail("Script storage unavailable");
 int fd=open("/",O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(fd<0)fail("Script storage unavailable");
 for(const auto& part:resolved.relative_path()){int next=openat(fd,part.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(fd);if(next<0)fail("Script storage contains a symbolic link");fd=next;}return fd;
}
std::string readFile(int fd,std::size_t maximum){
 struct stat st{};if(fd<0 || fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<=0 || static_cast<std::uint64_t>(st.st_size)>maximum)fail("Invalid script manifest");
 std::string data;std::array<char,4096> bytes{};
 while(true){const auto n=read(fd,bytes.data(),bytes.size());if(n<0 && errno==EINTR)continue;if(n<0)fail("Cannot read script manifest");if(!n)break;if(data.size()+static_cast<std::size_t>(n)>maximum)fail("Script manifest too large");data.append(bytes.data(),n);}return data;
}
struct Bundle{std::string id,name,version,description,token,entry;};
int entryFile(int bundle,const std::string& entry){
 const fs::path path(entry);if(entry.empty() || entry.size()>256 || path.is_absolute() || path.lexically_normal().string()!=entry || entry.find('\\')!=std::string::npos)fail("Invalid script entry point");
 Fd parent(dup(bundle));if(parent.value<0)fail("Cannot open script bundle");
 for(const auto& part:path.parent_path()){if(!safe(part.string()))fail("Invalid script entry point");const int next=openat(parent.value,part.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(next<0)fail("Script entry point leaves its bundle");close(parent.value);parent.value=next;}
 if(!safe(path.filename().string()))fail("Invalid script entry point");
 const int fd=openat(parent.value,path.filename().c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat st{};
 if(fd<0)fail("Script entry point unavailable");
 if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<=0 || st.st_size>4*1024*1024){close(fd);fail("Script entry point must be a regular shell script");}
 char head[256];const auto bytes=pread(fd,head,sizeof(head),0);
 if(bytes<=0 || std::find(head,head+bytes,'\0')!=head+bytes){close(fd);fail("Script entry point must contain shell text");}return fd;
}
Bundle inspect(int directory,const std::string& id){
 if(!safe(id))fail("Invalid script bundle identifier");
 Fd manifest(openat(directory,"script.xml",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC));const auto data=readFile(manifest.value,8192);
 pugi::xml_document doc;if(!doc.load_buffer(data.data(),data.size()) || !doc.child("script") || doc.child("script").next_sibling())fail("Invalid script manifest");
 const auto node=doc.child("script");
 const std::string interpreter=node.attribute("interpreter").as_string("sh");if(interpreter!="sh")fail("Unsupported script interpreter; use POSIX sh");
 Bundle item{id,node.attribute("name").value(),node.attribute("version").value(),node.attribute("description").value(),{},node.attribute("entry").value()};
 if(!text(item.name,96) || !text(item.version,32) || item.description.size()>512 || (!item.description.empty() && !text(item.description,512)))fail("Script requires a valid name, version and entry point");
 Fd entry(entryFile(directory,item.entry));struct stat st{};if(fstat(entry.value,&st))fail("Cannot identify script entry point");
 std::string identity=data+"\n"+std::to_string(st.st_dev)+":"+std::to_string(st.st_ino)+":"+std::to_string(st.st_size)+":"+std::to_string(st.st_mtime)+":"+std::to_string(st.st_ctime);
#ifdef __APPLE__
 identity+=":"+std::to_string(st.st_mtimespec.tv_nsec)+":"+std::to_string(st.st_ctimespec.tv_nsec);
#else
 identity+=":"+std::to_string(st.st_mtim.tv_nsec)+":"+std::to_string(st.st_ctim.tv_nsec);
#endif
 unsigned char digest[32];unsigned length=0;if(!EVP_Digest(identity.data(),identity.size(),digest,&length,EVP_sha256(),nullptr) || length!=32)fail("Cannot identify script bundle");
 std::ostringstream token;for(auto byte:digest)token<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(byte);item.token=token.str();return item;
}
void run(pugi::xml_node result,int bundle,const Bundle& item){
 Fd executable(entryFile(bundle,item.entry));int descriptors[2];if(pipe(descriptors))fail("Cannot start script");
 Fd input(descriptors[0]),output(descriptors[1]);fcntl(input.value,F_SETFD,FD_CLOEXEC);fcntl(output.value,F_SETFD,FD_CLOEXEC);fcntl(input.value,F_SETFL,O_NONBLOCK);
#ifdef __linux__
 const auto descriptorPath="/proc/self/fd/"+std::to_string(executable.value);
#else
 const auto descriptorPath="/dev/fd/"+std::to_string(executable.value);
#endif
 const pid_t pid=fork();if(pid<0)fail("Cannot start script");
 if(pid==0){
  if(fchdir(bundle) || dup2(output.value,STDOUT_FILENO)<0 || dup2(output.value,STDERR_FILENO)<0)_exit(127);
  int null=open("/dev/null",O_RDONLY);if(null<0 || dup2(null,STDIN_FILENO)<0)_exit(127);close(null);
  close(input.value);close(output.value);
  // GAMES is intentionally noexec with non-executable file permissions.
  // The explicit, confirmed POSIX-shell runner reads this verified descriptor;
  // it does not weaken mount options or interpolate a shell command string.
  if(fcntl(executable.value,F_SETFD,0))_exit(127);
  char* argv[]={const_cast<char*>("/bin/sh"),const_cast<char*>(descriptorPath.c_str()),nullptr};execve("/bin/sh",argv,environ);_exit(127);
 }
 close(output.value);output.value=-1;int status=0;bool exited=false,eof=false,truncated=false;auto exitSeen=std::chrono::steady_clock::time_point{};
 std::string log;const auto deadline=std::chrono::steady_clock::now()+std::chrono::minutes(5);
 while(!exited || !eof){
  pollfd request{input.value,POLLIN|POLLHUP,0};if(eof)poll(nullptr,0,50);else poll(&request,1,50);
  char bytes[4096];for(int chunk=0;chunk<8 && !eof;++chunk){const auto n=read(input.value,bytes,sizeof(bytes));if(n==0){eof=true;break;}if(n<0){if(errno==EINTR)continue;if(errno!=EAGAIN && errno!=EWOULDBLOCK)eof=true;break;}
   const auto keep=std::min<std::size_t>(n,65536-log.size());log.append(bytes,keep);if(keep<static_cast<std::size_t>(n))truncated=true;
  }
  if(!exited){const auto waited=waitpid(pid,&status,WNOHANG);if(waited==pid){exited=true;exitSeen=std::chrono::steady_clock::now();}else if(waited<0 && errno!=EINTR){kill(pid,SIGKILL);waitpid(pid,&status,0);fail("Cannot wait for script");}}
  if(std::chrono::steady_clock::now()>=deadline || (exited && !eof && std::chrono::steady_clock::now()-exitSeen>std::chrono::milliseconds(250))){
   if(!exited){kill(pid,SIGKILL);while(waitpid(pid,&status,0)<0 && errno==EINTR){}}
   if(!exited)fail("Script timed out");truncated=true;break;
  }
 }
 // Output is data only; strip control bytes that cannot be represented in XML.
 log.erase(std::remove_if(log.begin(),log.end(),[](unsigned char c){return c<32 && c!='\n' && c!='\r' && c!='\t';}),log.end());
 log=service_text::printableUtf8(log);
 result.append_attribute("exit")=WIFEXITED(status)?WEXITSTATUS(status):-1;result.append_attribute("truncated")=truncated;
 result.append_child("output").text().set(log.c_str());
}
}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
 const auto get=[&](const char* name){const auto it=args.find(name);return it==args.end()?std::string{}:it->second;};
 const auto root=get("--root");Fd base(directory(root));const auto scripts=fs::path(root)/"scripts";result.append_attribute("directory")=scripts.c_str();
 Fd entries(openat(base.value,"scripts",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
 if(entries.value<0){if(get("--operation")=="scripts-list" && errno==ENOENT){
   if(mkdirat(base.value,"scripts",0755) && errno!=EEXIST)fail("Cannot create scripts folder");
   entries.value=openat(base.value,"scripts",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
   if(entries.value>=0)return;
  }fail("Scripts folder unavailable");}
 if(get("--operation")=="scripts-list"){
  unsigned examined=0,invalid=0;std::vector<Bundle> bundles;std::error_code error;
  // Iterator is anchored to the opened directory, not a second path lookup.
#ifdef __linux__
  const fs::path scan="/proc/self/fd/"+std::to_string(entries.value);
#else
  const fs::path scan=scripts;
#endif
  for(fs::directory_iterator it(scan,error),end;!error && it!=end;it.increment(error)){
   if(++examined>512){result.append_attribute("partial")=true;break;}
   const auto id=it->path().filename().string();if(!safe(id)){++invalid;continue;}
   Fd bundle(openat(entries.value,id.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(bundle.value<0){++invalid;continue;}
   try{bundles.push_back(inspect(bundle.value,id));}catch(...){++invalid;}
  }
  if(error)fail("Cannot read scripts folder");
  std::sort(bundles.begin(),bundles.end(),[](const Bundle& a,const Bundle& b){return a.name<b.name;});
  for(const auto& item:bundles){auto node=result.append_child("script");node.append_attribute("id")=item.id.c_str();node.append_attribute("name")=item.name.c_str();node.append_attribute("version")=item.version.c_str();node.append_attribute("description")=item.description.c_str();node.append_attribute("token")=item.token.c_str();}
  result.append_attribute("invalid")=invalid;return;
 }
 if(get("--operation")!="scripts-run")fail("Unsupported scripts operation");
 const auto id=get("--key");if(!safe(id))fail("Invalid script identifier");Fd bundle(openat(entries.value,id.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(bundle.value<0)fail("Script bundle unavailable");
 const auto item=inspect(bundle.value,id);if(item.token!=get("--value"))fail("Script changed; reopen Scripts and confirm again");
 run(result,bundle.value,item);
}
}
