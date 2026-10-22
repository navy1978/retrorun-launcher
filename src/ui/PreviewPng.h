#pragma once
#include <SDL_image.h>
#include <filesystem>
#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
inline SDL_Surface* readPreviewPng(const std::filesystem::path& path) {
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(fd<0)return nullptr;
    struct stat info{};unsigned char header[24]{};
    if(fstat(fd,&info)!=0 || !S_ISREG(info.st_mode) || info.st_size>16*1024*1024 || pread(fd,header,sizeof(header),0)!=sizeof(header)) {close(fd);return nullptr;}
    const unsigned char signature[]={137,80,78,71,13,10,26,10};
    if(!std::equal(std::begin(signature),std::end(signature),header) || header[12]!='I' || header[13]!='H' || header[14]!='D' || header[15]!='R') {close(fd);return nullptr;}
    const auto number=[&](int offset){return (Uint32(header[offset])<<24)|(Uint32(header[offset+1])<<16)|(Uint32(header[offset+2])<<8)|header[offset+3];};
    const auto width=number(16),height=number(20);
    if(!width || !height || width>4096 || height>4096 || Uint64(width)*height>4*1024*1024) {close(fd);return nullptr;}
    FILE* file=fdopen(fd,"rb");if(!file){close(fd);return nullptr;}
    SDL_RWops* stream=SDL_RWFromFP(file,SDL_TRUE);if(!stream){fclose(file);return nullptr;}
    return IMG_Load_RW(stream,1); // SDL_image owns/closes the same checked file.
}
