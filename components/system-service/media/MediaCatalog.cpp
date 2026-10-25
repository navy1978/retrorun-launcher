#include "MediaStore.h"
#include "../SafeText.h"
#include <fstream>
#include <stdexcept>
namespace media {namespace fs=std::filesystem;namespace {
[[noreturn]] void fail(const char* s){throw std::runtime_error(s);}
std::string read(const fs::path& path,std::size_t max){std::ifstream in(path,std::ios::binary|std::ios::ate);const auto n=in.tellg();if(!in || n<0 || std::uint64_t(n)>max)fail("Invalid playlist cache");std::string data(static_cast<std::size_t>(n),'\0');in.seekg(0);if(!in.read(data.data(),data.size()))fail("Cannot read playlist cache");return data;}
}
Playlist readCatalog(const fs::path& path){const auto data=read(path,96*1024*1024);std::size_t at=8;const bool metadata=data.substr(0,8)=="RRMEDIA2";if(!metadata && data.substr(0,8)!="RRMEDIA1")fail("Invalid playlist cache");auto num=[&](){if(at+4>data.size())fail("Invalid playlist cache");std::uint32_t n=0;for(int i=0;i<4;++i)n|=std::uint32_t(static_cast<unsigned char>(data[at++]))<<(8*i);return n;};auto str=[&](){auto n=num();if(n>8192 || n>data.size()-at)fail("Invalid playlist cache");auto s=data.substr(at,n);at+=n;return service_text::validUtf8(s)?s:std::string("Unavailable");};Playlist p;auto groups=num(),entries=num();if(groups>500001 || entries>500000)fail("Playlist cache is too large");for(unsigned i=0;i<groups;++i)p.groups.push_back({str(),{}});for(unsigned i=0;i<entries;++i){auto name=str(),url=str();auto g=num();if(g>=groups)fail("Invalid playlist group");p.groups[g].entries.push_back(p.entries.size());p.entries.push_back({std::move(name),std::move(url),g,MediaType::Unknown});if(metadata){p.entries.back().tvgId=str();p.entries.back().tvgName=str();p.entries.back().tvgLogo=str();}}if(at!=data.size())fail("Invalid playlist cache");return p;}
}
