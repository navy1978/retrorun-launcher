// On-demand worker only. No SDL, core loading, extraction, networking or ROM writes.
#include <pugixml.hpp>
#include "config/config_file.h"
#include "CoreRules.h"
#include <archive.h>
#include <archive_entry.h>
#include <openssl/evp.h>
#include <zlib.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <vector>
#include <array>
#include <algorithm>
#include <memory>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>
#include <sys/resource.h>
#include <unistd.h>
namespace fs=std::filesystem;
namespace {
constexpr std::uint64_t limit=2ULL*1024*1024*1024;
std::string stamp(const fs::path& path){
    struct stat s{};if(stat(path.c_str(),&s)){
        if(errno!=ENOENT && errno!=ENOTDIR)throw std::runtime_error("Cannot inspect "+path.string());
        return path.string()+":missing\n";
    }
#ifdef __APPLE__
    const auto m=s.st_mtimespec,c=s.st_ctimespec;
#else
    const auto m=s.st_mtim,c=s.st_ctim;
#endif
    return path.string()+":"+std::to_string(s.st_dev)+":"+std::to_string(s.st_ino)+":"+std::to_string(s.st_size)+":"+std::to_string(m.tv_sec)+":"+std::to_string(m.tv_nsec)+":"+std::to_string(c.tv_sec)+":"+std::to_string(c.tv_nsec)+"\n";
}
std::string hex(const unsigned char* bytes,unsigned size){
    constexpr char digits[]="0123456789abcdef";std::string value;
    for(unsigned i=0;i<size;++i){value+=digits[bytes[i]>>4];value+=digits[bytes[i]&15];}return value;
}
std::string digest(const std::string& text,bool file=false){
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    if(!ctx || EVP_DigestInit_ex(ctx.get(),EVP_sha256(),nullptr)!=1)throw std::runtime_error("Hash unavailable");
    if(file){std::ifstream input(text,std::ios::binary);if(!input)throw std::runtime_error("Cannot hash file");std::array<char,65536> bytes;std::uint64_t count=0;
        while(input){input.read(bytes.data(),bytes.size());const auto size=input.gcount();count+=size;if(count>256ULL*1024*1024)throw std::runtime_error("Hash size limit");EVP_DigestUpdate(ctx.get(),bytes.data(),size);}if(!input.eof())throw std::runtime_error("Cannot read file");
    }else EVP_DigestUpdate(ctx.get(),text.data(),text.size());
    unsigned char bytes[32];unsigned size=0;if(EVP_DigestFinal_ex(ctx.get(),bytes,&size)!=1)throw std::runtime_error("Hash failed");return hex(bytes,size);
}
bool load(pugi::xml_document& doc,const fs::path& file,std::uintmax_t maximum){
    std::error_code ec;return fs::is_regular_file(file,ec) && fs::file_size(file,ec)<=maximum && !ec && doc.load_file(file.c_str());
}
void save(const pugi::xml_document& doc,const fs::path& file){
    std::error_code ec;fs::create_directories(file.parent_path(),ec);if(ec)return;
    std::string temporary=file.string()+".XXXXXX";int fd=mkstemp(temporary.data());if(fd<0)return;
    std::ostringstream out;doc.save(out,"",pugi::format_raw);const auto text=out.str();std::size_t written=0;
    while(written<text.size()){const auto n=write(fd,text.data()+written,text.size()-written);if(n<0 && errno==EINTR)continue;if(n<=0)break;written+=n;}
    const bool good=written==text.size() && fsync(fd)==0;close(fd);
    if(!good || rename(temporary.c_str(),file.c_str()))unlink(temporary.c_str());
}
std::string fileHash(const fs::path& file,const fs::path& cache){
    const auto signature=stamp(file);pugi::xml_document old;const auto path=cache/("hash-"+digest(file.string())+".xml");
    if(load(old,path,4096) && signature==old.child("hash").attribute("stamp").value()){
        const std::string h=old.child("hash").attribute("value").value();if(h.size()==64)return h;
    }
    const auto hash=digest(file.string(),true);if(stamp(file)!=signature)throw std::runtime_error("File changed during hashing");
    pugi::xml_document doc;auto h=doc.append_child("hash");h.append_attribute("stamp")=signature.c_str();h.append_attribute("value")=hash.c_str();save(doc,path);return hash;
}
bool safe(const std::string& name){return !name.empty() && name.size()<=128 && name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.+-")==std::string::npos && name!="." && name!="..";}
struct Set {std::string name,description,parent,biosParent;bool bios=false;std::vector<std::string> disks;struct Rom{std::string name,merge,bios;std::uint64_t bytes=0;std::uint32_t crc=0;bool reliable=false,optional=false;};std::vector<Rom> roms;};
struct Index {
    pugi::xml_document document;fs::path data;std::map<std::string,pugi::xml_node> entries;
    Set get(const std::string& name){
        const auto found=entries.find(name);if(found==entries.end())throw std::runtime_error("Set or dependency is absent from matched DAT: "+name);
        const auto node=found->second;const auto offset=node.attribute("offset").as_ullong(),bytes=node.attribute("bytes").as_ullong();
        if(!bytes || bytes>1024*1024 || offset>256ULL*1024*1024 || offset+bytes>fs::file_size(data))throw std::runtime_error("Invalid DAT index range");
        std::ifstream input(data,std::ios::binary);input.seekg(offset);std::string text(bytes,'\0');input.read(text.data(),bytes);
        pugi::xml_document doc;if(!input || !doc.load_buffer(text.data(),text.size()))throw std::runtime_error("Invalid DAT record");
        const auto game=doc.child("game");if(name!=game.attribute("name").value())throw std::runtime_error("DAT index mismatch");
        Set set;set.name=name;set.description=game.attribute("description").value();set.parent=game.attribute("cloneof").value();set.biosParent=game.attribute("romof").value();set.bios=std::string(game.attribute("bios").value())=="yes";for(auto disk:game.children("disk")){
            if(std::string(disk.attribute("optional").value())=="yes" || std::string(disk.attribute("status").value())=="nodump")continue;
            const std::string name=disk.attribute("name").value();if(!safe(name) || set.disks.size()>=32)throw std::runtime_error("Unsupported CHD dependency path");set.disks.push_back(name);
        }
        for(const auto& id:{set.parent,set.biosParent})if(!id.empty() && !safe(id))throw std::runtime_error("Invalid DAT dependency ID");
        for(auto item:game.children("rom")){
            if(set.roms.size()>=4096)throw std::runtime_error("DAT ROM count limit");Set::Rom rom;rom.name=item.attribute("name").value();rom.merge=item.attribute("merge").value();rom.bios=item.attribute("bios").value();rom.bytes=item.attribute("size").as_ullong();
            const std::string crc=item.attribute("crc").value();rom.reliable=rom.bytes && crc.size()==8 && crc.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos && std::string(item.attribute("status").value())!="nodump";
            if(rom.reliable)rom.crc=std::stoul(crc,nullptr,16);rom.optional=std::string(item.attribute("optional").value())=="yes" || std::string(item.attribute("status").value())=="nodump";
            set.roms.push_back(std::move(rom));
        }return set;
    }
};
using Key=std::pair<std::uint64_t,std::uint32_t>;
struct Contents{std::set<Key> keys;};
void readArchive(const fs::path& path,Contents& result,std::uint64_t& decoded,const std::chrono::steady_clock::time_point& started){
    std::unique_ptr<archive,decltype(&archive_read_free)> reader(archive_read_new(),archive_read_free);
    archive_read_support_format_zip(reader.get());archive_read_support_format_7zip(reader.get());archive_read_support_filter_none(reader.get());
    if(archive_read_open_filename(reader.get(),path.c_str(),65536)!=ARCHIVE_OK){
        const int error=archive_errno(reader.get());
        if(error==ENOMEM || error==ENOTSUP || error==ENOSYS)throw std::runtime_error("Archive resource or support limit reached");
        throw std::runtime_error("Cannot open archive: "+path.string());
    }
    archive_entry* entry=nullptr;unsigned entries=0;int status;
    while((status=archive_read_next_header(reader.get(),&entry))==ARCHIVE_OK){
        if(++entries>65536)throw std::runtime_error("Archive entry limit");
        if(archive_entry_filetype(entry)!=AE_IFREG){archive_read_data_skip(reader.get());continue;}
        if(archive_entry_is_encrypted(entry)>0)throw std::runtime_error("Encrypted archive validation unavailable");
        const char* filename=archive_entry_pathname(entry);if(!filename || std::strlen(filename)>4096)throw std::runtime_error("Invalid member name");
        const auto size=archive_entry_size(entry);if(size<0 || static_cast<std::uint64_t>(size)>limit)throw std::runtime_error("Member size limit");
        std::array<unsigned char,65536> block;std::uint64_t bytes=0;uLong crc=crc32(0L,Z_NULL,0);la_ssize_t n;
        while((n=archive_read_data(reader.get(),block.data(),block.size()))>0){
            bytes+=n;decoded+=n;if(decoded>limit || std::chrono::steady_clock::now()-started>std::chrono::seconds(20))throw std::runtime_error("Validation work limit reached");crc=crc32(crc,block.data(),n);
        }
        if(n<0 && (archive_errno(reader.get())==ENOMEM || archive_errno(reader.get())==ENOTSUP || archive_errno(reader.get())==ENOSYS))throw std::runtime_error("Decoder resource or support limit reached");
        if(n<0 || bytes!=static_cast<std::uint64_t>(size))throw std::runtime_error("Corrupt archive data: "+path.string());
        result.keys.emplace(bytes,static_cast<std::uint32_t>(crc));
    }
    if(status!=ARCHIVE_EOF){
        const int error=archive_errno(reader.get());
        if(status==ARCHIVE_WARN || error==ENOMEM || error==ENOTSUP || error==ENOSYS)throw std::runtime_error("Archive warning or resource limit makes validation unavailable");
        throw std::runtime_error("Corrupt archive directory: "+path.string());
    }
}
void result(pugi::xml_node out,const char* status,const char* kind,const std::string& text){out.remove_attribute("status");out.remove_attribute("kind");while(out.child("message"))out.remove_child("message");out.append_attribute("status")=status;out.append_attribute("kind")=kind;out.append_child("message").text().set(text.c_str());}
void check(pugi::xml_node out,const std::map<std::string,std::string>& args){
    const fs::path core=fs::absolute(args.at("--core")),rom=fs::absolute(args.at("--rom")),bios=fs::absolute(args.at("--bios")),cache=args.at("--cache");
    const auto coreName=core.filename().string();const auto rules=CoreRules::forCore(coreName);const auto began=std::chrono::steady_clock::now();
    auto extension=rom.extension().string();for(auto& c:extension)if(c>='A' && c<='Z')c+='a'-'A';
    if(extension!=".zip" && !(rules.sevenZip && extension==".7z"))throw std::runtime_error("Selected content format cannot be validated for this core");
    std::string configurationStamp;
    if(args.count("--config") && !args.at("--config").empty()){
        const fs::path configuration=args.at("--config");if(fs::file_size(configuration)>1024*1024)throw std::runtime_error("Configuration size limit");
        configurationStamp=stamp(configuration);std::ifstream input(configuration);const auto values=rr::config::parse(input).values;
        const auto warning=rules.unsupportedConfiguration(values);if(!warning.empty())throw std::runtime_error(warning);
    }
    fs::path bundle=core.string()+".arcade";std::error_code ec;if(!fs::is_directory(bundle,ec))bundle=fs::path(args.at("--catalog"))/coreName;
    Index index;index.data=bundle/"records.bin";const auto metadata=bundle/"index.xml";
    if(!load(index.document,metadata,8*1024*1024))throw std::runtime_error("Matching official DAT index is missing or unreadable");
    const auto header=index.document.child("arcadeDat");
    if(std::string(header.attribute("version").value())!="1" || coreName!=header.attribute("core").value() || !*header.attribute("revision").value() || !*header.attribute("source").value())throw std::runtime_error("DAT format or provenance is unsupported");
    for(const auto* field:{"coreSha256","datSha256","dataSha256"}){
        const std::string value=header.attribute(field).value();if(value.size()!=64 || value.find_first_not_of("0123456789abcdef")!=std::string::npos)throw std::runtime_error("DAT digest metadata is invalid");
    }
    out.append_attribute("core")=coreName.c_str();out.append_attribute("revision")=header.attribute("revision").value();
    if(fileHash(core,cache)!=header.attribute("coreSha256").value())throw std::runtime_error("DAT does not match the installed core build");
    if(fileHash(index.data,cache)!=header.attribute("dataSha256").value())throw std::runtime_error("DAT record checksum mismatch");
    for(auto entry:header.children("set")){
        const std::string name=entry.attribute("name").value();if(!safe(name) || index.entries.size()>=50000 || !index.entries.emplace(name,entry).second)throw std::runtime_error("Invalid DAT index");
    }
    const auto name=rom.stem().string();if(!safe(name))throw std::runtime_error("Content name is not a DAT set ID");
    Set game=index.get(name);std::map<std::string,Set> family;family.emplace(name,game);
    std::vector<std::string> pending{name};
    for(std::size_t i=0;i<pending.size();++i){
        const auto item=family.at(pending[i]);for(const auto& dependency:{item.parent,item.biosParent})if(!dependency.empty() && !family.count(dependency)){
            if(family.size()>=32)throw std::runtime_error("DAT dependency depth limit");family.emplace(dependency,index.get(dependency));pending.push_back(dependency);
        }
    }
    std::vector<fs::path> candidates{rom};
    const auto add=[&](const fs::path& p){if(std::find(candidates.begin(),candidates.end(),p)==candidates.end())candidates.push_back(p);};
    for(const auto& id:pending){
        const auto& item=family.at(id);if(id==name && !rules.systemArchives)continue;
        for(const auto* suffix:{".zip",".7z"}){if(!rules.sevenZip && std::string(suffix)==".7z")continue;if(id!=name)add(rom.parent_path()/(id+suffix));
            for(const auto& root:rules.systemRoots(bios))add(root/(id+suffix));
        }
    }
    std::vector<std::vector<fs::path>> disks;
    for(const auto& disk:game.disks){std::vector<fs::path> locations;for(const auto& id:pending){auto path=rom.parent_path()/id/(disk+".chd");locations.push_back(path);add(path);}disks.push_back(std::move(locations));}
    std::string signature="arcade-check-v1\n"+configurationStamp+stamp(core)+stamp(metadata)+stamp(index.data);
    for(const auto& path:candidates)signature+=stamp(path);
    const auto fingerprint=digest(signature);const auto cacheFile=cache/("set-"+digest(core.string()+"\n"+rom.string()+"\n"+bios.string())+".xml");pugi::xml_document old;
    if(load(old,cacheFile,65536) && fingerprint==old.child("arcadeCheck").attribute("fingerprint").value()){
        const auto previous=old.child("arcadeCheck");const std::string status=previous.attribute("status").value();if(status=="ok" || status=="issue" || status=="unavailable"){
            for(auto a:previous.attributes()){auto target=out.attribute(a.name());if(!target)target=out.append_attribute(a.name());target=a.value();}out.append_attribute("cached")=true;
            auto bytes=out.attribute("decodedBytes");if(!bytes)bytes=out.append_attribute("decodedBytes");bytes="0";
            auto elapsed=out.attribute("elapsedMs");if(!elapsed)elapsed=out.append_attribute("elapsedMs");elapsed=std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-began).count()).c_str();
            out.append_copy(previous.child("message"));return;
        }
    }
    Contents contents;std::uint64_t decoded=0;std::vector<std::string> damaged;const auto started=std::chrono::steady_clock::now();
    for(const auto& path:candidates){if(path.extension()==".chd" || !fs::is_regular_file(path))continue;const auto before=stamp(path);try{readArchive(path,contents,decoded,started);}catch(const std::exception& e){damaged.push_back(e.what());if(path==rom){const std::string error=e.what();const bool bounded=error.find("limit")!=std::string::npos || error.find("unavailable")!=std::string::npos || stamp(path)!=before || access(path.c_str(),R_OK)!=0;result(out,bounded?"unavailable":"issue",bounded?"unavailable":"invalid",error);return;}}}
    std::map<std::string,std::vector<Set::Rom>> missingBios,missingParent;std::vector<Set::Rom> missingOwn;bool incomplete=!game.disks.empty();unsigned reliable=0;
    std::map<std::string,std::vector<Set::Rom>> variants;
    for(const auto& r:game.roms){
        if(r.optional)continue;if(!r.reliable){incomplete=true;continue;}++reliable;
        if(!r.bios.empty()){variants[r.bios].push_back(r);continue;}
        if(contents.keys.count({r.bytes,r.crc}))continue;
        std::string owner;
        for(const auto& id:pending)if(id!=name)for(const auto& shared:family.at(id).roms)if(shared.reliable && shared.bytes==r.bytes && shared.crc==r.crc){if(owner.empty() || family.at(id).bios)owner=id;}
        if(owner.empty())missingOwn.push_back(r);else if(family.at(owner).bios)missingBios[owner].push_back(r);else missingParent[owner].push_back(r);
    }
    if(!variants.empty()){
        bool complete=false,any=false;
        for(const auto& [id,roms]:variants){bool present=true;for(const auto& r:roms){const bool found=contents.keys.count({r.bytes,r.crc});any|=found;present&=found;}complete|=present;}
        if(!complete){if(any)incomplete=true;else{
            std::string owner=game.biosParent;for(const auto& id:pending)if(family.at(id).bios){owner=id;break;}
            if(owner.empty())incomplete=true;else missingBios[owner].push_back(variants.begin()->second.front());
        }}
    }
    // FBNeo's DAT includes alternate BIOS revisions without optional flags.
    // Never demand every revision. Partial evidence is explicitly inconclusive.
    if(rules.implicitBiosAlternatives)for(auto it=missingBios.begin();it!=missingBios.end();){
        bool any=false;for(const auto& r:family.at(it->first).roms)any|=r.reliable && contents.keys.count({r.bytes,r.crc});
        if(any){incomplete=true;it=missingBios.erase(it);}else ++it;
    }
    std::ostringstream message;std::string kind;
    for(std::size_t i=0;i<disks.size();++i){bool found=false;for(const auto& path:disks[i])found|=fs::is_regular_file(path);
        if(!found){kind="data";message<<"Missing CHD data: "<<game.disks[i]<<".chd\nExpected under "<<rom.parent_path().string()<<"/"<<name<<"/ (or a DAT parent directory).\n";}
    }
    if(!missingOwn.empty()){kind="invalid";message<<"Invalid or incompatible ROM set: "<<game.description<<"\nROM contents do not match the installed core's DAT.\n";for(std::size_t i=0;i<std::min<std::size_t>(missingOwn.size(),8);++i)message<<missingOwn[i].name<<" ("<<missingOwn[i].bytes<<" bytes, CRC "<<std::hex<<missingOwn[i].crc<<std::dec<<")\n";}
    const auto archivePresent=[&](const std::string& id){for(const auto& p:candidates)if(p.stem()==id && fs::is_regular_file(p))return true;return false;};
    for(const auto& [id,items]:missingBios){if(archivePresent(id)){kind="invalid";message<<"Invalid or incompatible BIOS contents in "<<id<<".zip; no required CRC matches.\n";continue;}if(kind.empty())kind="bios";message<<"Missing BIOS data: "<<id<<".zip ("<<family.at(id).description<<")\nPlace compatible BIOS data in "<<rom.parent_path().string();for(const auto& root:rules.systemRoots(bios))message<<" or "<<root.string();message<<".\n";}
    for(const auto& [id,items]:missingParent){if(archivePresent(id)){kind="invalid";message<<"Invalid or incompatible parent contents in "<<id<<".zip.\n";continue;}if(kind.empty())kind="parent";message<<"Missing parent ROM data: "<<id<<".zip\nPlace the matching parent beside the game in "<<rom.parent_path().string()<<", or use a full non-merged set.\n";}
    if(!damaged.empty() && (!missingBios.empty() || !missingParent.empty() || !missingOwn.empty())){result(out,"unavailable","unavailable","A candidate dependency archive could not be read; absence cannot be established.\n"+damaged.front());return;}
    if(!kind.empty())result(out,"issue",kind.c_str(),message.str());
    else if(incomplete || !reliable)result(out,"unavailable","unavailable","Validation is incomplete: this DAT contains BIOS alternatives, unknown checksums or CHD data that cannot be conclusively verified.");
    else result(out,"ok","none","Required ROM data matches the installed core's DAT.");
    std::string after="arcade-check-v1\n"+configurationStamp+stamp(core)+stamp(metadata)+stamp(index.data);for(const auto& path:candidates)after+=stamp(path);
    if(signature!=after){while(out.first_attribute())out.remove_attribute(out.first_attribute());while(out.first_child())out.remove_child(out.first_child());result(out,"unavailable","unavailable","ROM, BIOS, core or DAT changed during validation; retry launch.");return;}
    out.append_attribute("fingerprint")=fingerprint.c_str();out.append_attribute("decodedBytes")=std::to_string(decoded).c_str();out.append_attribute("elapsedMs")=std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-began).count()).c_str();
    pugi::xml_document saved;saved.append_copy(out);save(saved,cacheFile);
    // Bounded maintenance outside rendering. Hash cache is per resource; result cache is limited.
    std::error_code cleanupError;std::vector<fs::directory_entry> cached;
    for(fs::directory_iterator it(cache,cleanupError),end;!cleanupError && it!=end;it.increment(cleanupError))if(it->path().filename().string().rfind("set-",0)==0)cached.push_back(*it);
    if(cached.size()>256){std::sort(cached.begin(),cached.end(),[](const auto& a,const auto& b){std::error_code e1,e2;return a.last_write_time(e1)<b.last_write_time(e2);});for(std::size_t i=0;i<cached.size()-256;++i)fs::remove(cached[i].path(),cleanupError);}
}
}
int main(int argc,char** argv){
    // Limits belong only to this short-lived worker, never to the launcher/core.
    const rlimit memory{192ULL*1024*1024,192ULL*1024*1024};setrlimit(RLIMIT_AS,&memory);
    const rlimit cpu{25,26};setrlimit(RLIMIT_CPU,&cpu);
    pugi::xml_document document;auto out=document.append_child("arcadeCheck");
    try{
        std::map<std::string,std::string> args;for(int i=1;i+1<argc;i+=2)if(!args.emplace(argv[i],argv[i+1]).second)throw std::runtime_error("Duplicate checker argument");
        for(const auto* key:{"--core","--rom","--bios","--cache","--catalog"})if(!args.count(key))throw std::runtime_error("Missing checker argument");
        check(out,args);
    }catch(const std::exception& e){result(out,"unavailable","unavailable",e.what());}
    std::cerr<<"Arcade validation: "<<out.attribute("status").value()<<" / "<<out.attribute("kind").value()<<": "<<out.child_value("message")<<'\n';document.save(std::cout,"",pugi::format_raw);return 0;
}
