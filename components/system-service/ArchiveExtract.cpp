#include "ArchiveExtract.h"
#include "NewEntry.h"
#include "SafeText.h"
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <vector>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/statvfs.h>
#ifdef __linux__
#include <sys/resource.h>
#endif
#include <unistd.h>
namespace file_operations {namespace {
constexpr const char* marker=".retrorun-extraction-owner";
constexpr const char* signature="RetroRun extraction staging v1\n";
volatile std::sig_atomic_t cancelled=0;
void stop(int){cancelled=1;}
[[noreturn]] void fail(const char* message){throw std::runtime_error(message);}
struct Fd {int value;explicit Fd(int fd=-1):value(fd){}~Fd(){if(value>=0)close(value);}Fd(const Fd&)=delete;Fd& operator=(const Fd&)=delete;};
// Cleanup never follows links or mount points, including after cancellation.
void removeTree(int parent,const std::string& name,dev_t device,unsigned depth=0){
 struct stat info{};if(fstatat(parent,name.c_str(),&info,AT_SYMLINK_NOFOLLOW) || info.st_dev!=device)return;
 if(!S_ISDIR(info.st_mode)){unlinkat(parent,name.c_str(),0);return;}if(depth>34)return;
 Fd dir(openat(parent,name.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(dir.value<0)return;
 if(auto* raw=fdopendir(dup(dir.value))){std::unique_ptr<DIR,int(*)(DIR*)> it(raw,closedir);while(auto* e=readdir(raw)){const std::string child=e->d_name;if(child!="." && child!="..")removeTree(dir.value,child,device,depth+1);}}
 unlinkat(parent,name.c_str(),AT_REMOVEDIR);
}
void cleanInterrupted(int parent,dev_t device){
 auto* raw=fdopendir(openat(parent,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(!raw)fail("Cannot inspect extraction folder");std::unique_ptr<DIR,int(*)(DIR*)> it(raw,closedir);unsigned seen=0;
 while(auto* e=readdir(raw)){
  if(++seen>100000)break;const std::string name=e->d_name;if(name.rfind(".retrorun-extract-",0))continue;
  Fd dir(openat(parent,name.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(dir.value<0)continue;
  Fd stamp(openat(dir.value,marker,O_RDONLY|O_NOFOLLOW|O_CLOEXEC));char buffer[64]{};const auto count=stamp.value<0?-1:read(stamp.value,buffer,sizeof(buffer));
  if(count==static_cast<ssize_t>(std::strlen(signature)) && std::memcmp(buffer,signature,count)==0)removeTree(parent,name,device);
 }
}
std::vector<std::string> path(const char* raw){
 if(!raw)fail("Archive contains an invalid filename");const std::string name=raw;
 if(name.empty() || name.size()>1024 || name.front()=='/' || name.find('\\')!=std::string::npos || name.find(':')!=std::string::npos || !service_text::validUtf8(name))fail("Archive contains an unsafe path");
 std::vector<std::string> result;for(const auto& component:std::filesystem::path(name)){
  const auto part=component.string();if(part.empty() || part==".")continue;
  if(part==".." || part.size()>255 || part==marker || std::any_of(part.begin(),part.end(),[](unsigned char c){return c<32 || c==127;}))fail("Archive contains an unsafe path");result.push_back(part);
 }
 if(result.empty() || result.size()>32)fail("Archive nesting is too deep");return result;
}
Fd directory(int base,const std::vector<std::string>& parts,std::size_t count){
 int current=dup(base);if(current<0)fail("Cannot open extraction folder");
 for(std::size_t i=0;i<count;++i){if(mkdirat(current,parts[i].c_str(),0755) && errno!=EEXIST){close(current);fail("Cannot create archive folder");}const int next=openat(current,parts[i].c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(current);if(next<0)fail("Archive path is not a directory");current=next;}
 return Fd(current);
}
}
ExtractionResult extractArchive(int source,int parent,const std::string& destination){
#ifdef __linux__
 // Per on-demand worker only. A malicious 7z dictionary cannot consume the
 // device's entire RAM. Large-dictionary archives fail instead of exhausting it.
 struct rlimit limit{};if(!getrlimit(RLIMIT_AS,&limit)){limit.rlim_cur=std::min<rlim_t>(limit.rlim_cur,256ULL*1024*1024);setrlimit(RLIMIT_AS,&limit);}
#endif
 cancelled=0;const auto old=std::signal(SIGTERM,stop);struct Signal{decltype(old) previous;~Signal(){std::signal(SIGTERM,previous);}} restore{old};
 struct stat before{},parentInfo{},existing{};if(fstat(source,&before) || !S_ISREG(before.st_mode) || fstat(parent,&parentInfo))fail("Archive is unavailable");
 if(!fstatat(parent,destination.c_str(),&existing,AT_SYMLINK_NOFOLLOW) || errno!=ENOENT)fail("Destination already exists");
 cleanInterrupted(parent,parentInfo.st_dev);
 std::string temporary;for(unsigned i=0;i<100;++i){temporary=".retrorun-extract-"+std::to_string(getpid())+"-"+std::to_string(i);if(!mkdirat(parent,temporary.c_str(),0700))break;if(errno!=EEXIST)fail("Cannot create extraction folder");temporary.clear();}
 if(temporary.empty())fail("Cannot create extraction folder");
 struct Cleanup{int parent;std::string name;dev_t device;~Cleanup(){removeTree(parent,name,device);}} cleanup{parent,temporary,parentInfo.st_dev};
 Fd stage(openat(parent,temporary.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));if(stage.value<0)fail("Cannot open extraction folder");
 {Fd stamp(openat(stage.value,marker,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600));if(stamp.value<0 || write(stamp.value,signature,std::strlen(signature))!=static_cast<ssize_t>(std::strlen(signature)))fail("Cannot initialize extraction folder");}
 struct statvfs disk{};if(fstatvfs(stage.value,&disk))fail("Cannot check free storage");const auto free=std::uint64_t(disk.f_bavail)*disk.f_frsize;
 if(free<=8*1024*1024)fail("Not enough free storage to extract archive");const auto maximum=std::min<std::uint64_t>(64ULL*1024*1024*1024,free-8*1024*1024);
 using Reader=std::unique_ptr<archive,decltype(&archive_read_free)>;Reader reader(archive_read_new(),archive_read_free);if(!reader)fail("Cannot initialize archive reader");
 archive_read_support_filter_none(reader.get());archive_read_support_format_zip(reader.get());archive_read_support_format_7zip(reader.get());archive_read_support_format_rar(reader.get());archive_read_support_format_rar5(reader.get());
 if(archive_read_open_fd(reader.get(),source,65536)!=ARCHIVE_OK)fail("Unsupported, damaged or encrypted archive");
 ExtractionResult result;archive_entry* entry=nullptr;std::uint64_t declared=0;std::array<char,65536> buffer{};auto progress=std::chrono::steady_clock::now();int status;
 while((status=archive_read_next_header(reader.get(),&entry))==ARCHIVE_OK){
  if(cancelled)fail("Extraction cancelled");if(++result.entries>100000)fail("Archive contains too many entries");
  if(archive_entry_symlink(entry) || archive_entry_hardlink(entry))fail("Archive links are not supported");
  if(archive_entry_is_encrypted(entry)>0)fail("Encrypted archives are not supported");
  const auto type=archive_entry_filetype(entry);// Some valid RAR entries omit Unix mode/type. Materialize those only as
  // ordinary non-executable files; links were rejected independently above.
  if(type!=0 && type!=AE_IFREG && type!=AE_IFDIR)fail("Archive contains an unsupported file type");
  const char* filename=archive_entry_pathname_utf8(entry);if(!filename)filename=archive_entry_pathname(entry);const auto parts=path(filename);
  if(type==AE_IFDIR){auto folder=directory(stage.value,parts,parts.size());continue;}
  const auto size=archive_entry_size(entry);if(size<0 || static_cast<std::uint64_t>(size)>maximum-declared)fail("Archive exceeds available storage or extraction limit");declared+=size;
  auto folder=directory(stage.value,parts,parts.size()-1);Fd file(openat(folder.value,parts.back().c_str(),O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0644));if(file.value<0)fail("Archive contains duplicate or invalid filenames");
  std::uint64_t written=0;for(;;){if(cancelled)fail("Extraction cancelled");const auto count=archive_read_data(reader.get(),buffer.data(),buffer.size());if(count==0)break;if(count<0)fail("Archive is damaged, encrypted or requires too much memory");if(std::uint64_t(count)>maximum-result.bytes || std::uint64_t(count)>static_cast<std::uint64_t>(size)-written)fail("Archive exceeds its declared size or available storage");
   ssize_t offset=0;while(offset<count){const auto n=write(file.value,buffer.data()+offset,count-offset);if(n<0 && errno==EINTR)continue;if(n<=0)fail("Cannot write extracted file");offset+=n;}written+=count;result.bytes+=count;
   const auto now=std::chrono::steady_clock::now();if(now-progress>=std::chrono::milliseconds(250)){std::printf("RETRORUN_PROGRESS %llu 0\n",static_cast<unsigned long long>(result.bytes));std::fflush(stdout);progress=now;}
  }
  if(written!=static_cast<std::uint64_t>(size) || fsync(file.value))fail("Extracted file is incomplete");
 }
 if(status!=ARCHIVE_EOF || cancelled || !result.entries)fail(cancelled?"Extraction cancelled":"Archive is damaged or unsupported");
 struct stat after{};if(fstat(source,&after) || before.st_size!=after.st_size || before.st_mtime!=after.st_mtime)fail("Archive changed during extraction");
 if(archive_read_close(reader.get())!=ARCHIVE_OK)fail("Cannot finish reading archive");
 if(publishNewEntry(parent,temporary.c_str(),parent,destination.c_str()))fail("Cannot publish extracted folder without replacing existing data");
 // Keep the staging marker until after publication: killed workers can always
 // recognize/reclaim their incomplete private folder on the next extraction.
 unlinkat(stage.value,marker,0);fsync(stage.value);fsync(parent);
 std::printf("RETRORUN_PROGRESS %llu %llu\n",static_cast<unsigned long long>(result.bytes),static_cast<unsigned long long>(result.bytes));std::fflush(stdout);return result;
}
}
