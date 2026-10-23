#pragma once
#include <SDL_image.h>
#include <filesystem>
#include <cstdio>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
// Bound the decoded pixel allocation before SDL_image sees untrusted files.
// Decode the same open descriptor that was inspected; never probe per frame.
inline SDL_Surface* readFileImage(const std::filesystem::path& path){
    const int fd=open(path.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);if(fd<0)return nullptr;
    struct stat info{};unsigned char header[26]{};
    if(fstat(fd,&info) || !S_ISREG(info.st_mode) || info.st_size>16*1024*1024 || pread(fd,header,sizeof(header),0)!=sizeof(header)){close(fd);return nullptr;}
    FILE* file=fdopen(fd,"rb");if(!file){close(fd);return nullptr;}
    unsigned w=0,h=0;
    const unsigned char png[]={137,80,78,71,13,10,26,10};
    if(std::equal(std::begin(png),std::end(png),header)){
        const auto big=[&](int offset){return (unsigned(header[offset])<<24)|(unsigned(header[offset+1])<<16)|(unsigned(header[offset+2])<<8)|header[offset+3];};w=big(16);h=big(20);
    }else if(header[0]=='B' && header[1]=='M'){
        const auto little=[&](int offset){return unsigned(header[offset])|(unsigned(header[offset+1])<<8)|(unsigned(header[offset+2])<<16)|(unsigned(header[offset+3])<<24);};
        w=little(18);const auto height=little(22);h=(height&0x80000000u)?(~height+1u):height;
    }else if(header[0]==0xff && header[1]==0xd8){
        fseek(file,2,SEEK_SET);
        for(int segment=0;segment<4096 && !w;++segment){
            if(fgetc(file)!=0xff)break;int marker;do{marker=fgetc(file);}while(marker==0xff);
            if(marker<0 || marker==0xda || marker==0xd9)break;
            if(marker==0x01 || (marker>=0xd0 && marker<=0xd7))continue;
            const int high=fgetc(file),low=fgetc(file);if(high<0 || low<0)break;const int length=(high<<8)|low;if(length<2)break;
            if(marker>=0xc0 && marker<=0xcf && marker!=0xc4 && marker!=0xc8 && marker!=0xcc){
                if(length<8 || fgetc(file)<0)break;const int h1=fgetc(file),h2=fgetc(file),w1=fgetc(file),w2=fgetc(file);
                if(h1<0 || h2<0 || w1<0 || w2<0)break;h=unsigned((h1<<8)|h2);w=unsigned((w1<<8)|w2);
            }else if(fseek(file,length-2,SEEK_CUR))break;
        }
    }
    if(!w || !h || w>8192 || h>8192 || Uint64(w)*h>4*1024*1024 || fseek(file,0,SEEK_SET)){fclose(file);return nullptr;}
    auto* stream=SDL_RWFromFP(file,SDL_TRUE);if(!stream){fclose(file);return nullptr;}return IMG_Load_RW(stream,1);
}
