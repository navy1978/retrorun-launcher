#pragma once
#include <filesystem>
#include <stdexcept>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
// File Manager and Backup/Restore share one on-demand writer lock. The caller
// owns the returned descriptor; closing it releases the advisory POSIX lock.
inline int storageWriteLock(){
    const auto path=std::filesystem::temp_directory_path()/("retrorun-files-"+std::to_string(geteuid())+".lock");
    const int fd=open(path.c_str(),O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);struct stat info{};
    if(fd<0 || fstat(fd,&info) || !S_ISREG(info.st_mode) || info.st_uid!=geteuid()){
        if(fd>=0)close(fd);
        throw std::runtime_error("Cannot lock file operations");
    }
    struct flock request{};request.l_type=F_WRLCK;request.l_whence=SEEK_SET;
    if(fcntl(fd,F_SETLK,&request)){close(fd);throw std::runtime_error("Another file operation is running");}
    return fd;
}
