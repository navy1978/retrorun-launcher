#include "LogReader.h"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cstdint>
#include <fcntl.h>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#ifdef __linux__
#include <dlfcn.h>
#endif

namespace {
// Drop terminal escape sequences/control bytes; SDL receives printable UTF-8.
std::string printable(const std::string& input) {
    std::string out;out.reserve(input.size());
    for(std::size_t i=0;i<input.size();) {
        const auto c=static_cast<unsigned char>(input[i]);
        if(c==27) {
            ++i;
            if(i<input.size() && input[i]=='[') {
                ++i;while(i<input.size()) {const auto end=input[i++];if(end>='@' && end<='~')break;}
            }
            continue;
        }
        if(c<32 || c==127) {if(c=='\n')out+='\n';else if(c=='\t')out+="    ";++i;continue;}
        const std::size_t n=c<128?1:c>=0xc2 && c<=0xdf?2:c>=0xe0 && c<=0xef?3:c>=0xf0 && c<=0xf4?4:0;
        bool valid=n && i+n<=input.size();
        for(std::size_t j=1;valid && j<n;++j)valid=(static_cast<unsigned char>(input[i+j])&0xc0)==0x80;
        if(valid && n>=3) {
            const auto second=static_cast<unsigned char>(input[i+1]);
            valid=!(c==0xe0 && second<0xa0) && !(c==0xed && second>=0xa0) &&
                  !(c==0xf0 && second<0x90) && !(c==0xf4 && second>=0x90);
        }
        if(valid){out.append(input,i,n);i+=n;}else{out+='?';++i;}
    }
    return out;
}
}

struct LogReader::State {
    bool system=false;
    std::filesystem::path file;
    int fd=-1;
    dev_t device{};ino_t inode{};
    off_t begin=0,end=0,size=0;
    std::string failure,first,last;
#ifdef __linux__
    void* library=nullptr;
    struct Journal;
    Journal* journal=nullptr;
    int (*open)(Journal**,int)=nullptr;
    void (*close)(Journal*)=nullptr;
    int (*previous)(Journal*)=nullptr;
    int (*next)(Journal*)=nullptr;
    int (*tail)(Journal*)=nullptr;
    int (*seek)(Journal*,const char*)=nullptr;
    int (*cursor)(Journal*,char**)=nullptr;
    int (*data)(Journal*,const char*,const void**,std::size_t*)=nullptr;
    int (*match)(Journal*,const void*,std::size_t)=nullptr;
    int (*threshold)(Journal*,std::size_t)=nullptr;
    int (*time)(Journal*,std::uint64_t*)=nullptr;
#endif
    ~State(){
        if(fd>=0)::close(fd);
#ifdef __linux__
        if(journal)close(journal);
        if(library)dlclose(library);
#endif
    }
};

LogReader::LogReader()=default;
LogReader::~LogReader()=default;
void LogReader::close(){state_.reset();}
void LogReader::openFile(const std::filesystem::path& path){close();state_=std::make_unique<State>();state_->file=path;}
void LogReader::openSystem(){
    close();state_=std::make_unique<State>();auto& s=*state_;s.system=true;
#ifdef __linux__
    s.library=dlopen("libsystemd.so.0",RTLD_NOW|RTLD_LOCAL);
    if(!s.library){s.failure="System journal is unavailable on this platform";return;}
#define JOURNAL_SYMBOL(member,name) s.member=reinterpret_cast<decltype(s.member)>(dlsym(s.library,name)); if(!s.member){s.failure="System journal is unavailable on this platform";return;}
    JOURNAL_SYMBOL(open,"sd_journal_open")
    JOURNAL_SYMBOL(close,"sd_journal_close")
    JOURNAL_SYMBOL(previous,"sd_journal_previous")
    JOURNAL_SYMBOL(next,"sd_journal_next")
    JOURNAL_SYMBOL(tail,"sd_journal_seek_tail")
    JOURNAL_SYMBOL(seek,"sd_journal_seek_cursor")
    JOURNAL_SYMBOL(cursor,"sd_journal_get_cursor")
    JOURNAL_SYMBOL(data,"sd_journal_get_data")
    JOURNAL_SYMBOL(match,"sd_journal_add_match")
    JOURNAL_SYMBOL(threshold,"sd_journal_set_data_threshold")
    JOURNAL_SYMBOL(time,"sd_journal_get_realtime_usec")
#undef JOURNAL_SYMBOL
    const int result=s.open(&s.journal,1); // SD_JOURNAL_LOCAL_ONLY, verified against OS sd-journal.h.
    if(result<0){s.failure="Cannot open system journal";return;}
    std::ifstream boot("/proc/sys/kernel/random/boot_id");std::string id;std::getline(boot,id);
    id.erase(std::remove(id.begin(),id.end(),'-'),id.end());
    if(id.size()!=32 || id.find_first_not_of("0123456789abcdef")!=std::string::npos){s.failure="Cannot identify current boot";return;}
    const auto filter="_BOOT_ID="+id;
    if(s.match(s.journal,filter.c_str(),filter.size())<0 || s.threshold(s.journal,4096)<0)
        s.failure="Cannot read system journal";
#else
    s.failure="System journal is unavailable on this platform";
#endif
}
LogPage LogReader::latest(){return read(0);}
LogPage LogReader::older(){return read(-1);}
LogPage LogReader::newer(){return read(1);}
LogPage LogReader::read(int direction){
    LogPage page;if(!state_){page.error="No log selected";return page;}auto& s=*state_;
    if(!s.failure.empty()){page.error=s.failure;return page;}
    if(!s.system){
        // Reopen on rotation. Never block on a FIFO/device/symlink masquerading as a log.
        struct stat current{};
        if(lstat(s.file.c_str(),&current)!=0 || !S_ISREG(current.st_mode)){page.error="Game log is not available yet";return page;}
        if(s.fd<0 || s.device!=current.st_dev || s.inode!=current.st_ino){
            if(s.fd>=0)::close(s.fd);
            s.fd=::open(s.file.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_NOFOLLOW);
            if(s.fd<0){page.error="Cannot open game log";return page;}
            struct stat actual{};
            if(fstat(s.fd,&actual)!=0 || !S_ISREG(actual.st_mode)){page.error="Cannot open game log";return page;}
            s.device=actual.st_dev;s.inode=actual.st_ino;direction=0;current=actual;
        }
        if(current.st_size<s.size)direction=0;
        s.size=current.st_size;
        off_t end=direction==0?s.size:direction<0?s.begin:std::min(s.size,s.end+static_cast<off_t>(pageBytes));
        off_t begin=std::max<off_t>(0,end-static_cast<off_t>(pageBytes));
        std::string raw(static_cast<std::size_t>(end-begin),'\0');std::size_t used=0;
        while(used<raw.size()){
            const auto n=pread(s.fd,raw.data()+used,raw.size()-used,begin+used);
            if(n<0 && errno==EINTR)continue;
            if(n<0){page.error="Cannot read game log";return page;}if(!n)break;used+=n;
        }
        raw.resize(used);end=begin+used;
        std::size_t align=0;while(align<raw.size() && align<3 && (static_cast<unsigned char>(raw[align])&0xc0)==0x80)++align;
        s.begin=begin+align;s.end=end;
        page.text=printable(raw.substr(align));page.older=s.begin>0;page.newer=s.end<s.size;return page;
    }
#ifdef __linux__
    if(direction==0 || s.first.empty() || s.last.empty()) {
        if(s.tail(s.journal)<0){page.error="Cannot read system journal";return page;}direction=-1;
    }else{
        const auto& anchor=direction<0?s.first:s.last;
        // seek_cursor positions before the requested entry; next lands on it.
        if(s.seek(s.journal,anchor.c_str())<0 || s.next(s.journal)<=0){page.error="System journal changed; refresh the log";return page;}
    }
    std::vector<std::pair<std::string,std::string>> entries;
    std::size_t bytes=0;
    for(unsigned count=0;count<128 && bytes<pageBytes;++count){
        const int result=direction<0?s.previous(s.journal):s.next(s.journal);
        if(result<0){page.error="Cannot read system journal";return page;}if(!result)break;
        const void* data=nullptr;std::size_t length=0;
        std::string message;
        if(s.data(s.journal,"MESSAGE",&data,&length)>=0 && length>=8)
            message.assign(static_cast<const char*>(data)+8,std::min<std::size_t>(length-8,4096));
        if(message.size()>pageBytes-bytes)message.resize(pageBytes-bytes);
        std::uint64_t usec=0;char stamp[16]{};std::tm tm{};
        if(s.time(s.journal,&usec)>=0){const std::time_t seconds=usec/1000000;if(localtime_r(&seconds,&tm))std::strftime(stamp,sizeof(stamp),"%H:%M:%S",&tm);}
        if(*stamp)message=std::string(stamp)+" "+message;
        char* cursor=nullptr;
        if(s.cursor(s.journal,&cursor)<0 || !cursor){page.error="Cannot read system journal cursor";return page;}
        entries.emplace_back(cursor,printable(message));std::free(cursor);bytes+=message.size();
    }
    if(direction<0)std::reverse(entries.begin(),entries.end());
    if(entries.empty())return page;
    s.first=entries.front().first;s.last=entries.back().first;
    for(const auto& entry:entries){page.text+=entry.second;page.text+='\n';}
    if(s.seek(s.journal,s.first.c_str())>=0 && s.next(s.journal)>0)page.older=s.previous(s.journal)>0;
    if(s.seek(s.journal,s.last.c_str())>=0 && s.next(s.journal)>0)page.newer=s.next(s.journal)>0;
#endif
    return page;
}
