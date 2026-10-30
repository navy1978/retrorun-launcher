#include "BackupRestore.h"
#include "RcloneProcess.h"
#include "BackupEvents.h"
#include "BackupLog.h"
#include "SafeText.h"
#include "../../src/model/BackupOptions.h"
#include <fstream>
#include <functional>
#include <openssl/rand.h>
#include <iostream>
#include <ctime>
#include "StorageWriteLock.h"
#include <curl/curl.h>
#include <openssl/evp.h>
#include <filesystem>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#include <array>
#include <algorithm>
#include <memory>
#include <vector>
#include <set>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
namespace backup_restore {
namespace {
namespace fs=std::filesystem;
constexpr std::uint64_t maxFile=8ULL*1024*1024*1024,maxTotal=64ULL*1024*1024*1024;
constexpr std::size_t maxEntries=4096,maxManifest=1024*1024;
struct Fd {
 int value=-1;explicit Fd(int fd=-1):value(fd){}~Fd(){if(value>=0)close(value);}
 Fd(const Fd&)=delete;Fd& operator=(const Fd&)=delete;
 Fd(Fd&& other)noexcept:value(other.value){other.value=-1;}
 Fd& operator=(Fd&& other)noexcept{if(this!=&other){if(value>=0)close(value);value=other.value;other.value=-1;}return *this;}
};
[[noreturn]] void fail(const char* message){throw std::runtime_error(message);}
std::string argument(const std::map<std::string,std::string>& args,const char* key,const std::string& fallback={}){const auto it=args.find(key);return it==args.end()?fallback:it->second;}
std::string safePath(const std::string& text,bool empty=false){
 if(text.empty()){if(empty)return {};fail("Select a file or folder");}
 const fs::path path(text);if(path.is_absolute() || text.size()>1024 || path.lexically_normal().string()!=text)fail("Invalid backup path");
 unsigned depth=0;
 for(const auto& part:path){const auto name=part.string();
  if(name.empty() || name=="." || name==".." || name.size()>255 || ++depth>32 ||
     name.rfind(".retrorun-",0)==0 || std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32 || c==127 || c=='\\';}))fail("Invalid backup path");
 }
 return text;
}
Fd folder(int base,const fs::path& relative,bool create=false){
 Fd result(dup(base));if(result.value<0)fail("Cannot open backup folder");
 for(const auto& part:relative){if(part.empty() || part==".")continue;
  if(part==".." || part=="/")fail("Invalid backup folder");
  if(create && mkdirat(result.value,part.c_str(),0700) && errno!=EEXIST)fail("Cannot create restore folder");
  Fd next(openat(result.value,part.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
  if(next.value<0)fail("Backup path contains an unavailable folder or symbolic link");std::swap(result.value,next.value);
 }
 return result;
}
Fd root(const std::string& text){
 const fs::path path(text);std::error_code error;const auto canonical=fs::canonical(path,error);
 if(!path.is_absolute() || error || canonical==canonical.root_path())fail("Select an available storage folder");
 Fd slash(open("/",O_RDONLY|O_DIRECTORY|O_CLOEXEC));return folder(slash.value,canonical.relative_path());
}
Fd regular(int base,const std::string& relative){
 const auto path=fs::path(safePath(relative));auto parent=folder(base,path.parent_path());
 Fd input(openat(parent.value,path.filename().c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC));struct stat info{};
 if(input.value<0 || fstat(input.value,&info) || !S_ISREG(info.st_mode) || info.st_size<0 || std::uint64_t(info.st_size)>maxFile)fail("Backup item is not a supported regular file");return input;
}
void writeAll(int fd,const char* bytes,std::size_t size){std::size_t used=0;while(used<size){const auto n=write(fd,bytes+used,size-used);if(n<0 && errno==EINTR)continue;if(n<=0)fail("Cannot write backup data; check free storage");used+=std::size_t(n);}}
std::string readText(int fd){std::string result;std::array<char,8192> bytes{};while(true){const auto n=read(fd,bytes.data(),bytes.size());if(n<0 && errno==EINTR)continue;if(n<0)fail("Cannot read backup manifest");if(!n)break;result.append(bytes.data(),std::size_t(n));if(result.size()>maxManifest)fail("Backup manifest is too large");}return result;}
struct Hash {
 std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> context{EVP_MD_CTX_new(),EVP_MD_CTX_free};
 Hash(){if(!context || EVP_DigestInit_ex(context.get(),EVP_sha256(),nullptr)!=1)fail("Cannot initialize backup validation");}
 void add(const void* bytes,std::size_t size){if(EVP_DigestUpdate(context.get(),bytes,size)!=1)fail("Cannot validate backup data");}
 std::string finish(){unsigned char bytes[32];unsigned length=0;if(EVP_DigestFinal_ex(context.get(),bytes,&length)!=1 || length!=32)fail("Cannot finish backup validation");std::ostringstream text;for(auto c:bytes)text<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c);return text.str();}
};
void checkFingerprint(const std::string& text,const std::string& expected){if(expected.empty())return;Hash hash;hash.add(text.data(),text.size());if(hash.finish()!=expected)fail("This backup changed. Open the backup list again.");}
struct Entry{std::string path,hash,url;std::uint64_t bytes=0;bool directory=false;};
Entry copyFile(int input,int output,const std::string& name,std::uint64_t limit=maxFile){
 Hash hash;Entry entry;entry.path=name;std::array<char,65536> bytes{};
 while(true){const auto n=read(input,bytes.data(),bytes.size());if(n<0 && errno==EINTR)continue;if(n<0)fail("Cannot read backup file");if(!n)break;
  if(std::uint64_t(n)>limit-entry.bytes)fail("Backup file exceeds supported size");if(output>=0)writeAll(output,bytes.data(),std::size_t(n));hash.add(bytes.data(),std::size_t(n));entry.bytes+=std::uint64_t(n);
 }
 if(output>=0 && fsync(output))fail("Cannot synchronize backup data");entry.hash=hash.finish();return entry;
}
void removeTree(int parent,const std::string& name,unsigned depth=0){
 if(depth>40)fail("Backup staging folder is too deep");
 Fd directory(openat(parent,name.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
 if(directory.value<0){if(errno==ENOENT)return;if(unlinkat(parent,name.c_str(),0))fail("Cannot clean interrupted backup");return;}
 DIR* raw=fdopendir(dup(directory.value));if(!raw)fail("Cannot clean backup staging");std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
 while(const auto* item=readdir(raw)){const std::string child=item->d_name;if(child=="." || child=="..")continue;removeTree(directory.value,child,depth+1);}
 if(unlinkat(parent,name.c_str(),AT_REMOVEDIR))fail("Cannot remove backup staging");
}
struct Stage {
 int parent;std::string name=".retrorun-backup-stage";Fd directory;
 explicit Stage(int root):parent(root){removeTree(parent,name);if(mkdirat(parent,name.c_str(),0700))fail("Cannot stage backup data");directory.value=openat(parent,name.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(directory.value<0)fail("Cannot open backup staging");}
 ~Stage(){try{removeTree(parent,name);}catch(...){}}
};
Fd lock(int){return Fd(storageWriteLock());}
bool https(const std::string& url){
 // Credentials in URLs are deliberately unsupported. No redirect can downgrade TLS.
 if(url.size()>4096 || url.rfind("https://",0)!=0 || url.find_first_of("\r\n\t")!=std::string::npos)return false;
 const auto slash=url.find('/',8);const auto authority=url.substr(8,slash==std::string::npos?std::string::npos:slash-8);
 return !authority.empty() && authority.find('@')==std::string::npos && url.find('#')==std::string::npos;
}
struct Transfer{int fd;std::uint64_t maximum,bytes=0;bool failed=false;};
std::size_t receive(char* bytes,std::size_t size,std::size_t count,void* raw){
 auto& transfer=*static_cast<Transfer*>(raw);if(size && count>(transfer.maximum-transfer.bytes)/size)return 0;const auto total=size*count;
 try{writeAll(transfer.fd,bytes,total);}catch(...){transfer.failed=true;return 0;}transfer.bytes+=total;return total;
}
void download(const std::string& url,int fd,std::uint64_t maximum){
 if(!https(url))fail("Remote backups require an HTTPS address without embedded credentials");
 std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)fail("Network service unavailable");Transfer transfer{fd,maximum};
 if(const char* authority=std::getenv("SSL_CERT_FILE"))if(*authority)curl_easy_setopt(curl.get(),CURLOPT_CAINFO,authority);
 curl_easy_setopt(curl.get(),CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(curl.get(),CURLOPT_SSL_VERIFYHOST,2L);
 curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,long(CURLPROTO_HTTPS));curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,0L);
 curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT,15L);curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,300L);curl_easy_setopt(curl.get(),CURLOPT_LOW_SPEED_LIMIT,1024L);curl_easy_setopt(curl.get(),CURLOPT_LOW_SPEED_TIME,30L);
 curl_easy_setopt(curl.get(),CURLOPT_NOSIGNAL,1L);curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&transfer);
 const auto status=curl_easy_perform(curl.get());long code=0;curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&code);
 if(status!=CURLE_OK || code!=200 || transfer.failed)fail("Backup download failed; check the connection and remote address");
 if(fsync(fd) || lseek(fd,0,SEEK_SET)<0)fail("Cannot synchronize downloaded backup");
}
std::vector<Entry> manifest(const std::string& text,bool remote){
 pugi::xml_document doc;if(!doc.load_buffer(text.data(),text.size()))fail("Invalid backup manifest");const auto root=doc.child("retroRunBackup");
 if(!root || std::string(root.attribute("version").value())!="1")fail("Unsupported backup manifest");std::vector<Entry> entries;std::set<std::string> paths,files;std::uint64_t total=0;
 for(auto file:root.children()){
  const auto tag=std::string(file.name());if((tag!="file" && tag!="directory") || entries.size()>=maxEntries)fail("Unsupported or oversized backup manifest");Entry entry;
  entry.path=safePath(file.attribute("path").value());
  if(!paths.insert(entry.path).second)fail("Duplicate backup path");
  if(tag=="directory"){entry.directory=true;entries.push_back(std::move(entry));continue;}
  files.insert(entry.path);entry.hash=file.attribute("sha256").value();entry.url=file.attribute("url").value();
  const std::string bytes=file.attribute("bytes").value();if(bytes.empty() || bytes.size()>12 || bytes.find_first_not_of("0123456789")!=std::string::npos)fail("Invalid backup file size");
  entry.bytes=std::stoull(bytes);if(entry.bytes>maxFile || entry.bytes>maxTotal-total || entry.hash.size()!=64 || entry.hash.find_first_not_of("0123456789abcdef")!=std::string::npos || (remote && !https(entry.url)))fail("Invalid backup file entry");
  total+=entry.bytes;entries.push_back(std::move(entry));
 }
 // Reject a file being used as another file's parent, before touching storage.
 for(const auto& path:paths){auto parent=fs::path(path).parent_path();while(!parent.empty()){if(files.count(parent.string()))fail("Conflicting backup paths");parent=parent.parent_path();}}
 return entries;
}
std::vector<Entry> loadManifest(const std::string& source,int temporary,std::string* fingerprint=nullptr){
 std::string text;
 if(https(source)){download(source,temporary,maxManifest);text=readText(temporary);}
 else{
 if(source.find("://")!=std::string::npos)fail("Remote backups require HTTPS");
 const fs::path path(source);auto base=root(path.parent_path());auto file=regular(base.value,path.filename());text=readText(file.value);
 }
 if(fingerprint){Hash hash;hash.add(text.data(),text.size());*fingerprint=hash.finish();}
 return manifest(text,https(source));
}
void exportTree(int source,int destination,const std::string& prefix,std::vector<Entry>& entries,unsigned depth,std::uint64_t& total){
 if(depth>32)fail("Backup folder is too deep");DIR* raw=fdopendir(dup(source));if(!raw)fail("Cannot read backup source");std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
 while(const auto* item=readdir(raw)){
  const std::string name=item->d_name;if(name=="." || name==".." || name.rfind(".retrorun-",0)==0)continue;
  const auto path=prefix.empty()?name:prefix+"/"+name;safePath(path);struct stat info{};if(fstatat(source,name.c_str(),&info,AT_SYMLINK_NOFOLLOW))fail("Backup source changed; retry");
  if(entries.size()>=maxEntries)fail("Backup exceeds supported limits");
  if(S_ISDIR(info.st_mode)){
   entries.push_back({path,{},{},0,true});
   if(mkdirat(destination,name.c_str(),0700))fail("Cannot create backup folder");auto from=folder(source,name),to=folder(destination,name);exportTree(from.value,to.value,path,entries,depth+1,total);
  }else if(S_ISREG(info.st_mode)){
   if(entries.size()>=maxEntries || info.st_size<0 || std::uint64_t(info.st_size)>maxFile || std::uint64_t(info.st_size)>maxTotal-total)fail("Backup exceeds supported limits");
   auto input=regular(source,name);Fd output(openat(destination,name.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));if(output.value<0)fail("Cannot create backup file");
   auto entry=copyFile(input.value,output.value,path);if(entry.bytes>maxTotal-total)fail("Backup exceeds supported limits");total+=entry.bytes;entries.push_back(std::move(entry));
  }else fail("Backup contains a symbolic link or unsupported file; select regular data only");
 }
}
std::vector<std::string> remotes(const std::string& config){
 const auto text=rcloneRun(config,{"listremotes"});std::istringstream lines(text);std::string line;std::vector<std::string> names;
 while(std::getline(lines,line)){
  if(!line.empty() && line.back()=='\r')line.pop_back();
  if(line.empty() || line.back()!=':')continue;line.pop_back();
  if(line.empty() || line.size()>128 || line.front()=='-' || line.front()=='.' ||
     !service_text::validUtf8(line) || line.find_first_of(":/\\\r\n")!=std::string::npos || std::any_of(line.begin(),line.end(),[](unsigned char c){return c<32 || c==127;}))continue;
  if(names.size()>=256)fail("Too many configured remotes");names.push_back(line);
 }
 return names;
}
std::string remotePath(const std::map<std::string,std::string>& args,const std::string& config){
 const auto name=argument(args,"--service");const auto names=remotes(config);
 if(std::find(names.begin(),names.end(),name)==names.end())fail("Select a configured rclone remote");
 const auto path=safePath(argument(args,"--path"),true);
 if(path.find(':')!=std::string::npos)fail("Invalid remote backup folder");
 return name+":"+path;
}
void verifyFile(int directory,const std::string& path,const Entry& entry){
 auto input=regular(directory,path);Hash hash;std::uint64_t size=0;std::array<char,65536> bytes{};
 while(true){const auto n=read(input.value,bytes.data(),bytes.size());if(n<0 && errno==EINTR)continue;
  if(n<0)fail("Cannot validate backup file");if(!n)break;
  if(std::uint64_t(n)>entry.bytes-size)fail("Backup validation failed; existing files were preserved");
  size+=std::uint64_t(n);hash.add(bytes.data(),std::size_t(n));
 }
 if(size!=entry.bytes || hash.finish()!=entry.hash)fail("Backup validation failed; existing files were preserved");
}
void progress(std::uint64_t done,std::uint64_t total){std::cout<<"RETRORUN_PROGRESS "<<done<<' '<<total<<'\n'<<std::flush;}
void remoteBackup(pugi::xml_node out,const std::map<std::string,std::string>& args){
 const auto operation=argument(args,"--operation"),config=argument(args,"--config");
 if(operation=="backup-remotes"){
  for(const auto& name:remotes(config))out.append_child("remote").append_attribute("name")=name.c_str();return;
 }
 const auto remote=remotePath(args,config);
 if(operation=="backup-upload"){
  const fs::path metaPath(argument(args,"--manifest"));auto local=root(metaPath.parent_path());
  auto meta=regular(local.value,metaPath.filename().string());const auto text=readText(meta.value);checkFingerprint(text,argument(args,"--key"));const auto entries=manifest(text,false);
  auto guard=lock(local.value);std::uint64_t total=0,done=0;
  for(const auto& entry:entries)if(!entry.directory){verifyFile(local.value,"files/"+entry.path,entry);total+=entry.bytes;}
  progress(0,total);
  for(const auto& entry:entries)if(!entry.directory){
   rcloneRun(config,{"copyto","--immutable","--checksum","--",(metaPath.parent_path()/"files"/entry.path).string(),remote+(remote.back()==':'?"":"/")+"files/"+entry.path},65536,0,done,total,entry.bytes);
   verifyFile(local.value,"files/"+entry.path,entry);
   done+=entry.bytes;progress(done,total);
  }
  // Publish the manifest last; interrupted transfers cannot advertise completion.
  rcloneRun(config,{"copyto","--immutable","--checksum","--",metaPath.string(),remote+(remote.back()==':'?"":"/")+"manifest.xml"});
  if(rcloneRun(config,{"cat","--count",std::to_string(maxManifest+1),"--",remote+(remote.back()==':'?"":"/")+"manifest.xml"},maxManifest)!=text)
   fail("Remote backup manifest differs; choose a new backup folder");
  backup_log::write("Backup upload completed",std::to_string(entries.size())+" entries, "+std::to_string(total)+" bytes");out.append_attribute("count")=unsigned(entries.size());return;
 }
 if(operation!="backup-fetch")fail("Unsupported remote backup operation");
 auto games=root(argument(args,"--target-root"));auto guard=lock(games.value);
 auto backups=folder(games.value,"backups",true);Stage stage(backups.value);
 const auto text=rcloneRun(config,{"cat","--count",std::to_string(maxManifest+1),"--",remote+(remote.back()==':'?"":"/")+"manifest.xml"},maxManifest);
 const auto entries=manifest(text,false);auto files=folder(stage.directory.value,"files",true);
 std::uint64_t total=0,done=0;for(const auto& entry:entries)if(!entry.directory)total+=entry.bytes;progress(0,total);
 const auto staging=fs::canonical(argument(args,"--target-root"))/"backups"/stage.name;
 for(const auto& entry:entries){
  if(entry.directory){auto directory=folder(files.value,entry.path,true);continue;}
  auto parent=folder(files.value,fs::path(entry.path).parent_path(),true);
  rcloneRun(config,{"copyto","--ignore-times","--",remote+(remote.back()==':'?"":"/")+"files/"+entry.path,(staging/"files"/entry.path).string()},65536,std::max<std::uint64_t>(entry.bytes+1,2*maxManifest),done,total,entry.bytes);
  verifyFile(files.value,entry.path,entry);done+=entry.bytes;progress(done,total);
 }
 Fd meta(openat(stage.directory.value,"manifest.xml",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
 if(meta.value<0)fail("Cannot save remote backup manifest");writeAll(meta.value,text.data(),text.size());if(fsync(meta.value))fail("Cannot synchronize backup manifest");
 backup_log::write("Backup download verified",std::to_string(entries.size())+" entries, "+std::to_string(total)+" bytes");
 const auto name="remote-"+std::to_string(std::time(nullptr))+"-"+std::to_string(getpid());
 if(mkdirat(backups.value,name.c_str(),0700))fail("Remote backup cache already exists");
 if(renameat(backups.value,stage.name.c_str(),backups.value,name.c_str())){unlinkat(backups.value,name.c_str(),AT_REMOVEDIR);fail("Cannot publish remote backup cache");}
 out.append_attribute("manifest")=(fs::canonical(argument(args,"--target-root"))/"backups"/name/"manifest.xml").c_str();
 out.append_attribute("count")=unsigned(entries.size());
}

bool stateName(const std::string& path){
 auto value=fs::path(path).filename().string();std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return std::tolower(c);});
 const auto at=value.find("rrstate");if(at!=std::string::npos && at && (value[at-1]=='.' || value[at-1]=='-'))return true;
 auto ending=value.find(".state");if(ending==std::string::npos)return false;ending+=6;
 return ending==value.size() || value[ending]=='.' || (value[ending]>='0' && value[ending]<='9');
}
void selectedTree(int source,int destination,const std::string& prefix,std::vector<Entry>& entries,std::uint64_t& total,
                  const std::function<bool(const std::string&)>& include,unsigned depth=0){
 if(depth>32)fail("Backup folder is too deep");DIR* raw=fdopendir(dup(source));if(!raw)fail("Cannot read backup source");
 std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
 while(const auto* item=readdir(raw)){
  const std::string name=item->d_name;if(name=="." || name==".." || name.rfind(".retrorun-",0)==0)continue;
  const auto path=prefix+"/"+name;safePath(path);struct stat st{};if(fstatat(source,name.c_str(),&st,AT_SYMLINK_NOFOLLOW))fail("Backup source changed; retry");
  if(S_ISDIR(st.st_mode)){
   if(entries.size()>=maxEntries)fail("Backup exceeds supported limits");entries.push_back({path,{},{},0,true});
   auto from=folder(source,name),to=folder(destination,name,true);selectedTree(from.value,to.value,path,entries,total,include,depth+1);
  }else if(S_ISREG(st.st_mode) && include(path)){
   if(entries.size()>=maxEntries || st.st_size<0 || std::uint64_t(st.st_size)>maxTotal-total)fail("Backup exceeds supported limits");
   auto input=regular(source,name);Fd output(openat(destination,name.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
   if(output.value<0)fail("Cannot create backup file");auto entry=copyFile(input.value,output.value,path);
   if(entry.bytes>maxTotal-total)fail("Backup exceeds supported limits");total+=entry.bytes;entries.push_back(std::move(entry));
  }else if(!S_ISREG(st.st_mode))fail("Backup contains a symbolic link or unsupported file");
 }
}
std::string bundleName(){unsigned char bytes[6];if(RAND_bytes(bytes,sizeof(bytes))!=1)fail("Cannot name backup");std::ostringstream text;
 text<<"backup-"<<std::time(nullptr)<<'-';for(auto b:bytes)text<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return text.str();}
void selectedBackup(pugi::xml_node out,const std::map<std::string,std::string>& args){
 const auto gamesPath=argument(args,"--root");auto games=root(gamesPath);auto guard=lock(games.value);
 auto backups=folder(games.value,"backups",true);Stage stage(backups.value);auto files=folder(stage.directory.value,"files",true);
 const auto settingsPath=fs::path(argument(args,"--preferences"));auto settings=root(settingsPath.string());
 std::set<std::string> selection;std::istringstream requested(argument(args,"--value"));std::string name;
 while(std::getline(requested,name,',')){
  if(std::none_of(backupCategories.begin(),backupCategories.end(),[&](const auto& c){return name==c.id;}))fail("Choose what to back up");selection.insert(name);
 }
 if(selection.empty())fail("Choose at least one backup category");
 std::vector<Entry> entries;std::uint64_t total=0;
 auto tree=[&](int base,const std::string& from,const std::string& to,const std::function<bool(const std::string&)>& filter){
  struct stat st{};if(fstatat(base,from.c_str(),&st,AT_SYMLINK_NOFOLLOW)){if(errno==ENOENT)return;fail("Cannot read selected backup data");}
  if(!S_ISDIR(st.st_mode))fail("Selected backup folder is unavailable");auto input=folder(base,from),output=folder(files.value,to,true);
  entries.push_back({to,{},{},0,true});selectedTree(input.value,output.value,to,entries,total,filter);
 };
 const auto all=[](const std::string&){return true;};
 backup_events::phase("creating","Creating backup...");
 for(const auto& category:selection){
  if(category=="saves")tree(games.value,"saves","saves",[](const auto& path){return !stateName(path);});
  else if(category=="states"){
   tree(games.value,"saves","states/saves",[](const auto& path){return stateName(path);});
   tree(games.value,"states","states/states",all);
  }else if(category=="screenshots" || category=="bios")tree(games.value,category,category,all);
  else{
   Fd source;std::vector<std::string> names;
   if(category=="launcher"){
    source.value=dup(settings.value);
    names={"launcher.xml","es_systems.cfg","favorites.xml","recent.xml","activity.xml","retrorun-profiles.xml","audio-volume.state","core-updates.xml","core-preferences.xml","runtime-profiles.xml","games.xml","library-preferences.xml"};
   }else{
    std::error_code error;const auto runtime=settingsPath.parent_path()/"retrorun";
    if(!fs::exists(runtime,error))continue;source=root(runtime.string());
    names={"retrorun.cfg"};
   }
   auto destination=folder(files.value,category,true);entries.push_back({category,{},{},0,true});
   for(const auto& file:names){
    struct stat st{};if(fstatat(source.value,file.c_str(),&st,AT_SYMLINK_NOFOLLOW)){if(errno==ENOENT)continue;fail("Cannot read selected settings");}
    auto input=regular(source.value,file);Fd output(openat(destination.value,file.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
    if(output.value<0)fail("Cannot copy selected settings");auto entry=copyFile(input.value,output.value,category+"/"+file);if(entry.bytes>maxTotal-total)fail("Backup exceeds supported limits");total+=entry.bytes;entries.push_back(std::move(entry));
   }
  }
 }
 if(entries.size()>maxEntries)fail("Backup exceeds supported limits");
 if(std::none_of(entries.begin(),entries.end(),[](const auto& e){return !e.directory;}))fail("There is no data in the selected categories yet.");
 pugi::xml_document doc;auto node=doc.append_child("retroRunBackup");node.append_attribute("version")="1";node.append_attribute("layout")="categories-v1";
 node.append_attribute("created")=static_cast<unsigned long long>(std::time(nullptr));
 std::ifstream model("/proc/device-tree/model",std::ios::binary);std::string device((std::istreambuf_iterator<char>(model)),{});
 device.erase(std::remove(device.begin(),device.end(),'\0'),device.end());if(device.rfind("Anbernic ",0)==0)device.erase(0,9);if(device.empty() || device.size()>80)device="RetroRun";
 node.append_attribute("device")=device.c_str();node.append_attribute("categories")=argument(args,"--value").c_str();
 for(const auto& entry:entries){auto child=node.append_child(entry.directory?"directory":"file");child.append_attribute("path")=entry.path.c_str();
  if(!entry.directory){child.append_attribute("bytes")=static_cast<unsigned long long>(entry.bytes);child.append_attribute("sha256")=entry.hash.c_str();}}
 std::ostringstream xml;doc.save(xml);const auto text=xml.str();if(text.size()>maxManifest)fail("Backup manifest is too large");
 Fd meta(openat(stage.directory.value,"manifest.xml",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));if(meta.value<0)fail("Cannot save backup");writeAll(meta.value,text.data(),text.size());if(fsync(meta.value))fail("Cannot synchronize backup");
 const auto destination=bundleName();if(mkdirat(backups.value,destination.c_str(),0700))fail("Cannot create backup destination");
 if(renameat(backups.value,stage.name.c_str(),backups.value,destination.c_str())){unlinkat(backups.value,destination.c_str(),AT_REMOVEDIR);fail("Cannot publish backup");}
 out.append_attribute("manifest")=(fs::canonical(gamesPath)/"backups"/destination/"manifest.xml").c_str();out.append_attribute("count")=unsigned(entries.size());out.append_attribute("bytes")=static_cast<unsigned long long>(total);
}
void describeBundle(pugi::xml_node out,const std::string& source,bool verify){
 const fs::path path(source);auto base=root(path.parent_path().string());auto meta=regular(base.value,path.filename().string());
 const auto text=readText(meta.value);Hash fingerprint;fingerprint.add(text.data(),text.size());out.append_attribute("manifestHash")=fingerprint.finish().c_str();const auto entries=manifest(text,false);pugi::xml_document doc;doc.load_buffer(text.data(),text.size());auto node=doc.child("retroRunBackup");
 std::uint64_t total=0;unsigned count=0;for(const auto& e:entries)if(!e.directory){total+=e.bytes;++count;}
 struct stat st{};fstat(meta.value,&st);auto timestamp=node.attribute("created").as_ullong();if(!timestamp || timestamp>253402300799ULL)timestamp=st.st_mtime>0?st.st_mtime:0;
 out.append_attribute("created")=static_cast<unsigned long long>(timestamp);out.append_attribute("device")=node.attribute("device").as_string("RetroRun");
 out.append_attribute("categories")=node.attribute("categories").value();out.append_attribute("managed")=std::string(node.attribute("layout").value())=="categories-v1";
 out.append_attribute("bytes")=static_cast<unsigned long long>(total);out.append_attribute("count")=count;
 if(!verify)return;
 unsigned missing=0,mismatch=0,checked=0;std::uint64_t done=0;backup_events::phase("verifying","Checking backup files...");progress(0,total);
 for(const auto& entry:entries){if(entry.directory)continue;
  try{auto fd=regular(base.value,"files/"+entry.path);struct stat info{};fstat(fd.value,&info);
   if(std::uint64_t(info.st_size)!=entry.bytes){++mismatch;backup_log::write("Backup verification: size mismatch",entry.path);}else{Hash hash;std::array<char,65536> data{};ssize_t n;
    while((n=read(fd.value,data.data(),data.size()))>0)hash.add(data.data(),std::size_t(n));
    if(n<0 || hash.finish()!=entry.hash){++mismatch;backup_log::write("Backup verification: checksum mismatch",entry.path);}else ++checked;}
  }catch(...){++missing;backup_log::write("Backup verification: file unavailable",entry.path);}
  done+=entry.bytes;progress(done,total);
 }
 backup_log::write("Backup verified",std::to_string(checked)+" valid, "+std::to_string(missing)+" unavailable, "+std::to_string(mismatch)+" mismatched");
 out.append_attribute("verified")=checked;out.append_attribute("missing")=missing;out.append_attribute("mismatched")=mismatch;out.append_attribute("valid")=missing==0 && mismatch==0;
}

struct RestoreRoot{std::string id,stage;Fd directory,staging;};
struct RestoreItem{std::string root,path,hash,originalHash;std::size_t slot=0;bool existed=false;};
std::string restoreTag(){unsigned char bytes[12];if(RAND_bytes(bytes,sizeof(bytes))!=1)fail("Cannot prepare restore");std::ostringstream s;for(auto b:bytes)s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return s.str();}
bool hexTag(const std::string& value,std::size_t size){return value.size()==size && value.find_first_not_of("0123456789abcdef")==std::string::npos;}
Fd journalFolder(const fs::path& settings,bool create){auto parent=root(settings.parent_path().string());return folder(parent.value,"retrorun-backup",create);}
Fd restoreRoot(int games,const fs::path& settings,const std::string& id,const std::string& recovered,bool create){
 if(id=="launcher")return root(settings.string());
 if(id=="runtime"){auto parent=root(settings.parent_path().string());return folder(parent.value,"retrorun",create);}
 if(id=="recovered"){
  if(recovered.rfind("recovered-",0)!=0 || recovered.size()!=34 || !hexTag(recovered.substr(10),24))fail("Invalid recovery transaction");
  return folder(games,fs::path("restored")/recovered,create);
 }
 if(id!="saves" && id!="states" && id!="screenshots" && id!="bios")fail("Invalid restore category");
 return folder(games,id,create);
}
void saveJournal(int base,const pugi::xml_document& doc){
 std::ostringstream text;doc.save(text);const auto data=text.str();if(data.size()>maxManifest)fail("Restore transaction is too large");
 Fd output(openat(base,"restore-journal.pending",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600));if(output.value<0)fail("Cannot save restore transaction");
 writeAll(output.value,data.data(),data.size());if(fsync(output.value) || renameat(base,"restore-journal.pending",base,"restore-journal.xml"))fail("Cannot save restore transaction");fsync(base);
}
std::string volumeId(int games,bool create){
 Fd input(openat(games,".retrorun-backup-volume",O_RDONLY|O_NOFOLLOW|O_CLOEXEC));
 if(input.value<0 && errno==ENOENT && create){
  const auto value=restoreTag();Fd out(openat(games,".retrorun-backup-volume",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
  if(out.value<0)fail("Cannot identify game storage");writeAll(out.value,value.data(),value.size());if(fsync(out.value))fail("Cannot identify game storage");fsync(games);return value;
 }
 if(input.value<0)fail("Insert the game card used for the interrupted restore.");
 const auto text=readText(input.value);if(!hexTag(text,24))fail("Game storage identity is unavailable");return text;
}
bool settingsFile(const std::string& rootId,const std::string& path){
 if(rootId=="runtime")return path=="retrorun.cfg";
 if(rootId!="launcher")return true;
 static const std::set<std::string> names{"launcher.xml","es_systems.cfg","favorites.xml","recent.xml","activity.xml","retrorun-profiles.xml","core-preferences.xml","runtime-profiles.xml","games.xml","library-preferences.xml","audio-volume.state","core-updates.xml"};return names.count(path)!=0;
}
std::vector<RestoreRoot> transactionRoots(int games,const fs::path& settings,pugi::xml_node node,bool create){
 std::vector<RestoreRoot> roots;std::set<std::string> seen;
 for(auto item:node.children("root")){
  const auto id=std::string(item.attribute("id").value()),stage=std::string(item.attribute("stage").value());
  if(!seen.insert(id).second || stage.rfind(".retrorun-restore-stage-",0)!=0 || !hexTag(stage.substr(std::string(".retrorun-restore-stage-").size()),24))fail("Invalid restore transaction");
  auto directory=restoreRoot(games,settings,id,node.attribute("recovered").value(),create);
  Fd staging(openat(directory.value,stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(staging.value<0 && errno!=ENOENT)fail("Cannot open restore recovery data");roots.push_back({id,stage,std::move(directory),std::move(staging)});
 }
 return roots;
}
RestoreRoot& findRoot(std::vector<RestoreRoot>& roots,const std::string& id){for(auto& root:roots)if(root.id==id)return root;fail("Invalid restore transaction");}
void cleanupRestore(std::vector<RestoreRoot>& roots,int journal){for(auto& r:roots)removeTree(r.directory.value,r.stage);unlinkat(journal,"restore-journal.xml",0);unlinkat(journal,"restore-journal.pending",0);fsync(journal);}
void cleanAbandonedStages(int games,const fs::path& settings){
 for(const auto* id:{"saves","states","screenshots","bios","launcher","runtime"}){
  try{auto destination=restoreRoot(games,settings,id,{},false);DIR* raw=fdopendir(dup(destination.value));if(!raw)continue;std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);unsigned count=0;
   while(const auto* item=readdir(raw)){if(++count>8192)break;const std::string name=item->d_name;
    if(name.rfind(".retrorun-restore-stage-",0)==0 && name.size()==48 && hexTag(name.substr(24),24))removeTree(destination.value,name);
   }
  }catch(const std::exception&){} // Unselected/missing roots remain untouched.
 }
}
void recoverRestore(int games,const fs::path& settings){
 std::error_code error;const auto journalPath=settings.parent_path()/"retrorun-backup/restore-journal.xml";
 if(!fs::exists(fs::symlink_status(journalPath,error))){cleanAbandonedStages(games,settings);return;}
 auto journal=journalFolder(settings,false);auto input=regular(journal.value,"restore-journal.xml");const auto data=readText(input.value);pugi::xml_document doc;
 if(!doc.load_buffer(data.data(),data.size()) || !doc.child("restore") || std::string(doc.child("restore").attribute("version").value())!="1")fail("Restore recovery information is damaged. Existing files were kept.");
 auto node=doc.child("restore");if(volumeId(games,false)!=node.attribute("volume").value())fail("Insert the game card used for the interrupted restore.");
 auto roots=transactionRoots(games,settings,node,false);
 if(std::string(node.attribute("phase").value())=="committed"){cleanupRestore(roots,journal.value);return;}
 backup_events::phase("recovering","Recovering the interrupted restore...");unsigned count=0;
 for(auto file:node.children("file")){
  if(++count>maxEntries)fail("Invalid restore recovery information");const auto relative=safePath(file.attribute("path").value());auto& target=findRoot(roots,file.attribute("root").value());
  if(!settingsFile(target.id,relative))fail("Invalid settings recovery entry");auto parent=folder(target.directory.value,fs::path(relative).parent_path(),true);
  const auto number=std::string(file.attribute("slot").value());if(number.empty() || number.size()>5 || number.find_first_not_of("0123456789")!=std::string::npos)fail("Invalid restore recovery entry");
  const auto destination=fs::path(relative).filename().string();
  if(file.attribute("existed").as_bool()){
   const auto originalName="old-"+number;struct stat saved{};
   if(target.staging.value>=0 && !fstatat(target.staging.value,originalName.c_str(),&saved,AT_SYMLINK_NOFOLLOW)){
    auto original=regular(target.staging.value,originalName);auto digest=copyFile(original.value,-1,relative);
    if(digest.hash!=file.attribute("originalHash").value())fail("Original recovery data is damaged. Existing files were kept.");
    if(renameat(target.staging.value,originalName.c_str(),parent.value,destination.c_str()))fail("Cannot recover previous files");fsync(parent.value);fsync(target.staging.value);
   }else{
    auto restored=regular(target.directory.value,relative);auto digest=copyFile(restored.value,-1,relative);
    if(digest.hash!=file.attribute("originalHash").value())fail("Original recovery data is unavailable. Restart with the same game card.");
   }
  }else{
   struct stat st{};if(fstatat(parent.value,destination.c_str(),&st,AT_SYMLINK_NOFOLLOW)){if(errno==ENOENT)continue;fail("Cannot inspect interrupted restore");}
   Entry expected;expected.bytes=file.attribute("bytes").as_ullong();expected.hash=file.attribute("hash").value();
   verifyFile(target.directory.value,relative,expected);
   if(unlinkat(parent.value,destination.c_str(),0))fail("Cannot recover previous files");fsync(parent.value);
  }
 }
 cleanupRestore(roots,journal.value);
}
void restoreManaged(pugi::xml_node out,const std::map<std::string,std::string>& args){
 auto games=root(argument(args,"--root"));auto guard=lock(games.value);const fs::path settings=argument(args,"--preferences");recoverRestore(games.value,settings);
 const fs::path manifestPath=argument(args,"--manifest");auto bundle=root(manifestPath.parent_path().string());auto meta=regular(bundle.value,manifestPath.filename().string());const auto text=readText(meta.value);checkFingerprint(text,argument(args,"--key"));auto entries=manifest(text,false);
 pugi::xml_document metadata;metadata.load_buffer(text.data(),text.size());const bool managed=std::string(metadata.child("retroRunBackup").attribute("layout").value())=="categories-v1";
 std::set<std::string> selected;std::istringstream requested(argument(args,"--path"));std::string category;
 while(std::getline(requested,category,','))if(!category.empty()){if(std::none_of(backupCategories.begin(),backupCategories.end(),[&](const auto& c){return category==c.id;}))fail("Invalid restore category");selected.insert(category);}
 if(selected.empty())for(const auto& c:backupCategories)selected.insert(c.id);
 pugi::xml_document journalDoc;auto node=journalDoc.append_child("restore");node.append_attribute("version")="1";node.append_attribute("phase")="staged";node.append_attribute("volume")=volumeId(games.value,true).c_str();
 const auto recovered="recovered-"+restoreTag();node.append_attribute("recovered")=recovered.c_str();
 std::vector<RestoreRoot> targets;std::vector<RestoreItem> records;std::set<std::string> destinations;auto journal=journalFolder(settings,true);
 bool recorded=false,complete=false;std::uint64_t bytes=0,done=0;
 auto targetFor=[&](const std::string& id)->RestoreRoot&{
  for(auto& r:targets)if(r.id==id)return r;auto directory=restoreRoot(games.value,settings,id,recovered,true);const auto stage=".retrorun-restore-stage-"+restoreTag();
  auto staging=folder(directory.value,stage,true);targets.push_back({id,stage,std::move(directory),std::move(staging)});auto item=node.append_child("root");item.append_attribute("id")=id.c_str();item.append_attribute("stage")=stage.c_str();return targets.back();
 };
 try{
  backup_events::phase("validating","Checking and preparing restore...");
  for(const auto& entry:entries)if(!entry.directory && (!managed || selected.count(fs::path(entry.path).begin()->string())))bytes+=entry.bytes;progress(0,bytes);
  for(const auto& entry:entries){
   std::string id,path;auto parts=fs::path(entry.path);auto it=parts.begin();const std::string first=it->string();
   if(managed){
    if(!selected.count(first))continue;++it;for(;it!=parts.end();++it){if(!path.empty())path+='/';path+=it->string();}
    if(first=="states"){
     const auto slash=path.find('/');if(slash==std::string::npos){if(entry.directory)continue;fail("Invalid state backup entry");}
     id=path.substr(0,slash);if(id!="saves" && id!="states")fail("Invalid state backup entry");path.erase(0,slash+1);
    }else if(first=="saves" || first=="screenshots" || first=="bios" || first=="runtime" || first=="launcher")id=first;
    else fail("Invalid backup category");
   }else{id="recovered";path=entry.path;}
   if(path.empty()){if(entry.directory)continue;fail("Invalid restore filename");}safePath(path);
   if(!settingsFile(id,path))fail("The backup contains an unsupported settings file.");
   auto& target=targetFor(id);
   if(entry.directory){auto dir=folder(target.directory.value,path,true);continue;}
   if(!destinations.insert(id+"/"+path).second)fail("The backup contains conflicting restore destinations.");
   auto parent=folder(target.directory.value,fs::path(path).parent_path(),true);const auto slot=records.size();const auto number=std::to_string(slot);
   auto source=regular(bundle.value,"files/"+entry.path);Fd pending(openat(target.staging.value,("new-"+number).c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
   if(pending.value<0)fail("Cannot prepare restored files. Check free storage.");auto copied=copyFile(source.value,pending.value,path,entry.bytes);
   if(copied.bytes!=entry.bytes || copied.hash!=entry.hash)fail("Backup validation failed; existing files were preserved");
   RestoreItem record{id,path,entry.hash,{},slot,false};struct stat st{};
   if(!fstatat(parent.value,fs::path(path).filename().c_str(),&st,AT_SYMLINK_NOFOLLOW)){
    auto original=regular(target.directory.value,path);Fd saved(openat(target.staging.value,("old-"+number).c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
    if(saved.value<0)fail("Cannot preserve existing files. Check free storage.");auto previous=copyFile(original.value,saved.value,path);record.existed=true;record.originalHash=previous.hash;
   }else if(errno!=ENOENT)fail("Cannot inspect restore destination");
   records.push_back(record);auto file=node.append_child("file");file.append_attribute("root")=id.c_str();file.append_attribute("path")=path.c_str();file.append_attribute("slot")=unsigned(slot);file.append_attribute("existed")=record.existed;file.append_attribute("originalHash")=record.originalHash.c_str();file.append_attribute("hash")=record.hash.c_str();file.append_attribute("bytes")=static_cast<unsigned long long>(entry.bytes);
   done+=entry.bytes;progress(done,bytes);
  }
  if(records.empty())fail("There are no files in the selected categories.");saveJournal(journal.value,journalDoc);recorded=true;
  backup_events::phase("commit","Finishing restore. Please wait...");node.attribute("phase")="committing";saveJournal(journal.value,journalDoc);
  for(const auto& record:records){auto& target=findRoot(targets,record.root);auto parent=folder(target.directory.value,fs::path(record.path).parent_path());const auto number=std::to_string(record.slot);
   if(renameat(target.staging.value,("new-"+number).c_str(),parent.value,fs::path(record.path).filename().c_str()))fail("Cannot finish restore");fsync(parent.value);
   if(const char* pauseAfter=std::getenv("RETRORUN_TEST_RESTORE_PAUSE_AFTER"))if(std::to_string(record.slot+1)==pauseAfter)raise(SIGSTOP);
   if(const char* failAfter=std::getenv("RETRORUN_TEST_RESTORE_FAIL_AFTER"))if(std::to_string(record.slot+1)==failAfter)throw std::runtime_error("Restore interrupted by test fixture");
  }
  node.attribute("phase")="committed";saveJournal(journal.value,journalDoc);complete=true;cleanupRestore(targets,journal.value);
  out.append_attribute("count")=unsigned(records.size());out.append_attribute("legacy")=!managed;
  out.append_attribute("restart")=managed && std::any_of(records.begin(),records.end(),[](const auto& r){return r.root=="launcher" || r.root=="runtime";});
 }catch(...){
  if(recorded && !complete){try{recoverRestore(games.value,settings);}catch(...){fail("Restore recovery is pending. Restart the console with the same game card.");}}
  else if(!recorded){for(auto& r:targets)try{removeTree(r.directory.value,r.stage);}catch(...){}}
  throw;
 }
}

}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args){
 const auto operation=argument(args,"--operation"),source=argument(args,"--manifest");
 if(operation=="backup-recover"){
  auto games=root(argument(args,"--root"));auto guard=lock(games.value);recoverRestore(games.value,argument(args,"--preferences"));return;
 }
 if(operation=="backup-restore-managed"){restoreManaged(out,args);return;}
 if(operation=="backup-create-selected"){selectedBackup(out,args);return;}
 if(operation=="backup-describe" || operation=="backup-verify"){describeBundle(out,source,operation=="backup-verify");const auto key=argument(args,"--key");if(!key.empty() && key!=out.attribute("manifestHash").value())fail("This backup changed. Open the backup list again.");return;}
 if(operation=="backup-delete-bundle"){
  auto parent=root(argument(args,"--root"));auto guard=lock(parent.value);const auto name=safePath(argument(args,"--path"));
  if(name.find('/')!=std::string::npos)fail("Invalid backup selection");auto meta=regular(parent.value,name+"/manifest.xml");
  const auto text=readText(meta.value);checkFingerprint(text,argument(args,"--key"));auto bundle=folder(parent.value,name);std::vector<Entry> entries;
  try{entries=manifest(text,false);}catch(const std::exception&){}
  std::set<std::string> directories;
  for(const auto& entry:entries){
   const auto path=fs::path("files")/entry.path;
   for(auto directory=entry.directory?path:path.parent_path();!directory.empty();directory=directory.parent_path())directories.insert(directory.string());
   if(entry.directory)continue;
   // Remove only listed payload, never unknown documents beside a bundle.
   try{auto location=folder(bundle.value,path.parent_path());struct stat st{};
    if(!fstatat(location.value,path.filename().c_str(),&st,AT_SYMLINK_NOFOLLOW)){
     if(!S_ISREG(st.st_mode))fail("The backup contains an unexpected file. Existing files were kept.");
     if(unlinkat(location.value,path.filename().c_str(),0))fail("Cannot delete backup files");
    }else if(errno!=ENOENT)fail("Cannot inspect backup files");
   }catch(const std::exception&){std::error_code e;if(fs::exists(fs::symlink_status(fs::path(argument(args,"--root"))/name/path,e)))throw;}
  }
  std::vector<std::string> ordered(directories.begin(),directories.end());std::sort(ordered.begin(),ordered.end(),[](const auto& a,const auto& b){return a.size()>b.size();});
  for(const auto& directory:ordered)try{auto location=folder(bundle.value,fs::path(directory).parent_path());unlinkat(location.value,fs::path(directory).filename().c_str(),AT_REMOVEDIR);}catch(const std::exception&){}
  if(unlinkat(bundle.value,"manifest.xml",0))fail("Cannot delete the backup entry");fsync(bundle.value);unlinkat(parent.value,name.c_str(),AT_REMOVEDIR);fsync(parent.value);return;
 }
 if(operation=="backup-remotes" || operation=="backup-upload" || operation=="backup-fetch"){remoteBackup(out,args);return;}
 if(operation=="backup-inspect"){
  // tmpfile is anonymous/unlinked; a cancelled lookup cannot leave an accepted manifest.
  std::unique_ptr<FILE,decltype(&fclose)> temp(tmpfile(),fclose);if(!temp)fail("Cannot stage backup manifest");std::string fingerprint;const auto entries=loadManifest(source,fileno(temp.get()),&fingerprint);out.append_attribute("manifestHash")=fingerprint.c_str();
  for(const auto& entry:entries){auto item=out.append_child("file");item.append_attribute("path")=entry.path.c_str();item.append_attribute("directory")=entry.directory;item.append_attribute("bytes")=static_cast<unsigned long long>(entry.bytes);}
  out.append_attribute("count")=unsigned(entries.size());return;
 }
 auto target=root(argument(args,"--target-root"));auto guard=lock(target.value);Stage stage(target.value);
 if(operation=="backup-export"){
  auto input=root(argument(args,"--root"));const auto selected=safePath(argument(args,"--path"),true),name=safePath(argument(args,"--destination"));if(fs::path(name).has_parent_path())fail("Backup name must be a single folder name");
  // A backup may be stored on the same SD/root. The staging directory is
  // reserved and skipped at EVERY depth by exportTree; the final bundle name
  // is absent until publication, so it cannot recursively copy itself.
  struct stat exists{};if(!fstatat(target.value,name.c_str(),&exists,AT_SYMLINK_NOFOLLOW) || errno!=ENOENT)fail("Backup destination already exists");
  if(mkdirat(stage.directory.value,"files",0700))fail("Cannot create backup data folder");auto files=folder(stage.directory.value,"files");auto selectedFolder=folder(input.value,selected);
  std::vector<Entry> entries;std::uint64_t total=0;exportTree(selectedFolder.value,files.value,"",entries,0,total);std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.path<b.path;});
  pugi::xml_document doc;auto manifest=doc.append_child("retroRunBackup");manifest.append_attribute("version")="1";
  for(const auto& entry:entries){auto item=manifest.append_child(entry.directory?"directory":"file");item.append_attribute("path")=entry.path.c_str();if(!entry.directory){item.append_attribute("bytes")=static_cast<unsigned long long>(entry.bytes);item.append_attribute("sha256")=entry.hash.c_str();}}
  std::ostringstream xml;doc.save(xml);const auto text=xml.str();if(text.size()>maxManifest)fail("Backup manifest is too large");
  Fd meta(openat(stage.directory.value,"manifest.xml",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));if(meta.value<0)fail("Cannot save backup manifest");writeAll(meta.value,text.data(),text.size());if(fsync(meta.value))fail("Cannot synchronize backup manifest");
  // Root lock also protects File Manager operations. Publish only a complete bundle.
  if(mkdirat(target.value,name.c_str(),0700))fail("Backup destination already exists");
  if(renameat(target.value,stage.name.c_str(),target.value,name.c_str())){unlinkat(target.value,name.c_str(),AT_REMOVEDIR);fail("Cannot publish backup");}out.append_attribute("count")=unsigned(entries.size());return;
 }
 if(operation!="backup-restore")fail("Unsupported backup operation");
 Fd meta(openat(stage.directory.value,"manifest.xml",O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));if(meta.value<0)fail("Cannot stage backup manifest");std::string fingerprint;auto entries=loadManifest(source,meta.value,&fingerprint);
 const auto expectedManifest=argument(args,"--key");if(!expectedManifest.empty() && expectedManifest!=fingerprint)fail("Backup manifest changed; inspect it again before restoring");
 const auto selection=safePath(argument(args,"--path"),true);entries.erase(std::remove_if(entries.begin(),entries.end(),[&](const auto& entry){return !selection.empty() && entry.path!=selection && entry.path.rfind(selection+"/",0)!=0;}),entries.end());
 if(entries.empty())fail("No files selected for restore");const bool overwrite=argument(args,"--overwrite")=="true";
 std::unique_ptr<Fd> local;if(!https(source))local=std::make_unique<Fd>(root(fs::path(source).parent_path().string()));
 for(std::size_t i=0;i<entries.size();++i){
  auto& entry=entries[i];if(entry.directory)continue;const auto path=fs::path(entry.path);auto parent=folder(target.value,path.parent_path(),true);struct stat info{};
  if(!fstatat(parent.value,path.filename().c_str(),&info,AT_SYMLINK_NOFOLLOW)){if(!overwrite)fail("Existing files require explicit overwrite confirmation");if(!S_ISREG(info.st_mode))fail("Restore destination is not a regular file");}else if(errno!=ENOENT)fail("Cannot inspect restore destination");
  const auto staged="file-"+std::to_string(i);Fd output(openat(stage.directory.value,staged.c_str(),O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));if(output.value<0)fail("Cannot stage restore file");Entry actual;
  if(local){auto input=regular(local->value,"files/"+entry.path);actual=copyFile(input.value,output.value,entry.path,entry.bytes);}
  else{download(entry.url,output.value,entry.bytes);Hash hash;std::array<char,65536> bytes{};ssize_t n;while((n=read(output.value,bytes.data(),bytes.size()))>0){hash.add(bytes.data(),std::size_t(n));actual.bytes+=std::uint64_t(n);}if(n<0)fail("Cannot validate downloaded file");actual.hash=hash.finish();}
  if(actual.bytes!=entry.bytes || actual.hash!=entry.hash)fail("Backup validation failed; existing files were preserved");
 }
 // All selected files are validated first. Replacement is atomic per file, not
 // a whole-tree transaction; interruption may leave a subset already restored.
 for(const auto& entry:entries)if(entry.directory){auto directory=folder(target.value,entry.path,true);}
 for(std::size_t i=0;i<entries.size();++i){if(entries[i].directory)continue;const fs::path path(entries[i].path);auto parent=folder(target.value,path.parent_path());struct stat info{};
  if(!fstatat(parent.value,path.filename().c_str(),&info,AT_SYMLINK_NOFOLLOW)){if(!overwrite || !S_ISREG(info.st_mode))fail("Restore destination changed; retry");}else if(errno!=ENOENT)fail("Cannot inspect restore destination");
  const auto staged="file-"+std::to_string(i);
  if(!overwrite){
#ifdef __linux__
   if(syscall(SYS_renameat2,stage.directory.value,staged.c_str(),parent.value,path.filename().c_str(),1)==0)continue;
   if(errno!=ENOSYS && errno!=EINVAL && errno!=EOPNOTSUPP)fail("Restore destination changed; existing file preserved");
#endif
   // exFAT fallback: reserve a new name exclusively under the same writer lock.
   Fd reservation(openat(parent.value,path.filename().c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
   if(reservation.value<0)fail("Restore destination already exists");
   if(renameat(stage.directory.value,staged.c_str(),parent.value,path.filename().c_str())){unlinkat(parent.value,path.filename().c_str(),0);fail("Cannot publish restored file");}
  }else if(renameat(stage.directory.value,staged.c_str(),parent.value,path.filename().c_str()))fail("Cannot publish restored file");
 }
 out.append_attribute("count")=unsigned(entries.size());
}
}
