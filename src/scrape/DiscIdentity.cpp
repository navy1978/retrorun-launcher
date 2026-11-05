// CDI layout and CHD track handling follow RetroRun's GPL-2.0-or-later
// src/services/achievement_disc.cpp and Flycast's cdipsr.cpp. PBP block layout:
// libretro/pcsx_rearmed libpcsxcore/cdriso.c. No RetroAchievements runtime here.
#include "DiscIdentity.h"
#include <libchdr/chd.h>
#include <zlib.h>
#include <openssl/evp.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
std::string ext(const fs::path& p){auto s=p.extension().string();for(auto& c:s)c=std::tolower(static_cast<unsigned char>(c));return s;}
std::string trim(std::string s){const auto end=s.find_last_not_of(" \t\r\n\0",std::string::npos,5);if(end==std::string::npos)return {};s.resize(end+1);const auto start=s.find_first_not_of(" \t\r\n");return s.substr(start);}
std::uint32_t le(const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
fs::path reference(const fs::path& parent,const std::string& name){
    fs::path p(name);require(!p.empty() && !p.is_absolute(),"Absolute/empty disc reference refused");
    for(const auto& part:p)require(part!="..","Disc reference escapes its directory");
    auto target=fs::canonical(parent/p),base=fs::canonical(parent);
    auto rel=target.lexically_relative(base);require(!rel.empty() && *rel.begin()!="..","Disc symlink escapes its directory");
    require(fs::is_regular_file(target),"Disc track is not a file");return target;
}
struct Track{std::uint64_t offset=0,frames=0;unsigned number=0,session=0,stride=2352,header=16;bool audio=false,indexed=false;fs::path path;};
struct Reader{
    std::ifstream file;
    chd_file* chd=nullptr;
    std::vector<unsigned char> hunk;
    std::uint32_t loaded=UINT32_MAX,unit=2448;
    std::uint64_t pbp=0,pbpBlock=UINT64_MAX,csoSize=0;
    unsigned csoIndex=0,csoAlign=0;
    std::vector<unsigned char> pbpRaw;
    Track track;
    std::function<bool()> cancelled;
    std::vector<fs::path> files;
    ~Reader(){if(chd)chd_close(chd);}
    void check(){if(cancelled && cancelled())throw std::runtime_error("Scrape cancelled");}
    void bytes(std::uint64_t offset,void* data,std::size_t size){
        check();file.clear();file.seekg(static_cast<std::streamoff>(offset));
        require(bool(file) && bool(file.read(static_cast<char*>(data),size)),"Truncated disc image");
    }
    std::array<unsigned char,2048> sector(std::uint64_t index){
        check();std::array<unsigned char,2048> data{};
        if(csoSize){
            require(index<csoSize/2048,"CSO sector outside image");unsigned char offsets[8];bytes(csoIndex+index*4,offsets,sizeof(offsets));
            const auto first=le(offsets),next=le(offsets+4);const std::uint64_t begin=std::uint64_t(first&0x7fffffff)<<csoAlign,end=std::uint64_t(next&0x7fffffff)<<csoAlign;
            require(end>begin && end-begin<=65536,"Invalid CSO sector size");
            if(first&0x80000000u){require(end-begin>=data.size(),"Truncated raw CSO sector");bytes(begin,data.data(),data.size());}
            else{std::vector<unsigned char> compressed(end-begin);bytes(begin,compressed.data(),compressed.size());z_stream stream{};stream.next_in=compressed.data();stream.avail_in=compressed.size();stream.next_out=data.data();stream.avail_out=data.size();require(inflateInit2(&stream,-15)==Z_OK,"Cannot initialize CSO decoder");const auto result=inflate(&stream,Z_FINISH),total=static_cast<int>(stream.total_out);inflateEnd(&stream);require(result==Z_STREAM_END && total==2048,"Invalid compressed CSO sector");}
            return data;
        }
        if(pbp){
            require(index<16*32256ull,"PBP sector outside index");
            if (pbpBlock!=index/16) {
            unsigned char entry[32];bytes(pbp+0x4000+(index/16)*32,entry,sizeof(entry));
            const auto size=le(entry+4);require(size>0 && size<=65536,"Invalid PBP block size");
            std::vector<unsigned char> compressed(size);bytes(pbp+0x100000+le(entry),compressed.data(),size);
            auto& raw=pbpRaw;raw.resize(16*2352);
            if(size==raw.size())std::copy(compressed.begin(),compressed.end(),raw.begin());
            else{
                z_stream stream{};stream.next_in=compressed.data();stream.avail_in=size;stream.next_out=raw.data();stream.avail_out=raw.size();
                require(inflateInit2(&stream,-15)==Z_OK,"Cannot initialize PBP decoder");
                const int result=inflate(&stream,Z_FINISH);const auto total=stream.total_out;inflateEnd(&stream);
                require(result==Z_STREAM_END && total==raw.size(),"Invalid compressed PBP block");
            }
            pbpBlock=index/16;
            }
            const auto* frame=pbpRaw.data()+(index%16)*2352;
            const unsigned header=frame[15]==2?24:16;
            std::memcpy(data.data(),frame+header,data.size());return data;
        }
        require(index<track.frames,"Disc sector outside track");
        if(chd){
            const auto byte=(track.offset+index)*unit,number=byte/hunk.size();
            require(number<=UINT32_MAX,"CHD hunk overflow");
            if(loaded!=number){require(chd_read(chd,number,hunk.data())==CHDERR_NONE,"CHD decompression failed");loaded=number;}
            const auto offset=byte%hunk.size()+track.header;
            require(offset+data.size()<=hunk.size(),"CHD sector outside hunk");
            std::memcpy(data.data(),hunk.data()+offset,data.size());
        }else bytes(track.offset+index*track.stride+track.header,data.data(),data.size());
        return data;
    }
};
unsigned header(const std::string& type){
    if(type=="MODE1_RAW" || type=="MODE1/2352")return 16;
    if(type=="MODE2_RAW" || type=="MODE2/2352")return 24;
    if(type=="MODE2" || type=="MODE2/2336")return 8;
    require(type=="MODE1" || type=="MODE1/2048" || type=="MODE2_FORM1" || type=="AUDIO","Unsupported disc sector type");return 0;
}
void select(Reader& reader,const std::vector<Track>& tracks,const std::string& system){
    const Track* found=nullptr;
    for(const auto& track:tracks){
        if(track.audio)continue;
        if(system=="dreamcast"){
            if(!found || track.session>found->session)found=&track;
            if(track.number==3 && track.session==0){found=&track;break;}
        }else{found=&track;break;}
    }
    require(found && found->frames,"Disc has no usable data track");reader.track=*found;
}
void openChd(Reader& reader,const fs::path& path,const std::string& system){
    require(chd_open(path.c_str(),CHD_OPEN_READ,nullptr,&reader.chd)==CHDERR_NONE,"Cannot open CHD");
    const auto* h=chd_get_header(reader.chd);
    if(system=="psp" && h->unitbytes==2048){
        require(h->hunkbytes>0 && h->hunkbytes<=16*1024*1024 && h->hunkbytes%2048==0 && h->logicalbytes%2048==0,"Unsupported PSP CHD layout");
        reader.unit=2048;reader.hunk.resize(h->hunkbytes);reader.track.frames=h->logicalbytes/2048;reader.track.header=0;reader.track.stride=2048;return;
    }
    require(h->unitbytes==2448 && h->hunkbytes>0 && h->hunkbytes<=16*1024*1024 && h->hunkbytes%2448==0,"Unsupported CHD hunk/sector layout");
    reader.hunk.resize(h->hunkbytes);
    std::vector<Track> tracks;std::uint64_t stored=0;
    for(unsigned i=0;i<99;++i){
        char meta[512]{},type[32]{},sub[32]{},pgtype[32]{},pgsub[32]{};
        unsigned number=0,frames=0,pregap=0,postgap=0,pad=0;std::uint32_t length=0;int fields=0;
        auto e=chd_get_metadata(reader.chd,CDROM_TRACK_METADATA2_TAG,i,meta,sizeof(meta)-1,&length,nullptr,nullptr);
        if(e==CHDERR_NONE){fields=std::sscanf(meta,"TRACK:%u TYPE:%31s SUBTYPE:%31s FRAMES:%u PREGAP:%u PGTYPE:%31s PGSUB:%31s POSTGAP:%u",&number,type,sub,&frames,&pregap,pgtype,pgsub,&postgap);require(fields==8,"Invalid CHD track metadata");}
        else{
            e=chd_get_metadata(reader.chd,CDROM_TRACK_METADATA_TAG,i,meta,sizeof(meta)-1,&length,nullptr,nullptr);
            if(e==CHDERR_NONE){fields=std::sscanf(meta,"TRACK:%u TYPE:%31s SUBTYPE:%31s FRAMES:%u",&number,type,sub,&frames);require(fields==4,"Invalid CHD track metadata");}
            else{
                e=chd_get_metadata(reader.chd,GDROM_TRACK_METADATA_TAG,i,meta,sizeof(meta)-1,&length,nullptr,nullptr);
                if(e==CHDERR_METADATA_NOT_FOUND)e=chd_get_metadata(reader.chd,GDROM_OLD_METADATA_TAG,i,meta,sizeof(meta)-1,&length,nullptr,nullptr);
                if(e==CHDERR_METADATA_NOT_FOUND)break;
                require(e==CHDERR_NONE,"Cannot read CHD track metadata");
                fields=std::sscanf(meta,"TRACK:%u TYPE:%31s SUBTYPE:%31s FRAMES:%u PAD:%u PREGAP:%u PGTYPE:%31s PGSUB:%31s POSTGAP:%u",&number,type,sub,&frames,&pad,&pregap,pgtype,pgsub,&postgap);
                require(fields==9,"Invalid CHD GD metadata");
            }
        }
        const unsigned skip=pgtype[0]=='V'?pregap:0;
        require(length<sizeof(meta) && number==i+1 && frames>skip && pad<=frames,"Invalid CHD track extent");
        Track track;track.number=number;track.offset=stored+skip;track.frames=frames-skip;track.audio=std::strcmp(type,"AUDIO")==0;track.header=header(type);tracks.push_back(track);
        stored+=(std::uint64_t(frames)+3)&~std::uint64_t(3);
        require(stored<=h->logicalbytes/2448,"CHD tracks exceed image size");
    }
    select(reader,tracks,system);
}
std::string descriptor(const fs::path& path){
    require(fs::file_size(path)<=65536,"Disc descriptor too large");
    std::ifstream file(path);return {std::istreambuf_iterator<char>(file),{}};
}
unsigned frames(const std::string& time){
    unsigned m,s,f;char a,b;std::istringstream in(time);require(bool(in>>m>>a>>s>>b>>f) && a==':' && b==':' && m<=999 && s<60 && f<75,"Invalid CUE time");return (m*60+s)*75+f;
}
void openCue(Reader& reader,const fs::path& path,const std::string& system){
    std::istringstream lines(descriptor(path));std::string line;fs::path current;std::vector<Track> tracks;
    while(std::getline(lines,line)){
        std::istringstream in(line);std::string token;in>>token;
        if(token=="FILE"){
            std::string name,type;in>>std::quoted(name)>>type;require(type=="BINARY","Only BINARY CUE tracks are supported");current=reference(path.parent_path(),name);reader.files.push_back(current);
        }else if(token=="TRACK"){
            unsigned n;std::string type;require(!current.empty() && bool(in>>n>>type) && n>0 && n<=99,"Invalid CUE track");
            Track track;track.number=n;track.path=current;track.audio=type=="AUDIO";track.header=header(type);track.stride=type=="MODE1/2048"?2048:type=="MODE2/2336"?2336:2352;tracks.push_back(track);
        }else if(token=="INDEX"){
            unsigned n;std::string time;require(!tracks.empty() && bool(in>>n>>time),"Invalid CUE index");
            if(n==1) { tracks.back().offset=std::uint64_t(frames(time))*tracks.back().stride;tracks.back().indexed=true; }
        }
        require(tracks.size()<=99,"Too many CUE tracks");
    }
    for(std::size_t i=0;i<tracks.size();++i){auto& t=tracks[i];require(t.indexed,"CUE track has no INDEX 01");auto end=fs::file_size(t.path);if(i+1<tracks.size() && tracks[i+1].path==t.path)end=tracks[i+1].offset;require(end>t.offset,"Invalid CUE extent");t.frames=(end-t.offset)/t.stride;}
    select(reader,tracks,system);reader.file.open(reader.track.path,std::ios::binary);require(bool(reader.file),"Cannot open CUE track");
}
void openGdi(Reader& reader,const fs::path& path){
    std::istringstream lines(descriptor(path));unsigned count;require(bool(lines>>count) && count>0 && count<=99,"Invalid GDI count");std::vector<Track> tracks;
    for(unsigned i=0;i<count;++i){
        unsigned number,lba,type,stride;std::string name;std::uint64_t offset;
        require(bool(lines>>number>>lba>>type>>stride>>std::quoted(name)>>offset) && number==i+1 && (type==0 || type==4) && (stride==2048 || stride==2352),"Invalid GDI track");
        Track t;t.path=reference(path.parent_path(),name);reader.files.push_back(t.path);t.number=number;t.audio=type==0;t.offset=offset;t.stride=stride;t.header=stride==2352?16:0;
        const auto size=fs::file_size(t.path);require(size>offset,"Invalid GDI extent");t.frames=(size-offset)/stride;tracks.push_back(t);
    }
    select(reader,tracks,"dreamcast");require(reader.track.number==3,"GDI has no GD-ROM data track 3");reader.file.open(reader.track.path,std::ios::binary);
}
struct Cursor{
    std::vector<unsigned char> bytes;std::size_t pos=0;
    void skip(std::size_t n){require(n<=bytes.size()-pos,"Truncated CDI descriptor");pos+=n;}
    std::uint32_t read(unsigned n){require(n<=4 && n<=bytes.size()-pos,"Truncated CDI field");std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint32_t(bytes[pos++])<<(8*i);return v;}
};
void openCdi(Reader& reader,const fs::path& path){
    const auto size=fs::file_size(path);require(size>=8,"Truncated CDI");unsigned char foot[8];reader.bytes(size-8,foot,8);const auto version=le(foot),offset=le(foot+4);
    require(version>=0x80000004 && version<=0x80000006 && offset>0 && offset<size,"Unsupported CDI header");
    const std::uint64_t start=version==0x80000006?size-offset:offset;require(start<size-8 && size-8-start<=1024*1024,"Invalid CDI descriptor size");
    Cursor c;c.bytes.resize(size-8-start);reader.bytes(start,c.bytes.data(),c.bytes.size());
    const auto sessions=c.read(2);require(sessions>0 && sessions<=99,"Invalid CDI sessions");std::vector<Track> tracks;std::uint64_t position=0;
    for(unsigned session=0;session<sessions;++session){const auto count=c.read(2);require(count<=99-tracks.size(),"Too many CDI tracks");
        for(unsigned i=0;i<count;++i){
            if(c.read(4))c.skip(8);constexpr unsigned char mark[]={0,0,1,0,0,0,255,255,255,255};for(int m=0;m<2;++m)for(auto b:mark)require(c.read(1)==b,"Invalid CDI marker");
            c.skip(4);const auto namesize=c.read(1);c.skip(namesize);c.skip(19);if(c.read(4)==0x80000000)c.skip(8);c.skip(2);
            const auto pregap=c.read(4),length=c.read(4);c.skip(6);const auto mode=c.read(4);c.skip(12);c.read(4);const auto total=c.read(4);c.skip(16);const auto format=c.read(4);
            require(mode<=2 && (format<=2 || format==4),"Unsupported CDI sector format");const unsigned stride=format==0?2048:format==1?2336:format==2?2352:2448;
            require(length>0 && std::uint64_t(length)+pregap<=total && position+std::uint64_t(total)*stride<=start,"Invalid CDI extent");
            Track t;t.number=tracks.size()+1;t.session=session+1;t.audio=mode==0;t.frames=length;t.offset=position+std::uint64_t(pregap)*stride;t.stride=stride;t.header=stride==2048?0:stride==2336?8:mode==1?16:24;tracks.push_back(t);position+=std::uint64_t(total)*stride;
            c.skip(29);if(version!=0x80000004){c.skip(5);if(c.read(4)==UINT32_MAX)c.skip(78);}
        }c.skip(version==0x80000004?12:13);
    }select(reader,tracks,"dreamcast");
}
void openPbp(Reader& reader){
    unsigned char head[40];reader.bytes(0,head,40);require(std::memcmp(head,"\0PBP",4)==0,"Invalid PBP magic");std::uint64_t base=le(head+36);require(base>=40,"Invalid PBP PSAR offset");
    char magic[11]{};reader.bytes(base,magic,10);
    if(std::memcmp(magic,"PSTITLEIMG",10)==0){unsigned char offset[4];reader.bytes(base+0x200,offset,4);require(le(offset)>0,"Empty multidisc PBP");base+=le(offset);reader.bytes(base,magic,10);}
    require(std::memcmp(magic,"PSISOIMG00",10)==0,"Unsupported PBP PSAR (encrypted/PSP image)");reader.pbp=base;
}
std::string pspSerial(Reader& reader){
    const auto descriptor=reader.sector(16);require(descriptor[0]==1 && std::memcmp(descriptor.data()+1,"CD001",5)==0,"Missing PSP ISO descriptor");
    const auto lba=le(descriptor.data()+158),size=le(descriptor.data()+166);require(size>0 && size<=1024*1024,"PSP root directory too large");
    std::vector<unsigned char> directory;directory.reserve((size+2047)/2048*2048);
    for(unsigned i=0;i<(size+2047)/2048;++i){auto block=reader.sector(std::uint64_t(lba)+i);directory.insert(directory.end(),block.begin(),block.end());}
    for(std::size_t offset=0;offset<size;){const auto length=directory[offset];if(!length){offset=(offset/2048+1)*2048;continue;}
        require(length>=34 && length<=size-offset && directory[offset+32]<=length-33,"Invalid PSP ISO directory entry");
        const std::string name(reinterpret_cast<char*>(directory.data()+offset+33),directory[offset+32]);
        if(name=="UMD_DATA.BIN;1" || name=="UMD_DATA.BIN"){
            const auto bytes=le(directory.data()+offset+10);require(bytes>=9 && bytes<=2048,"Invalid UMD identity size");const auto block=reader.sector(le(directory.data()+offset+2));
            const std::string identity(reinterpret_cast<const char*>(block.data()),9);
            for(unsigned i=0;i<9;++i)require(i<4?(identity[i]>='A' && identity[i]<='Z'):std::isdigit(static_cast<unsigned char>(identity[i])),"Invalid PSP disc identity");
            return identity;
        }offset+=length;
    }throw std::runtime_error("PSP UMD_DATA.BIN is missing");
}
std::string pspPbpSerial(Reader& reader){
    unsigned char header[40];reader.bytes(0,header,sizeof(header));require(std::memcmp(header,"\0PBP",4)==0,"Invalid PSP PBP header");
    const auto start=le(header+8),end=le(header+12);require(start>=40 && end>start && end-start<=65536,"Invalid PBP parameter block");
    std::vector<unsigned char> data(end-start);reader.bytes(start,data.data(),data.size());require(data.size()>=20 && std::memcmp(data.data(),"\0PSF",4)==0,"Invalid PBP parameter table");
    const auto keys=le(data.data()+8),values=le(data.data()+12),count=le(data.data()+16);require(count<=1024 && 20+std::uint64_t(count)*16<=keys && keys<=values && values<=data.size(),"Oversized PBP parameter table");
    for(unsigned i=0;i<count;++i){const auto* entry=data.data()+20+i*16;const auto keyOffset=keys+unsigned(entry[0])+(unsigned(entry[1])<<8);const std::uint64_t valueOffset=std::uint64_t(values)+le(entry+12);const auto length=le(entry+4);
        require(keyOffset<data.size() && valueOffset<=data.size() && length<=data.size()-valueOffset,"Invalid PBP parameter offset");
        if(keyOffset+8<=data.size() && std::memcmp(data.data()+keyOffset,"DISC_ID\0",8)==0){require(length>=9 && length<=16,"Invalid PBP disc identity");std::string identity(reinterpret_cast<char*>(data.data()+valueOffset),9);for(unsigned c=0;c<9;++c)require(c<4?(identity[c]>='A' && identity[c]<='Z'):std::isdigit(static_cast<unsigned char>(identity[c])),"Invalid PBP disc identity");return identity;}
    }throw std::runtime_error("PBP does not contain a DISC_ID");
}
std::string psxSerial(Reader& reader){
    const auto pvd=reader.sector(16);require(pvd[0]==1 && std::memcmp(pvd.data()+1,"CD001",5)==0,"Missing ISO9660 primary descriptor");
    const auto lba=le(pvd.data()+158),size=le(pvd.data()+166);require(size>0 && size<=1024*1024,"ISO root directory too large");
    std::vector<unsigned char> dir;dir.reserve((size+2047)/2048*2048);
    for(unsigned i=0;i<(size+2047)/2048;++i){auto s=reader.sector(std::uint64_t(lba)+i);dir.insert(dir.end(),s.begin(),s.end());}
    for(std::size_t p=0;p<size;){const auto n=dir[p];if(!n){p=(p/2048+1)*2048;continue;}require(n>=34 && n<=size-p && dir[p+32]<=n-33,"Invalid ISO directory record");
        const std::string name(reinterpret_cast<char*>(dir.data()+p+33),dir[p+32]);
        if(name=="SYSTEM.CNF;1" || name=="SYSTEM.CNF"){
            const auto length=le(dir.data()+p+10);require(length>0 && length<=65536,"SYSTEM.CNF too large");std::string text;
            for(unsigned i=0;i<(length+2047)/2048;++i){auto s=reader.sector(std::uint64_t(le(dir.data()+p+2))+i);text.append(reinterpret_cast<char*>(s.data()),std::min(2048u,length-i*2048));}
            for(auto& c:text)c=std::toupper(static_cast<unsigned char>(c));
            std::istringstream lines(text);std::string line;
            while(std::getline(lines,line)){
                const auto equal=line.find('=');if(equal==std::string::npos || trim(line.substr(0,equal))!="BOOT")continue;
                const auto begin=line.find("CDROM:",equal);if(begin==std::string::npos)continue;
                auto value=trim(line.substr(begin+6));const auto slash=value.find_last_of("/\\");if(slash!=std::string::npos)value=value.substr(slash+1);const auto semi=value.find(';');if(semi!=std::string::npos)value.resize(semi);
                require(value.size()==11 && (value[4]=='_' || value[4]=='-') && value[8]=='.',"Unrecognized PlayStation boot serial");
                for(unsigned i=0;i<4;++i)require(value[i]>='A' && value[i]<='Z',"Invalid PlayStation serial");
                for(unsigned i:{5u,6u,7u,9u,10u})require(std::isdigit(static_cast<unsigned char>(value[i])),"Invalid PlayStation serial digits");
                return value.substr(0,4)+"-"+value.substr(5,3)+value.substr(9,2);
            }
        }p+=n;
    }throw std::runtime_error("No unique PlayStation boot serial in SYSTEM.CNF");
}
}
DiscIdentity identifyDisc(const fs::path& requested,const std::string& system,const std::function<bool()>& cancelled){
    Reader reader;reader.cancelled=cancelled;fs::path path=fs::canonical(requested);std::vector<fs::path> seen;
    for(unsigned depth=0;ext(path)==".m3u";++depth){
        reader.check();require(depth<4 && std::find(seen.begin(),seen.end(),path)==seen.end(),"Recursive disc playlist");seen.push_back(path);reader.files.push_back(path);
        std::istringstream lines(descriptor(path));std::string line;bool found=false;
        while(std::getline(lines,line)){line=trim(line);if(line.empty() || line[0]=='#')continue;path=reference(path.parent_path(),line);found=true;break;}require(found,"Empty disc playlist");
    }
    reader.files.push_back(path);const auto extension=ext(path);
    if(extension==".chd")openChd(reader,path,system);
    else if(extension==".cue")openCue(reader,path,system);
    else if(extension==".gdi" && system=="dreamcast")openGdi(reader,path);
    else{
        reader.file.open(path,std::ios::binary);require(bool(reader.file),"Cannot open disc image");
        if(extension==".iso"){
            const auto bytes=fs::file_size(path);require(bytes>=2048 && bytes%2048==0,"Invalid ISO size");reader.track.frames=bytes/2048;reader.track.stride=2048;reader.track.header=0;
        }else if(extension==".cso" && system=="psp"){
            unsigned char header[24];reader.bytes(0,header,sizeof(header));require(std::memcmp(header,"CISO",4)==0 && header[20]==1 && le(header+16)==2048 && header[21]<=8,"Unsupported CSO layout");
            reader.csoIndex=le(header+4);reader.csoAlign=header[21];reader.csoSize=std::uint64_t(le(header+8))|(std::uint64_t(le(header+12))<<32);
            require(reader.csoIndex>=24 && reader.csoIndex<=4096 && reader.csoSize>=2048 && reader.csoSize%2048==0 && reader.csoSize<=64ULL*1024*1024*1024 && reader.csoIndex+(reader.csoSize/2048+1)*4<=fs::file_size(path),"Invalid CSO index");reader.track.frames=reader.csoSize/2048;
        }else if(extension==".pbp" && system=="psp"){} // PSP identity comes from the clear PARAM.SFO.
        else if(extension==".cdi" && system=="dreamcast")openCdi(reader,path);
        else if(extension==".pbp" && system=="psx")openPbp(reader);
        else throw std::runtime_error("Unsupported disc image format");
    }
    std::string serial,region;
    if(system=="psp")serial=extension==".pbp"?pspPbpSerial(reader):pspSerial(reader);
    else if(system=="psx")serial=psxSerial(reader);
    else{
        const auto boot=reader.sector(0);
        if(system=="dreamcast"){
            require(std::memcmp(boot.data(),"SEGA SEGAKATANA",14)==0,"Dreamcast boot signature missing");serial=trim(std::string(reinterpret_cast<const char*>(boot.data()+0x40),10));
            const auto areas=trim(std::string(reinterpret_cast<const char*>(boot.data()+0x30),8));
            region=areas=="E"?"Europe":areas=="U"?"USA":areas=="J"?"Japan":"";
        }else if(system=="saturn"){
            require(std::memcmp(boot.data(),"SEGA SEGASATURN",15)==0,"Saturn boot signature missing");serial=trim(std::string(reinterpret_cast<const char*>(boot.data()+0x20),10));
            const auto areas=trim(std::string(reinterpret_cast<const char*>(boot.data()+0x40),10));region=areas=="E"?"Europe":areas=="U"?"USA":areas=="J"?"Japan":"";
        }else if(system=="segacd"){
            require(std::memcmp(boot.data(),"SEGADISCSYSTEM",13)==0,"Mega CD boot signature missing");serial=trim(std::string(reinterpret_cast<const char*>(boot.data()+0x180),14));
            if(serial.rfind("GM ",0)==0 || serial.rfind("AI ",0)==0)serial=trim(serial.substr(3));
            if(serial.size()>3 && serial[serial.size()-3]=='-')serial.resize(serial.size()-3);
            serial=trim(serial);
        }else throw std::runtime_error("Unknown disc system");
        require(!serial.empty() && serial.size()<=20,"Missing disc product number");
        for(unsigned char c:serial)require(std::isalnum(c) || c=='-' || c=='_',"Invalid disc product number");
    }
    std::sort(reader.files.begin(),reader.files.end());reader.files.erase(std::unique(reader.files.begin(),reader.files.end()),reader.files.end());
    return {serial,region,reader.track.frames*(system=="psp"?2048:2352),std::move(reader.files)};
}

DiscTrackIdentity identifyNeoCdTrack(const fs::path& requested,const std::function<bool()>& cancelled){
    Reader reader;reader.cancelled=cancelled;const auto path=fs::canonical(requested);
    reader.files.push_back(path);
    if(ext(path)==".cue")openCue(reader,path,"neogeocd");
    else if(ext(path)==".chd")openChd(reader,path,"neogeocd");
    else throw std::runtime_error("Neo Geo CD identification requires CUE or CHD");
    require(reader.track.stride==2352 && reader.track.frames<=400000,"Neo Geo CD needs a bounded raw data track");
    const auto size=reader.track.frames*2352;
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> digest(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    require(digest && EVP_DigestInit_ex(digest.get(),EVP_sha1(),nullptr)==1,"Cannot initialize disc hash");
    std::array<unsigned char,65536> buffer{};
    if(!reader.chd){
        for(std::uint64_t offset=0;offset<size;){
            const auto count=static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(),size-offset));
            reader.bytes(reader.track.offset+offset,buffer.data(),count);
            require(EVP_DigestUpdate(digest.get(),buffer.data(),count)==1,"Cannot hash disc track");offset+=count;
        }
    }else{
        for(std::uint64_t frame=0;frame<reader.track.frames;++frame){
            reader.check();std::uint64_t source=(reader.track.offset+frame)*reader.unit;std::size_t copied=0;
            while(copied<2352){
                const auto number=source/reader.hunk.size();require(number<=UINT32_MAX,"CHD hunk overflow");
                if(reader.loaded!=number){require(chd_read(reader.chd,number,reader.hunk.data())==CHDERR_NONE,"CHD decompression failed");reader.loaded=number;}
                const auto offset=source%reader.hunk.size();const auto count=std::min<std::size_t>(2352-copied,reader.hunk.size()-offset);
                std::memcpy(buffer.data()+copied,reader.hunk.data()+offset,count);source+=count;copied+=count;
            }
            require(EVP_DigestUpdate(digest.get(),buffer.data(),2352)==1,"Cannot hash disc track");
        }
    }
    unsigned char bytes[20];unsigned length=0;require(EVP_DigestFinal_ex(digest.get(),bytes,&length)==1 && length==20,"Cannot finalize disc hash");
    std::string hash;constexpr char hex[]="0123456789abcdef";
    for(auto byte:bytes){hash+=hex[byte>>4];hash+=hex[byte&15];}
    return {hash,size,std::move(reader.files)};
}
