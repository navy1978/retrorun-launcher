#include "TestDownload.h"
#include "../StorageWriteLock.h"
#include "../BackupEvents.h"
#include <archive.h>
#include <archive_entry.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <array>
#include <fstream>
#include <memory>
namespace emulator_tests {
namespace fs=std::filesystem;
namespace {
struct Fd{int fd;~Fd(){if(fd>=0)close(fd);}};
void writeAll(int fd,const char* data,std::size_t bytes){while(bytes){auto n=write(fd,data,bytes);if(n<0 && errno==EINTR)continue;if(n<=0)throw std::runtime_error("Cannot save test; check available storage");data+=n;bytes-=n;}}
void regularDirectory(const fs::path& p){for(auto current=p;!current.empty() && current!=current.root_path();current=current.parent_path()){std::error_code ec;auto s=fs::symlink_status(current,ec);if(fs::is_symlink(s))throw std::runtime_error("Test directory must not contain symbolic links");}fs::create_directories(p);}
}
void download(const Entry& e,const fs::path& directory,https_stream::Progress progress,Transfer transfer){
 if(!e.available())throw std::runtime_error(e.reason);
 Fd lock{storageWriteLock()};regularDirectory(directory);const auto final=directory/e.file;
 if(verified(final,e.payloadSha256))return;
 const auto part=directory/(e.file+".part"),payload=directory/(e.file+".payload.part");
 struct Cleanup{fs::path a,b;~Cleanup(){std::error_code ec;fs::remove(a,ec);fs::remove(b,ec);}}cleanup{part,payload};
 for(int attempt=0;attempt<2;++attempt){
  Fd out{open(part.c_str(),O_CREAT|O_TRUNC|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600)};if(out.fd<0)throw std::runtime_error("Cannot create test download");std::uint64_t received=0;
  try{transfer(e.url,[&](const char* data,std::size_t n){if(n>e.maxBytes-received)throw std::runtime_error("Test package exceeds its catalog size limit");writeAll(out.fd,data,n);received+=n;},180,progress);if(fsync(out.fd))throw std::runtime_error("Cannot save test download");break;}
  catch(const std::exception& error){if(attempt || std::string(error.what())=="Download cancelled")throw;}
 }
 backup_events::phase("verify","Verifying SHA256...");
 if(!verified(part,e.sha256))throw std::runtime_error("Download checksum mismatch; test was not installed");
 auto ready=part;
 if(e.archive=="zip"){
  Fd input{open(part.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC)},out{open(payload.c_str(),O_CREAT|O_TRUNC|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600)};
  if(input.fd<0 || out.fd<0)throw std::runtime_error("Cannot unpack test");
  std::unique_ptr<archive,decltype(&archive_read_free)> a(archive_read_new(),archive_read_free);if(!a)throw std::runtime_error("Cannot unpack test");archive_read_support_format_zip(a.get());archive_read_support_filter_none(a.get());
  if(archive_read_open_fd(a.get(),input.fd,32768)!=ARCHIVE_OK)throw std::runtime_error("Invalid test archive");
  archive_entry* item=nullptr;bool found=false;unsigned entries=0;
  while(archive_read_next_header(a.get(),&item)==ARCHIVE_OK){if(++entries>10000)throw std::runtime_error("Test archive has too many entries");const char* name=archive_entry_pathname(item);if(!name || e.member!=name){archive_read_data_skip(a.get());continue;}
   if(found || archive_entry_filetype(item)!=AE_IFREG || archive_entry_symlink(item) || archive_entry_hardlink(item) || archive_entry_is_encrypted(item))throw std::runtime_error("Unsafe test archive member");
   found=true;std::array<char,32768> b{};std::uint64_t count=0;
   for(;;){auto n=archive_read_data(a.get(),b.data(),b.size());if(n<0)throw std::runtime_error("Corrupt test archive");if(!n)break;if(static_cast<std::uint64_t>(n)>e.maxBytes-count)throw std::runtime_error("Unpacked test exceeds size limit");count+=n;writeAll(out.fd,b.data(),n);}
  }if(!found || fsync(out.fd))throw std::runtime_error("Test missing from archive");ready=payload;
 }
 if(!verified(ready,e.payloadSha256))throw std::runtime_error("Test checksum mismatch; test was not installed");
 // Preserve the redistribution notice alongside every extracted ROM. Never
 // publish a ROM before its license notice has been written successfully.
 const auto license=directory/"LICENSE.txt";Fd notice{open(license.c_str(),O_CREAT|O_TRUNC|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600)};if(notice.fd<0)throw std::runtime_error("Cannot save test license");writeAll(notice.fd,e.notice.data(),e.notice.size());if(fsync(notice.fd))throw std::runtime_error("Cannot save test license");
 if(rename(ready.c_str(),final.c_str()))throw std::runtime_error("Cannot publish verified test");
 Fd parent{open(directory.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC)};if(parent.fd>=0)fsync(parent.fd);
}
}
