#include "StorageTools.h"
#include <algorithm>
#include <chrono>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

namespace fs=std::filesystem;
namespace {
bool within(const fs::path& root,const fs::path& path){const auto relative=path.lexically_relative(root);return !relative.empty() && *relative.begin()!="..";}
}
std::vector<StorageEntry> discoverStorageRoots(const std::vector<StorageEntry>& candidates){
    std::vector<StorageEntry> roots;
    for(const auto& candidate:candidates){
        std::error_code error;const auto path=fs::canonical(candidate.path,error);
        if(error || !fs::is_directory(path,error) || error)continue;
        if(std::none_of(roots.begin(),roots.end(),[&](const StorageEntry& item){return item.path==path;}))
            roots.push_back({path,candidate.name,true});
    }
    if(roots.size()>1){
        const auto common=roots.front().path.parent_path();
        if(common!=common.root_path() && std::all_of(roots.begin(),roots.end(),[&](const auto& item){return item.path.parent_path()==common;}))
            roots.insert(roots.begin(),{common,"",true});
    }
    return roots;
}
StorageListing listStorageDirectory(const fs::path& root,const fs::path& directory){
    StorageListing result;std::error_code error;
    const auto base=fs::canonical(root,error);if(error){result.error="Folder is unavailable";return result;}
    const auto path=fs::canonical(directory,error);
    if(error || !within(base,path)){result.error="Folder is unavailable";return result;}
    fs::directory_iterator it(path,error),end;
    if(error){result.error="Folder is unavailable";return result;}
    std::size_t examined=0;
    while(it!=end){
        if(++examined>4096 || result.entries.size()>=512){result.partial=true;break;}
        const auto status=it->symlink_status(error);
        if(!error && !fs::is_symlink(status) && (fs::is_directory(status) || fs::is_regular_file(status)))
            result.entries.push_back({it->path(),it->path().filename().string(),fs::is_directory(status)});
        error.clear();it.increment(error);if(error){result.partial=true;break;}
    }
    std::sort(result.entries.begin(),result.entries.end(),[](const StorageEntry& a,const StorageEntry& b){
        if(a.directory!=b.directory)return a.directory;return a.name<b.name;
    });
    return result;
}
void MacMetadataCleanup::begin(std::vector<fs::path> roots){
    cancel();root_=visited_=removed_=skipped_=0;partial_=false;
    for(const auto& value:roots){std::error_code error;const auto path=fs::canonical(value,error);
        if(!error && path!=path.root_path() && fs::is_directory(path,error) && !error)roots_.push_back(path);
    }
    std::sort(roots_.begin(),roots_.end());
    std::vector<fs::path> unique;
    for(auto& path:roots_)if(unique.empty() || !within(unique.back(),path))unique.push_back(std::move(path));
    roots_=std::move(unique);running_=!roots_.empty();
}
bool MacMetadataCleanup::removeMetadata(const fs::path& file){
    // Verify the format, not just the filename. A legitimate user file named
    // ._something is preserved. Never recursively remove directories.
    const auto name=file.filename().string();
    if(name!=".DS_Store" && (name.size()<=2 || name.compare(0,2,"._")!=0))return false;
    const int directory=open(file.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(directory<0){++skipped_;return false;}
    const int fd=openat(directory,name.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    struct stat info{},current{};unsigned char header[8]{};
    const bool regular=fd>=0 && fstat(fd,&info)==0 && S_ISREG(info.st_mode);
    const auto bytes=regular?read(fd,header,sizeof(header)):-1;
    const bool apple=bytes>=4 && header[0]==0 && header[1]==5 && header[2]==0x16 && header[3]==7;
    const bool store=bytes==8 && header[0]==0 && header[1]==0 && header[2]==0 && header[3]==1 &&
        header[4]=='B' && header[5]=='u' && header[6]=='d' && header[7]=='1';
    const bool verified=(name==".DS_Store"?store:apple) &&
        fstatat(directory,name.c_str(),&current,AT_SYMLINK_NOFOLLOW)==0 && info.st_dev==current.st_dev && info.st_ino==current.st_ino;
    const bool removed=verified && unlinkat(directory,name.c_str(),0)==0;
    if(fd>=0)close(fd);close(directory);
    if(removed)++removed_;else ++skipped_;
    return removed;
}
bool MacMetadataCleanup::tick(){
    if(!running_)return false;
    const auto started=std::chrono::steady_clock::now();
    std::error_code error;
    for(unsigned step=0;step<64 && std::chrono::steady_clock::now()-started<std::chrono::milliseconds(5);++step){
        if(iterator_==fs::recursive_directory_iterator{}){
            if(root_==roots_.size()){running_=false;break;}
            iterator_=fs::recursive_directory_iterator(roots_[root_++],fs::directory_options::none,error);
            if(error){++skipped_;error.clear();continue;}
            if(iterator_==fs::recursive_directory_iterator{})continue;
        }
        if(++visited_>100000){partial_=true;running_=false;iterator_={};break;}
        const auto status=iterator_->symlink_status(error);
        if(error){++skipped_;iterator_.disable_recursion_pending();error.clear();}
        else if(fs::is_symlink(status))iterator_.disable_recursion_pending();
        else if(fs::is_directory(status) && iterator_.depth()>=32){partial_=true;iterator_.disable_recursion_pending();}
        else if(fs::is_regular_file(status))removeMetadata(iterator_->path());
        iterator_.increment(error);if(error){++skipped_;partial_=true;iterator_={};error.clear();}
    }
    return true;
}
