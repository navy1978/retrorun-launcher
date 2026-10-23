#include "BackupRestore.h"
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
struct Entry{std::string path,hash,url;std::uint64_t bytes=0;bool directory=false;};
Entry copyFile(int input,int output,const std::string& name,std::uint64_t limit=maxFile){
 Hash hash;Entry entry;entry.path=name;std::array<char,65536> bytes{};
 while(true){const auto n=read(input,bytes.data(),bytes.size());if(n<0 && errno==EINTR)continue;if(n<0)fail("Cannot read backup file");if(!n)break;
  if(std::uint64_t(n)>limit-entry.bytes)fail("Backup file exceeds supported size");writeAll(output,bytes.data(),std::size_t(n));hash.add(bytes.data(),std::size_t(n));entry.bytes+=std::uint64_t(n);
 }
 if(fsync(output))fail("Cannot synchronize backup data");entry.hash=hash.finish();return entry;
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
}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args){
 const auto operation=argument(args,"--operation"),source=argument(args,"--manifest");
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
