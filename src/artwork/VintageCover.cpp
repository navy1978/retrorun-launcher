#include "VintageCover.h"
#include "ui/FileImage.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <list>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace vintage {
namespace fs=std::filesystem;
Surface own(SDL_Surface* s){return Surface(s,SDL_FreeSurface);}
std::uint64_t hash(const std::string& bytes){std::uint64_t h=UINT64_C(14695981039346656037);for(unsigned char c:bytes){h^=c;h*=UINT64_C(1099511628211);}return h;}
std::string digest(const std::string& s){std::ostringstream o;o<<std::hex<<std::setfill('0')<<std::setw(16)<<hash(s);return o.str();}
std::string fields(const std::vector<std::string>& parts){std::string s="rr-cover-v1";for(const auto& p:parts){s+=':';s+=std::to_string(p.size());s+=':';s+=p;}return s;}
std::string normalize(std::string s){
    std::string out;bool space=false;
    for(unsigned char c:s){if(c==' '||c=='\t'||c=='\r'||c=='\n'){space=!out.empty();continue;}if(space)out+=' ';space=false;out+=c>='A'&&c<='Z'?char(c+32):char(c);}return out;
}
std::string title(const std::string& name,const std::string& path,const std::string& unknown){
    const auto bounded=[](const std::string& text){std::size_t end=std::min<std::size_t>(4096,text.size());if(end<text.size())while(end && (static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;return text.substr(0,end);};
    if(!normalize(name).empty())return bounded(name);
    const auto stem=fs::path(path).stem().string();return !normalize(stem).empty()?bounded(stem):unknown;
}
fs::path cacheDirectory(){
    if(const auto* x=std::getenv("XDG_CACHE_HOME");x && fs::path(x).is_absolute())return fs::path(x)/"retrorun-launcher/covers";
    if(const auto* x=std::getenv("HOME");x && fs::path(x).is_absolute())return fs::path(x)/".cache/retrorun-launcher/covers";
    return {};
}
std::string Request::identity()const{return fields({system,root,relative});}
Style style(const Request& r){
    const auto seed=fields({normalize(r.system),normalize(r.title)});
    const auto field=[&](const char* domain){return hash(fields({seed,domain}));};
    return {unsigned(field("sticker")%12+1),unsigned(field("palette")%16),
            (int(field("sticker-angle")%801)-400)/100.0,(int(field("title-angle")%401)-200)/100.0};
}
namespace {
// SDL_image PNG/JPEG decoders use call-local state. Each composition owns an
// independent FreeType library and face; no global SDL_ttf state is used. Serializing
// CPU jobs also protects this module when batch and UI are used in one process.
std::mutex cpuMutex;
struct FileLock { int fd=-1; ~FileLock(){if(fd>=0)close(fd);} bool lock(const fs::path& p){fd=open(p.c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);if(fd<0)return false;
    for(int attempt=0;attempt<400;++attempt){if(!flock(fd,LOCK_EX|LOCK_NB))return true;if(errno!=EWOULDBLOCK && errno!=EAGAIN)return false;std::this_thread::sleep_for(std::chrono::milliseconds(5));}return false;} };
std::string fingerprint(const fs::path& p){
    if(p.empty())return "absent";
    struct stat st{};if(stat(p.c_str(),&st) || !S_ISREG(st.st_mode) || st.st_size>16*1024*1024)return "missing";
    // Worker-owned, bounded memoization; stat is per job, digest only on change.
    static std::map<std::string,std::pair<std::string,std::string>> memo;
    const auto stamp=std::to_string(st.st_size)+":"+std::to_string(static_cast<long long>(fs::last_write_time(p).time_since_epoch().count()));
    const auto found=memo.find(p.string());if(found!=memo.end() && found->second.first==stamp)return found->second.second;
    std::ifstream f(p,std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(f)),{});
    const auto value=digest(bytes);if(memo.size()>256)memo.clear();memo[p.string()]={stamp,value};return value;
}
Request dimensions(Request r,bool publish=false){
    if(r.cache.empty())return r;
    const auto file=r.cache/("shape-"+digest(fields({r.system,r.root}))+".txt");
    std::error_code error;
    const bool bounded=fs::is_regular_file(fs::symlink_status(file,error)) && fs::file_size(file,error)<=64 && !error;
    std::ifstream in;if(bounded)in.open(file);int version=0,w=0,h=0;
    if(in>>version>>w>>h && version==1 && w>=64 && h>=64 && w<=512 && h<=512){r.width=w;r.height=h;r.referenceKnown=true;return r;}
    if(publish && r.referenceKnown){
        auto name=file.string()+".tmp.XXXXXX";const int fd=mkstemp(name.data());
        if(fd>=0){const auto bytes="1 "+std::to_string(r.width)+" "+std::to_string(r.height)+"\n";const auto n=write(fd,bytes.data(),bytes.size());close(fd);std::error_code ec;if(n==static_cast<ssize_t>(bytes.size()))fs::rename(name,file,ec);fs::remove(name,ec);}
    }
    return r;
}
fs::path sticker(const Request& r){std::ostringstream o;o<<"no-cover-"<<std::setw(2)<<std::setfill('0')<<style(r).sticker<<".png";return r.resources/o.str();}
Surface rgba(SDL_Surface* s){auto in=own(s);return s?own(SDL_ConvertSurfaceFormat(s,SDL_PIXELFORMAT_RGBA32,0)):Surface{};}
SDL_Rect ink(SDL_Surface* s){
    if(!s)return {};int l=s->w,t=s->h,r=-1,b=-1;
    for(int y=0;y<s->h;++y)for(int x=0;x<s->w;++x)if(static_cast<Uint8*>(s->pixels)[y*s->pitch+x*4+3]>0){l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);}
    return r<l?SDL_Rect{}:SDL_Rect{l,t,r-l+1,b-t+1};
}
void paste(SDL_Surface* dest,SDL_Surface* src,SDL_Rect area,double degrees=0){
    if(!src || area.w<=0 || area.h<=0)return;
    const auto crop=ink(src);if(!crop.w||!crop.h)return;
    const double angle=degrees*3.141592653589793/180,cs=std::cos(angle),sn=std::sin(angle);
    const double scale=std::min(area.w/(std::abs(cs)*crop.w+std::abs(sn)*crop.h),area.h/(std::abs(sn)*crop.w+std::abs(cs)*crop.h));
    // Inverse nearest sampling is bounded to the destination region, with
    // explicit straight-alpha blend onto the opaque cover (no SDL renderer).
    for(int y=area.y;y<area.y+area.h;++y)for(int x=area.x;x<area.x+area.w;++x){
        if(x<0||y<0||x>=dest->w||y>=dest->h)continue;
        const double dx=x+0.5-(area.x+area.w/2.0),dy=y+0.5-(area.y+area.h/2.0);
        const int sx=int(std::floor((dx*cs+dy*sn)/scale+crop.w/2.0))+crop.x;
        const int sy=int(std::floor((-dx*sn+dy*cs)/scale+crop.h/2.0))+crop.y;
        if(sx<crop.x||sx>=crop.x+crop.w||sy<crop.y||sy>=crop.y+crop.h)continue;
        auto* d=static_cast<Uint8*>(dest->pixels)+y*dest->pitch+x*4;
        auto* s=static_cast<Uint8*>(src->pixels)+sy*src->pitch+sx*4;
        for(int c=0;c<3;++c)d[c]=Uint8((unsigned(s[c])*s[3]+unsigned(d[c])*(255-s[3])+127)/255);d[3]=255;
    }
}
std::size_t previous(const std::string& s,std::size_t pos){if(!pos)return 0;--pos;while(pos && (static_cast<unsigned char>(s[pos])&0xc0)==0x80)--pos;return pos;}
struct Font {
    FT_Library library=nullptr;FT_Face face=nullptr;int height=0;
    Font(const fs::path& file,int size){
        if(!FT_Init_FreeType(&library) && !FT_New_Face(library,file.c_str(),0,&face))setSize(size);
    }
    ~Font(){if(face)FT_Done_Face(face);if(library)FT_Done_FreeType(library);}
    bool setSize(int size){if(!face || FT_Set_Pixel_Sizes(face,0,size))return false;height=size+2;return true;}
    static std::vector<unsigned long> codepoints(const std::string& text){
        std::vector<unsigned long> out;
        for(std::size_t i=0;i<text.size();){unsigned char c=text[i++];unsigned long cp=c;unsigned n=0;
            if(c>=0xc2 && c<=0xdf){cp=c&31;n=1;}else if(c>=0xe0 && c<=0xef){cp=c&15;n=2;}else if(c>=0xf0 && c<=0xf4){cp=c&7;n=3;}else if(c>=128)cp=0xfffd;
            for(unsigned j=0;j<n;++j){if(i>=text.size() || (static_cast<unsigned char>(text[i])&0xc0)!=0x80){cp=0xfffd;break;}cp=(cp<<6)|(static_cast<unsigned char>(text[i++])&63);}
            if(cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff))cp=0xfffd;out.push_back(cp);
        }return out;
    }
    int width(const std::string& text){int w=0;if(face)for(auto cp:codepoints(text))if(!FT_Load_Char(face,cp,FT_LOAD_DEFAULT))w+=int(face->glyph->advance.x>>6);return w;}
    void draw(SDL_Surface* out,const std::string& text,int x,int top){
        if(!face)return;const int baseline=top+int(face->size->metrics.ascender>>6);
        for(auto cp:codepoints(text)){
            if(FT_Load_Char(face,cp,FT_LOAD_RENDER))continue;const auto g=face->glyph;const auto& bitmap=g->bitmap;
            for(unsigned y=0;y<bitmap.rows;++y)for(unsigned col=0;col<bitmap.width;++col){
                const int dx=x+g->bitmap_left+int(col),dy=baseline-g->bitmap_top+int(y);
                if(dx<0||dy<0||dx>=out->w||dy>=out->h)continue;
                const unsigned alpha=bitmap.pixel_mode==FT_PIXEL_MODE_GRAY?bitmap.buffer[int(y)*bitmap.pitch+col]:0;
                auto* d=static_cast<Uint8*>(out->pixels)+dy*out->pitch+dx*4;
                constexpr unsigned color[3]={44,42,39};for(int c=0;c<3;++c)d[c]=Uint8((color[c]*alpha+unsigned(d[c])*(255-alpha)+127)/255);
                d[3]=Uint8(alpha+unsigned(d[3])*(255-alpha)/255);
            }x+=int(g->advance.x>>6);
        }
    }
};
std::vector<std::string> fontWrap(const std::string& text,Font& font,int width){
    std::vector<std::string> lines;std::string line;std::size_t i=0;
    while(i<text.size()){
        std::size_t end=i+1;while(end<text.size() && (static_cast<unsigned char>(text[end])&0xc0)==0x80)++end;
        const auto next=text.substr(i,end-i);
        if(next=="\n"){lines.push_back(line);line.clear();}
        else if(!line.empty() && font.width(line+next)>width){
            const auto space=line.find_last_of(' ');
            if(space!=std::string::npos && space>0){lines.push_back(line.substr(0,space));line.erase(0,space+1);line+=next;}
            else {lines.push_back(line);line=next;}
        }else line+=next;
        i=end;if(lines.size()>2){if(!line.empty())lines.push_back(line);return lines;}
    }
    if(!line.empty())lines.push_back(line);return lines;
}
Surface label(const Request& r,int width,int height,const std::string& text,bool paper){
    auto result=own(SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_RGBA32));if(!result)return {};
    SDL_FillRect(result.get(),nullptr,SDL_MapRGBA(result->format,244,234,208,paper?255:0));
    const int initial=paper?std::clamp(height/3,32,64):32, minimum=paper?std::max(28,initial-8):28;
    Font font(r.font,initial);if(!font.face)return result;std::vector<std::string> lines;
    for(int size=initial;size>=minimum;--size){font.setSize(size);lines=fontWrap(text,font,width-16);if(lines.size()<=2 && int(lines.size())*font.height<=height-4)break;}
    // Shallow covers have room for one readable line instead of clipped text.
    const auto allowed=std::max(1,std::min(2,(height-4)/std::max(1,font.height)));
    if(int(lines.size())>allowed){lines.resize(allowed);auto& last=lines.back();const std::string dots="…";while(!last.empty() && font.width(last+dots)>width-16)last.resize(previous(last,last.size()));last+=dots;}
    const int top=std::max(0,(height-int(lines.size())*font.height)/2);
    for(std::size_t i=0;i<lines.size();++i)font.draw(result.get(),lines[i],(width-font.width(lines[i]))/2,top+int(i)*font.height);
    return result;
}
Surface renderUnlocked(const Request& r){
    if(r.width<64||r.height<64||r.width>512||r.height>512)return {};
    const auto look=style(r);
    constexpr std::array<SDL_Color,16> palette{{
        {42,111,135,255},{185,67,86,255},{85,103,179,255},{201,104,51,255},
        {51,130,103,255},{144,76,151,255},{38,126,150,255},{202,135,50,255},
        {106,76,174,255},{64,139,92,255},{184,76,113,255},{62,97,163,255},
        {164,81,56,255},{37,133,126,255},{173,69,126,255},{79,110,154,255}
    }};
    auto out=own(SDL_CreateRGBSurfaceWithFormat(0,r.width,r.height,32,SDL_PIXELFORMAT_RGBA32));if(!out)return {};
    const auto c=palette[look.color];SDL_FillRect(out.get(),nullptr,SDL_MapRGBA(out->format,c.r,c.g,c.b,255));
    const auto region=[&](double x,double y,double w,double h){return SDL_Rect{int(x*r.width),int(y*r.height),int(w*r.width),int(h*r.height)};};
    auto logo=rgba(readFileImage(r.logo));
    // Theme logos retain their alpha; never add a contrasting backing strip.
    if(logo)paste(out.get(),logo.get(),region(.10,.07,.80,.15));
    else {auto text=label(r,int(r.width*.80),int(r.height*.15),r.systemName.empty()?r.system:r.systemName,false);paste(out.get(),text.get(),region(.10,.07,.80,.15));}
    auto caption=label(r,int(r.width*.86),int(r.height*.40),r.title,true);
    paste(out.get(),caption.get(),region(.07,.28,.86,.40),look.titleAngle);
    auto decal=rgba(readFileImage(sticker(r)));if(!decal)return {};
    paste(out.get(),decal.get(),region(.21,.75,.58,.18),look.stickerAngle);
    return out;
}
void trim(const fs::path& directory,const fs::path& keep){
    // At most once per minute per process, outside rendering. 64 MiB disk LRU.
    static auto last=std::chrono::steady_clock::time_point{};
    const auto now=std::chrono::steady_clock::now();if(now-last<std::chrono::minutes(1))return;last=now;
    struct File{fs::path p;fs::file_time_type time;std::uintmax_t size;};std::vector<File> files;std::uintmax_t total=0;
    std::error_code ec;for(fs::directory_iterator it(directory,ec),end;!ec && it!=end;it.increment(ec)){
        const auto p=it->path();const auto name=p.filename().string();
        if(name.size()!=20 || p.extension()!=".png" || name.find_first_not_of("0123456789abcdef")!=16 || !it->is_regular_file(ec))continue;
        const auto size=it->file_size(ec);if(ec)break;total+=size;files.push_back({p,it->last_write_time(ec),size});
    }
    std::sort(files.begin(),files.end(),[](const auto& a,const auto& b){return a.time<b.time;});
    for(const auto& f:files){if(total<=64*1024*1024)break;if(f.p==keep)continue;if(fs::remove(f.p,ec))total-=f.size;}
}
}
static std::string keyUnlocked(const Request& r){
    // Called under cpuMutex by production code; public for deterministic probes.
    return digest(fields({"generator-"+std::to_string(r.generatorVersion)+"-palette-2",r.identity(),r.system,r.systemName,r.title,
        "freetype-"+std::to_string(FREETYPE_MAJOR)+"."+std::to_string(FREETYPE_MINOR)+"."+std::to_string(FREETYPE_PATCH),
        std::to_string(r.width),std::to_string(r.height),fingerprint(r.resources/"manifest.json"),fingerprint(sticker(r)),fingerprint(r.font),fingerprint(r.logo)}));
}
std::string key(const Request& r){std::lock_guard<std::mutex> lock(cpuMutex);return keyUnlocked(r);}
Surface render(const Request& r){std::lock_guard<std::mutex> lock(cpuMutex);return renderUnlocked(r);}
Result compose(const Request& requested,bool allowGeneration){
    std::lock_guard<std::mutex> cpu(cpuMutex);Result result;auto r=requested;
    const auto useShape=[&](SDL_Surface* image){
        const double ratio=double(image->w)/image->h;r.width=ratio>=1?384:std::max(64,int(384*ratio));r.height=ratio<=1?384:std::max(64,int(384/ratio));r.referenceKnown=true;
    };
    if(!r.original.empty()){
        struct stat st{};errno=0;
        if(stat(r.original.c_str(),&st))result.originalState=errno==ENOENT||errno==ENOTDIR?Result::OriginalState::Missing:Result::OriginalState::Transient;
        else {result.surface=rgba(readFileImage(r.original));result.originalState=result.surface?Result::OriginalState::Valid:Result::OriginalState::Corrupt;}
        if(result.surface){
            useShape(result.surface.get());
            try{if(!r.cache.empty()){fs::create_directories(r.cache);FileLock shapeLock;if(shapeLock.lock(r.cache/".compose.lock"))r=dimensions(r,true);}}catch(...){}
            result.referenceSize={r.width,r.height};result.referenceKnown=r.referenceKnown;
            // Decode/resize on this worker only; do not upload multi-megapixel originals.
            if(result.surface->w>512 || result.surface->h>512){
                const double scale=512.0/std::max(result.surface->w,result.surface->h);
                auto reduced=own(SDL_CreateRGBSurfaceWithFormat(0,std::max(1,int(result.surface->w*scale)),std::max(1,int(result.surface->h*scale)),32,SDL_PIXELFORMAT_RGBA32));
                if(reduced){SDL_SetSurfaceBlendMode(result.surface.get(),SDL_BLENDMODE_NONE);if(!SDL_BlitScaled(result.surface.get(),nullptr,reduced.get(),nullptr))result.surface=std::move(reduced);}
            }
            result.key="original:"+r.original+":"+fingerprint(r.original);return result;
        }
    }
    r=dimensions(r);
    if(!r.referenceKnown)for(std::size_t i=0;i<r.referenceImages.size() && i<8;++i){
        auto reference=own(readFileImage(r.referenceImages[i]));if(reference){useShape(reference.get());break;}
    }
    result.generated=true;FileLock lock;bool writable=false;
    try {
        if(allowGeneration && !r.cache.empty()){fs::create_directories(r.cache);writable=lock.lock(r.cache/".compose.lock");}
        r=dimensions(r,writable);result.referenceSize={r.width,r.height};result.referenceKnown=r.referenceKnown;result.key=keyUnlocked(r);
        if(!r.cache.empty())result.png=r.cache/(result.key+".png");
        if(!result.png.empty()){
            result.surface=rgba(readFileImage(result.png));
            if(result.surface && (result.surface->w!=r.width || result.surface->h!=r.height))result.surface.reset();
            if(result.surface){if(allowGeneration){std::error_code ec;fs::last_write_time(result.png,fs::file_time_type::clock::now(),ec);}return result;}
            if(writable){std::error_code ec;fs::remove(result.png,ec);}
        }
        if(!allowGeneration)return result;
        if(!r.cache.empty() && !writable)throw std::runtime_error("cache lock/write unavailable");
        result.surface=renderUnlocked(r);result.composed=bool(result.surface);
        if(result.surface && writable){
            auto name=result.png.string()+".tmp.XXXXXX";int fd=mkstemp(name.data());
            if(fd<0)throw std::runtime_error("cannot stage PNG");close(fd);
            struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove(p,ec);}} cleanup{name};
            if(IMG_SavePNG(result.surface.get(),name.c_str()))throw std::runtime_error("cannot write PNG");
            fs::rename(name,result.png);trim(r.cache,result.png);
        }
    }catch(const std::exception& e){
        if(!allowGeneration)return result;
        static auto last=std::chrono::steady_clock::time_point{};auto now=std::chrono::steady_clock::now();
        if(now-last>std::chrono::seconds(30)){std::cerr<<"Vintage cover cache unavailable: "<<e.what()<<'\n';last=now;}
        if(result.key.empty()){r=dimensions(r);result.key=keyUnlocked(r);}
        if(!result.surface){result.surface=renderUnlocked(r);result.composed=bool(result.surface);}result.png.clear();
    }
    return result;
}
struct Worker::Impl {
    mutable std::mutex mutex;std::condition_variable cv;bool stopping=false,pending=false,activeProbed=false;Uint32 wakeEvent=0;
    Request next;std::string activeIdentity;std::uint64_t epoch=0,activeEpoch=0,activeTicket=0;std::uint64_t serial=0,nextTicket=0,doneTicket=0;std::chrono::steady_clock::time_point due,generateAfter;Result done;
    struct Entry{std::string request, fingerprint;Result result;std::size_t bytes;std::chrono::steady_clock::time_point time;};std::list<Entry> lru;
    Statistics stats;std::thread thread;
    Impl():thread([this]{run();}){}
    void wake(){if(wakeEvent && wakeEvent!=Uint32(-1)){SDL_Event event{};event.type=wakeEvent;SDL_PushEvent(&event);}}
    void run(){
        std::unique_lock<std::mutex> lock(mutex);
        while(!stopping){
            cv.wait(lock,[&]{return stopping||pending;});if(stopping)break;
            if(cv.wait_until(lock,due,[&]{return stopping || !pending || std::chrono::steady_clock::now()>=due;} ) && stopping)break;
            if(!pending || std::chrono::steady_clock::now()<due)continue;
            auto r=next;const auto generationDeadline=generateAfter;activeProbed=false;const auto ticket=nextTicket;const auto ticketEpoch=epoch;activeEpoch=epoch;activeTicket=ticket;activeIdentity=fields({r.identity(),r.title,r.original,r.resources.string(),r.font.string(),r.logo.string(),std::to_string(r.width),std::to_string(r.height),std::to_string(r.generatorVersion)});pending=false;stats.queued=0;++stats.jobs;
            const auto start=std::chrono::steady_clock::now();lock.unlock();Result result;std::string signature;bool reused=false;auto cachedSince=start;
            const auto dependencies=[&]{
                std::lock_guard<std::mutex> cpu(cpuMutex);
                const auto effective=dimensions(r);const auto k=keyUnlocked(effective);struct stat st{};const auto file=r.cache/(k+".png");
                const auto state=!r.cache.empty() && !stat(file.c_str(),&st)?std::to_string(st.st_size)+":"+std::to_string(static_cast<long long>(fs::last_write_time(file).time_since_epoch().count())):"absent";
                return fields({k,fingerprint(r.original),state});
            };
            try{
                signature=dependencies();lock.lock();
                for(auto& entry:lru)if(entry.request==activeIdentity && entry.fingerprint==signature && start-entry.time<std::chrono::seconds(60)){result=entry.result;reused=true;cachedSince=entry.time;++stats.cacheHits;break;}
                lock.unlock();
                if(!reused){
                    result=compose(r,false); // Disk/original lookup has no debounce and no write lock.
                    if(!result.surface){
                        lock.lock();activeProbed=true;if(activeTicket==serial)wake();
                        cv.wait_until(lock,generationDeadline,[&]{return stopping || activeTicket!=serial || ticketEpoch!=epoch;});
                        const bool current=!stopping && activeTicket==serial && ticketEpoch==epoch;lock.unlock();
                        if(current)result=compose(r,true);
                    }
                    signature=dependencies();
                }
            }catch(const std::exception& e){std::cerr<<"Vintage cover job failed: "<<e.what()<<'\n';}
            lock.lock();stats.lastMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            if(!reused && result.composed && result.surface)++stats.renders;
            if(result.originalState==Result::OriginalState::Transient)for(const auto& entry:lru)if(entry.request==activeIdentity && entry.result.surface && !entry.result.generated){result=entry.result;break;}
            const auto bytes=result.surface?std::size_t(result.surface->pitch)*result.surface->h:0;
            if(ticketEpoch==epoch){
                for(auto it=lru.begin();it!=lru.end();)if(it->request==activeIdentity){stats.bytes-=it->bytes;it=lru.erase(it);}else ++it;
                while(!lru.empty() && (stats.bytes+bytes>8*1024*1024 || lru.size()>=64)){stats.bytes-=lru.back().bytes;lru.pop_back();}
                if(bytes<=8*1024*1024){lru.push_front({fields({r.identity(),r.title,r.original,r.resources.string(),r.font.string(),r.logo.string(),std::to_string(r.width),std::to_string(r.height),std::to_string(r.generatorVersion)}),signature,result,bytes,cachedSince});stats.bytes+=bytes;}
            }
            activeProbed=true;
            if(activeTicket==serial){done=std::move(result);doneTicket=activeTicket;wake();}else ++stats.stale;
            activeIdentity.clear();
        }
    }
};
Worker::Worker():impl_(new Impl){}Worker::~Worker(){stop();}
std::uint64_t Worker::request(Request r,unsigned delay){
    auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);++p.stats.requests;const auto ticket=++p.serial;
    const auto identity=fields({r.identity(),r.title,r.original,r.resources.string(),r.font.string(),r.logo.string(),std::to_string(r.width),std::to_string(r.height),std::to_string(r.generatorVersion)});
    const auto now=std::chrono::steady_clock::now();
    if(p.activeIdentity==identity && p.activeEpoch==p.epoch){p.activeTicket=ticket;p.pending=false;p.stats.queued=0;return ticket;}
    for(auto it=p.lru.begin();it!=p.lru.end();++it)if(it->request==identity && now-it->time<std::chrono::seconds(delay?60:2)){
        p.done=it->result;p.doneTicket=ticket;++p.stats.cacheHits;p.pending=false;p.stats.queued=0;p.lru.splice(p.lru.begin(),p.lru,it);p.cv.notify_one();return ticket;
    }
    p.next=std::move(r);p.nextTicket=ticket;p.due=now;p.generateAfter=now+std::chrono::milliseconds(delay);p.pending=true;p.stats.queued=1;p.cv.notify_one();return ticket;
}
bool Worker::take(std::uint64_t ticket,Result& result){auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);if(p.doneTicket!=ticket)return false;result=p.done;return true;}
bool Worker::lookupPending(std::uint64_t ticket)const{auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);if(p.doneTicket==ticket)return false;if(p.activeTicket==ticket && p.activeEpoch==p.epoch)return !p.activeProbed;return p.pending && p.nextTicket==ticket;}
void Worker::setWakeEvent(Uint32 event){std::lock_guard<std::mutex> lock(impl_->mutex);impl_->wakeEvent=event;}
Statistics Worker::statistics()const{std::lock_guard<std::mutex> lock(impl_->mutex);return impl_->stats;}
void Worker::invalidate(){auto& p=*impl_;std::lock_guard<std::mutex> lock(p.mutex);++p.serial;++p.epoch;p.pending=false;p.doneTicket=0;p.lru.clear();p.stats.bytes=0;p.stats.queued=0;p.cv.notify_one();}
void Worker::stop(){if(!impl_)return;{std::lock_guard<std::mutex> lock(impl_->mutex);impl_->stopping=true;impl_->pending=false;impl_->cv.notify_one();}if(impl_->thread.joinable())impl_->thread.join();}
Worker& worker(){static Worker instance;return instance;}
}
