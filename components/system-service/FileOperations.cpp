#include "FileOperations.h"
#include "../../src/platform/StorageMountGuard.h"
#include "ArchiveExtract.h"
#include "StorageWriteLock.h"
#include "NewEntry.h"
#include <filesystem>
#include <algorithm>
#include <array>
#include <vector>
#include <stdexcept>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <chrono>
#include <limits>
#include <memory>
#include <cstdint>
#include <cstdio>
#ifdef __linux__
#include <sys/syscall.h>
#endif
namespace file_operations {
namespace {
namespace fs=std::filesystem;
struct Fd {
    int value=-1;
    explicit Fd(int fd=-1):value(fd){}
    ~Fd(){if(value>=0)close(value);}
    Fd(const Fd&)=delete;Fd& operator=(const Fd&)=delete;
    Fd(Fd&& other) noexcept:value(other.value){other.value=-1;}
};
[[noreturn]] void fail(const char* message){throw std::runtime_error(std::string(message)+": "+std::strerror(errno));}
std::string arg(const std::map<std::string,std::string>& args,const char* key,const std::string& fallback={}){
    auto it=args.find(key);return it==args.end()?fallback:it->second;
}
Fd folder(int base,const fs::path& path){
    if(path.is_absolute())throw std::runtime_error("Expected a relative storage path");
    Fd result(dup(base));if(result.value<0)fail("Cannot open storage folder");
    for(const auto& component:path){
        if(component=="." || component.empty())continue;
        if(component=="..")throw std::runtime_error("Path leaves storage folder");
        Fd next(openat(result.value,component.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW));
        if(next.value<0)fail("Cannot open storage folder");
        std::swap(result.value,next.value);
    }
    return result;
}
Fd root(const std::string& value){
    requireGameStorageMount(value);
    const fs::path path(value);
    if(!path.is_absolute() || path.lexically_normal()==path.root_path())throw std::runtime_error("Invalid storage root");
    std::error_code error;const auto resolved=fs::canonical(path,error);
    if(error || resolved==resolved.root_path())throw std::runtime_error("Storage root is unavailable");
    Fd slash(open("/",O_RDONLY|O_DIRECTORY|O_CLOEXEC));if(slash.value<0)fail("Cannot open storage root");
    return folder(slash.value,resolved.relative_path());
}
std::string name(const std::string& value){
    if(value.empty() || value=="." || value==".." || value.find('/')!=std::string::npos || value.size()>255 ||
       std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32 || c==127;}))throw std::runtime_error("Invalid file name");
    return value;
}
struct Entry {std::string name;bool directory;std::uint64_t bytes;};
void list(pugi::xml_node out,int directory){
    DIR* raw=fdopendir(dup(directory));if(!raw)fail("Cannot list folder");
    std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
    std::vector<Entry> entries;bool partial=false;std::size_t examined=0;
    errno=0;
    while(auto* item=readdir(raw)){
        if(++examined>100000){partial=true;break;}
        const std::string filename=item->d_name;if(filename=="." || filename==".." || filename==".retrorun-file-manager.lock" || filename.rfind(".retrorun-copy-",0)==0 || filename.rfind(".retrorun-extract-",0)==0)continue;
        struct stat info{};if(fstatat(directory,filename.c_str(),&info,AT_SYMLINK_NOFOLLOW))continue;
        if(!S_ISREG(info.st_mode) && !S_ISDIR(info.st_mode))continue;
        if(entries.size()==4096){partial=true;break;}
        entries.push_back({filename,S_ISDIR(info.st_mode),static_cast<std::uint64_t>(std::max<off_t>(0,info.st_size))});
    }
    std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.directory!=b.directory?a.directory:a.name<b.name;});
    out.append_attribute("partial")=partial;
    for(const auto& entry:entries){auto node=out.append_child("entry");node.append_attribute("name")=entry.name.c_str();node.append_attribute("directory")=entry.directory;node.append_attribute("bytes")=entry.bytes;}
}
void total(int directory,std::uint64_t& bytes,unsigned& count,bool& partial,unsigned depth,const std::chrono::steady_clock::time_point& deadline){
    DIR* raw=fdopendir(dup(directory));if(!raw){partial=true;return;}
    std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
    while(auto* item=readdir(raw)){
        const std::string filename=item->d_name;if(filename=="." || filename==".." || filename==".retrorun-file-manager.lock" || filename.rfind(".retrorun-copy-",0)==0 || filename.rfind(".retrorun-extract-",0)==0)continue;
        if(++count>100000 || std::chrono::steady_clock::now()>deadline){partial=true;break;}
        struct stat info{};if(fstatat(directory,filename.c_str(),&info,AT_SYMLINK_NOFOLLOW)){partial=true;continue;}
        if(S_ISREG(info.st_mode)){
            const auto size=static_cast<std::uint64_t>(std::max<off_t>(0,info.st_size));
            if(size>std::numeric_limits<std::uint64_t>::max()-bytes){partial=true;return;}bytes+=size;
        }else if(S_ISDIR(info.st_mode)){
            if(depth>=32){partial=true;continue;}Fd child(openat(directory,filename.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
            if(child.value<0)partial=true;else total(child.value,bytes,count,partial,depth+1,deadline);
        }
    }
}
Fd writerLock(int){return Fd(storageWriteLock());}

// Walk open directory descriptors, never symlink targets or mounted filesystems.
// Memory use is bounded by directory depth, not by the number/size of files.
void removeTree(int parent,const std::string& filename,dev_t device,unsigned depth){
    struct stat before{};
    if(fstatat(parent,filename.c_str(),&before,AT_SYMLINK_NOFOLLOW))fail("Cannot inspect item for deletion");
    if(before.st_dev!=device)throw std::runtime_error("Cannot delete a mounted filesystem");
    if(!S_ISDIR(before.st_mode)){
        if(!S_ISREG(before.st_mode) && !S_ISLNK(before.st_mode))throw std::runtime_error("Unsupported item in folder");
        if(unlinkat(parent,filename.c_str(),0))fail("Cannot delete file");
        return;
    }
    if(depth>=64)throw std::runtime_error("Folder nesting is too deep to delete safely");
    Fd child(openat(parent,filename.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
    struct stat opened{};
    if(child.value<0 || fstat(child.value,&opened))fail("Cannot open folder for deletion");
    if(before.st_dev!=opened.st_dev || before.st_ino!=opened.st_ino)throw std::runtime_error("Folder changed during deletion");
    DIR* raw=fdopendir(dup(child.value));if(!raw)fail("Cannot read folder for deletion");
    std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
    for(;;){
        errno=0;auto* item=readdir(raw);if(!item){if(errno)fail("Cannot read folder for deletion");break;}
        const std::string entry=item->d_name;if(entry=="." || entry=="..")continue;
        removeTree(child.value,entry,device,depth+1);
    }
    struct stat current{};
    if(fstatat(parent,filename.c_str(),&current,AT_SYMLINK_NOFOLLOW) || current.st_dev!=opened.st_dev || current.st_ino!=opened.st_ino)
        throw std::runtime_error("Folder changed during deletion");
    if(unlinkat(parent,filename.c_str(),AT_REMOVEDIR))fail("Cannot remove folder");
}

void copy(int sourceDirectory,const std::string& source,int destinationDirectory,const std::string& destination,bool overwrite){
    Fd input(openat(sourceDirectory,source.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC));
    struct stat before{},target{};
    if(input.value<0 || fstat(input.value,&before) || !S_ISREG(before.st_mode))throw std::runtime_error("Only regular files can be copied");
    if(!fstatat(destinationDirectory,destination.c_str(),&target,AT_SYMLINK_NOFOLLOW)){
        if(!S_ISREG(target.st_mode))throw std::runtime_error("Destination is not a regular file");
        if(before.st_dev==target.st_dev && before.st_ino==target.st_ino)throw std::runtime_error("Source and destination are the same file");
        if(!overwrite)throw std::runtime_error("Destination already exists");
    }else if(errno!=ENOENT)fail("Cannot inspect destination");
    std::string temporary;Fd output;
    for(unsigned attempt=0;attempt<100;++attempt){
        temporary=".retrorun-copy-"+std::to_string(getpid())+"-"+std::to_string(attempt);
        output.value=openat(destinationDirectory,temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(output.value>=0)break;if(errno!=EEXIST)fail("Cannot create copy");
    }
    if(output.value<0)throw std::runtime_error("Cannot create temporary copy");
    try{
        std::array<char,65536> buffer{};
        for(;;){
            const auto got=read(input.value,buffer.data(),buffer.size());if(got==0)break;
            if(got<0){if(errno==EINTR)continue;fail("Cannot read source");}
            ssize_t written=0;while(written<got){const auto n=write(output.value,buffer.data()+written,got-written);if(n<0 && errno==EINTR)continue;if(n<=0)fail("Cannot write copy");written+=n;}
        }
        struct stat after{};
        if(fstat(input.value,&after) || before.st_size!=after.st_size || before.st_mtime!=after.st_mtime)throw std::runtime_error("Source changed during copy");
        if(fsync(output.value))fail("Cannot finish copy");
        if(overwrite){
            if(!fstatat(destinationDirectory,destination.c_str(),&target,AT_SYMLINK_NOFOLLOW) && !S_ISREG(target.st_mode))throw std::runtime_error("Destination changed");
            if(renameat(destinationDirectory,temporary.c_str(),destinationDirectory,destination.c_str()))fail("Cannot replace destination");
        }else{
            if(publishNewEntry(destinationDirectory,temporary.c_str(),destinationDirectory,destination.c_str()))fail("Cannot publish copy without replacing existing files");
        }
        fsync(destinationDirectory);
    }catch(...){unlinkat(destinationDirectory,temporary.c_str(),0);throw;}
}
// Reject destinations inside the selected tree using open directory identity,
// including aliases of the configured storage root.
void outsideTree(int destination,const struct stat& source){
    Fd current(dup(destination));
    for(unsigned depth=0;depth<256;++depth){
        struct stat here{},above{};
        if(fstat(current.value,&here))fail("Cannot inspect destination folder");
        if(here.st_dev==source.st_dev && here.st_ino==source.st_ino)
            throw std::runtime_error("Cannot copy or move a folder into itself");
        Fd parent(openat(current.value,"..",O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW));
        if(parent.value<0 || fstat(parent.value,&above))fail("Cannot inspect destination parent");
        if(here.st_dev==above.st_dev && here.st_ino==above.st_ino)return;
        std::swap(current.value,parent.value);
    }
    throw std::runtime_error("Destination nesting is too deep");
}
void copyTree(int source,int destination,dev_t device,unsigned depth){
    if(depth>=64)throw std::runtime_error("Folder nesting is too deep to copy safely");
    DIR* raw=fdopendir(dup(source));if(!raw)fail("Cannot read source folder");
    std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);
    for(;;){
        errno=0;auto* item=readdir(raw);if(!item){if(errno)fail("Cannot read source folder");break;}
        const std::string entry=item->d_name;if(entry=="." || entry=="..")continue;
        struct stat info{};
        if(fstatat(source,entry.c_str(),&info,AT_SYMLINK_NOFOLLOW))fail("Cannot inspect source item");
        if(info.st_dev!=device)throw std::runtime_error("Cannot copy a mounted filesystem");
        if(S_ISREG(info.st_mode))copy(source,entry,destination,entry,false);
        else if(S_ISDIR(info.st_mode)){
            Fd child(openat(source,entry.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
            struct stat opened{};
            if(child.value<0 || fstat(child.value,&opened))fail("Cannot open source folder");
            if(opened.st_dev!=info.st_dev || opened.st_ino!=info.st_ino)throw std::runtime_error("Source folder changed");
            if(mkdirat(destination,entry.c_str(),0755))fail("Cannot create copied folder");
            auto target=folder(destination,entry);copyTree(child.value,target.value,device,depth+1);
        }else throw std::runtime_error("Folder contains a symbolic link or unsupported item; source kept");
    }
    fsync(destination);
}
void transferDirectory(int sourceParent,const std::string& source,int targetParent,const std::string& target,const struct stat& info,bool moving){
    outsideTree(targetParent,info);
    struct stat existing{},parentInfo{};
    if(fstat(sourceParent,&parentInfo))fail("Cannot inspect source parent");
    if(parentInfo.st_dev!=info.st_dev)throw std::runtime_error("Cannot transfer a mounted filesystem");
    if(!fstatat(targetParent,target.c_str(),&existing,AT_SYMLINK_NOFOLLOW))
        throw std::runtime_error("Destination folder already exists; choose another name or destination");
    if(errno!=ENOENT)fail("Cannot inspect destination");
    if(moving){
        // Rename preserves the complete tree and is atomic on the games volume.
        // Do not silently turn a cross-volume move into destructive recursive deletion.
        if(publishNewEntry(sourceParent,source.c_str(),targetParent,target.c_str())){
            if(errno==EXDEV)throw std::runtime_error("Moving folders between storage devices is not supported; copy first, then delete the original");
            fail("Cannot move folder");
        }
        fsync(sourceParent);fsync(targetParent);return;
    }
    Fd input(openat(sourceParent,source.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
    struct stat opened{},targetInfo{};
    if(input.value<0 || fstat(input.value,&opened) || fstat(targetParent,&targetInfo))fail("Cannot open folder");
    if(opened.st_dev!=info.st_dev || opened.st_ino!=info.st_ino)throw std::runtime_error("Source folder changed");
    std::string temporary;bool created=false;
    for(unsigned i=0;i<100;++i){
        temporary=".retrorun-copy-"+std::to_string(getpid())+"-tree-"+std::to_string(i);
        if(!mkdirat(targetParent,temporary.c_str(),0700)){created=true;break;}
        if(errno!=EEXIST)fail("Cannot create temporary folder");
    }
    if(!created)throw std::runtime_error("Cannot reserve temporary folder");
    try{
        auto output=folder(targetParent,temporary);copyTree(input.value,output.value,info.st_dev,0);
        if(publishNewEntry(targetParent,temporary.c_str(),targetParent,target.c_str()))fail("Cannot publish copied folder");
        fsync(targetParent);
    }catch(...){try{removeTree(targetParent,temporary,targetInfo.st_dev,0);}catch(...){}throw;}
}
}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args){
    const auto operation=args.at("--operation");auto base=root(args.at("--root"));
    const fs::path path(arg(args,"--path","."));
    if(operation=="files-list" || operation=="files-size"){
        auto directory=folder(base.value,path);
        if(operation=="files-list")list(out,directory.value);
        else{out.append_attribute("directory")=true;std::uint64_t bytes=0;unsigned count=0;bool partial=false;total(directory.value,bytes,count,partial,0,std::chrono::steady_clock::now()+std::chrono::seconds(5));out.append_attribute("bytes")=bytes;out.append_attribute("partial")=partial;}
        return;
    }
    const bool writing=operation!="files-text" && operation!="files-stat";
    auto lock=writing?writerLock(base.value):Fd{};
    auto parent=folder(base.value,path.parent_path());const auto filename=name(path.filename().string());
    if(operation=="files-mkdir"){if(mkdirat(parent.value,filename.c_str(),0755))fail("Cannot create folder");return;}
    if(operation=="files-create"){
        Fd file(openat(parent.value,filename.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0644));if(file.value<0)fail("Cannot create file");fsync(file.value);fsync(parent.value);return;
    }
    struct stat info{};if(fstatat(parent.value,filename.c_str(),&info,AT_SYMLINK_NOFOLLOW) || (!S_ISREG(info.st_mode) && !S_ISDIR(info.st_mode)))throw std::runtime_error("File is unavailable");
    if(operation=="files-extract"){
        if(!S_ISREG(info.st_mode))throw std::runtime_error("Select an archive file");
        const fs::path destination(args.at("--destination"));auto destinationFolder=folder(base.value,destination.parent_path());const auto destinationName=name(destination.filename().string());
        Fd file(openat(parent.value,filename.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC));if(file.value<0)fail("Cannot open archive");
        const auto extracted=extractArchive(file.value,destinationFolder.value,destinationName);out.append_attribute("entries")=extracted.entries;out.append_attribute("bytes")=static_cast<unsigned long long>(extracted.bytes);return;
    }
    if(operation=="files-stat"){out.append_attribute("directory")=S_ISDIR(info.st_mode);out.append_attribute("bytes")=static_cast<unsigned long long>(info.st_size);return;}
    if(operation=="files-text"){
        Fd file(openat(parent.value,filename.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC));
        if(file.value<0 || !S_ISREG(info.st_mode))throw std::runtime_error("Text file unavailable");
        std::string text;std::array<char,4096> buffer{};
        while(text.size()<128*1024){const auto n=read(file.value,buffer.data(),std::min(buffer.size(),128*1024-text.size()));if(n==0)break;if(n<0){if(errno==EINTR)continue;fail("Cannot read text");}text.append(buffer.data(),n);}
        if(std::any_of(text.begin(),text.end(),[](unsigned char c){return c==0 || (c<32 && c!='\n' && c!='\r' && c!='\t');}))throw std::runtime_error("This file is not plain text");
        out.append_attribute("partial")=info.st_size>static_cast<off_t>(text.size());out.append_child("text").text().set(text.c_str());return;
    }
    if(operation=="files-delete"){
        try{
            if(S_ISDIR(info.st_mode) && arg(args,"--recursive")=="true"){
                struct stat parentInfo{};if(fstat(parent.value,&parentInfo))fail("Cannot inspect parent folder");
                removeTree(parent.value,filename,parentInfo.st_dev,0);
            }else if(unlinkat(parent.value,filename.c_str(),S_ISDIR(info.st_mode)?AT_REMOVEDIR:0))fail("Cannot delete item (recursive deletion requires confirmation)");
            fsync(parent.value);return;
        }catch(const std::exception& error){throw std::runtime_error(std::string("Deletion stopped; some items may already have been removed. ")+error.what());}
    }
    if(operation!="files-copy" && operation!="files-move" && operation!="files-rename")throw std::runtime_error("Unsupported file operation");
    const fs::path destination(args.at("--destination"));
    auto target=root(arg(args,"--target-root",args.at("--root")));
    auto targetParent=folder(target.value,destination.parent_path());const auto targetName=name(destination.filename().string());
    const bool overwrite=arg(args,"--overwrite")=="true";
    if(operation=="files-rename"){
        // Rename is restricted to a new name; never replace another item.
        struct stat targetInfo{};if(!fstatat(targetParent.value,targetName.c_str(),&targetInfo,AT_SYMLINK_NOFOLLOW))throw std::runtime_error("Destination already exists");
        if(errno!=ENOENT)fail("Cannot inspect destination");
        if(publishNewEntry(parent.value,filename.c_str(),targetParent.value,targetName.c_str()))fail("Cannot rename item without replacing existing files");
        fsync(parent.value);fsync(targetParent.value);return;
    }
    if(S_ISDIR(info.st_mode)){transferDirectory(parent.value,filename,targetParent.value,targetName,info,operation=="files-move");return;}
    copy(parent.value,filename,targetParent.value,targetName,overwrite);
    if(operation=="files-move"){
        struct stat current{};if(fstatat(parent.value,filename.c_str(),&current,AT_SYMLINK_NOFOLLOW) || current.st_dev!=info.st_dev || current.st_ino!=info.st_ino)throw std::runtime_error("Copied, but source changed; source kept");
        if(unlinkat(parent.value,filename.c_str(),0))fail("Copied, but cannot remove source");fsync(parent.value);
    }
}
}
