#pragma once
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
struct PublicationFd {
 int value;explicit PublicationFd(int fd):value(fd){}~PublicationFd(){if(value>=0)close(value);}
};
// All file-manager writers hold the root lock. Older exFAT drivers reject
// renameat2 flags: reserve an absent name exclusively before replacing our
// own empty reservation. Existing user data is never used as a reservation.
inline int publishNewEntry(int sourceDirectory,const char* source,int destinationDirectory,const char* destination){
#ifdef __linux__
    if(renameat2(sourceDirectory,source,destinationDirectory,destination,1)==0)return 0;
    if(errno!=EINVAL && errno!=ENOSYS && errno!=EOPNOTSUPP)return -1;
#elif defined(__APPLE__)
    if(renameatx_np(sourceDirectory,source,destinationDirectory,destination,RENAME_EXCL)==0)return 0;
    if(errno!=EINVAL && errno!=ENOTSUP)return -1;
#endif
    struct stat original{},reserved{},current{};
    if(fstatat(sourceDirectory,source,&original,AT_SYMLINK_NOFOLLOW))return -1;
    const bool directory=S_ISDIR(original.st_mode);
    if(directory && mkdirat(destinationDirectory,destination,0700))return -1;
    PublicationFd reservation(openat(destinationDirectory,destination,directory?(O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC):(O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC),0600));
    if(reservation.value<0)return -1;
    if(fstat(reservation.value,&reserved) || fstatat(destinationDirectory,destination,&current,AT_SYMLINK_NOFOLLOW) || reserved.st_dev!=current.st_dev || reserved.st_ino!=current.st_ino){errno=EBUSY;return -1;}
    if(renameat(sourceDirectory,source,destinationDirectory,destination)==0)return 0;
    const int reason=errno;
    if(!fstatat(destinationDirectory,destination,&current,AT_SYMLINK_NOFOLLOW) && reserved.st_dev==current.st_dev && reserved.st_ino==current.st_ino)unlinkat(destinationDirectory,destination,directory?AT_REMOVEDIR:0);
    errno=reason;return -1;
}
