#include "ZipIdentity.h"
#include "NesPayload.h"
#include "../../third_party/minizip/unzip.h"
#include <openssl/evp.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace {
constexpr std::uint64_t maxBytes=512ULL*1024*1024;
void check(const ScrapeCancelled& cancelled) {
    if(cancelled && cancelled()) throw std::runtime_error("Scrape cancelled");
}
std::string lower(std::string text) {
    for(auto& c:text)c=std::tolower(static_cast<unsigned char>(c));
    return text;
}
struct ZipCloser { void operator()(void* file) const {if(file)unzClose(file);} };
struct Digest {
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> context{EVP_MD_CTX_new(),EVP_MD_CTX_free};
    Digest(){if(!context || EVP_DigestInit_ex(context.get(),EVP_sha1(),nullptr)!=1)throw std::runtime_error("Cannot initialize ZIP ROM hash");}
    void update(const void* data,std::size_t size){if(EVP_DigestUpdate(context.get(),data,size)!=1)throw std::runtime_error("ZIP ROM hashing failed");}
    std::string finish(){
        unsigned char bytes[20];unsigned size=0;
        if(EVP_DigestFinal_ex(context.get(),bytes,&size)!=1 || size!=20)throw std::runtime_error("ZIP ROM hashing failed");
        constexpr char hex[]="0123456789abcdef";std::string out;out.reserve(40);
        for(auto b:bytes){out+=hex[b>>4];out+=hex[b&15];}return out;
    }
};
}

ZipIdentity identifyZipRom(const std::filesystem::path& path,
    const std::vector<std::string>& extensions,bool nes,const ScrapeCancelled& cancelled,bool snes)
{
    check(cancelled);
    std::unique_ptr<void,ZipCloser> zip(unzOpen64(path.c_str()));
    if(!zip)throw std::runtime_error("Cannot open ZIP ROM");
    unz_global_info64 global{};
    if(unzGetGlobalInfo64(zip.get(),&global)!=UNZ_OK || !global.number_entry || global.number_entry>65536)
        throw std::runtime_error("Invalid or oversized ZIP directory");
    unz64_file_pos position{};ZipIdentity identity;
    int status=unzGoToFirstFile(zip.get());
    for(ZPOS64_T i=0;i<global.number_entry;++i){
        check(cancelled);
        unz_file_info64 info{};
        if(status!=UNZ_OK || unzGetCurrentFileInfo64(zip.get(),&info,nullptr,0,nullptr,0,nullptr,0)!=UNZ_OK ||
            !info.size_filename || info.size_filename>4096)throw std::runtime_error("Invalid ZIP member");
        std::array<char,4097> buffer{};
        if(unzGetCurrentFileInfo64(zip.get(),&info,buffer.data(),buffer.size(),nullptr,0,nullptr,0)!=UNZ_OK ||
            std::strlen(buffer.data())!=info.size_filename)throw std::runtime_error("Invalid ZIP filename");
        const std::string name(buffer.data());
        const auto basename=std::filesystem::path(name).filename().string();
        const auto extension=lower(std::filesystem::path(name).extension().string());
        bool matches=false;
        for(const auto& ext:extensions)if(extension!=".zip" && extension==lower(ext))matches=true;
        if(matches && !basename.empty() && basename.front()!='.' && name.rfind("__MACOSX/",0)!=0){
            if(!identity.member.empty())throw std::runtime_error("ZIP contains multiple compatible ROMs");
            if(name.front()=='/' || name.find('\\')!=std::string::npos || name.find(':')!=std::string::npos)
                throw std::runtime_error("Unsafe ZIP member path");
            for(const auto& part:std::filesystem::path(name))if(part=="..")throw std::runtime_error("Unsafe ZIP member path");
            if((info.flag&1) || !info.uncompressed_size || info.uncompressed_size>maxBytes ||
                (info.compression_method!=0 && info.compression_method!=Z_DEFLATED))
                throw std::runtime_error("Encrypted, empty, oversized or unsupported ZIP ROM");
            identity.member=name;identity.size=info.uncompressed_size;
            if(unzGetFilePos64(zip.get(),&position)!=UNZ_OK)throw std::runtime_error("Cannot locate ZIP ROM");
        }
        if(i+1<global.number_entry)status=unzGoToNextFile(zip.get());
    }
    if(identity.member.empty())throw std::runtime_error("ZIP has no ROM with a recognized extension");
    if(unzGoToFilePos64(zip.get(),&position)!=UNZ_OK || unzOpenCurrentFile(zip.get())!=UNZ_OK)
        throw std::runtime_error("Cannot read ZIP ROM");
    Digest full;
    std::unique_ptr<Digest> payload;
    const bool snesPayload=snes && snesHeadered(identity.size);
    if(nes || snesPayload)payload=std::make_unique<Digest>();
    std::array<unsigned char,16> header{};
    std::array<unsigned char,65536> buffer{};
    std::uint64_t total=0;int bytes=0;
    while(true){
        check(cancelled);
        bytes=unzReadCurrentFile(zip.get(),buffer.data(),buffer.size());
        if(bytes<=0)break;
        const auto count=static_cast<std::size_t>(bytes);
        if(count>identity.size-total)throw std::runtime_error("ZIP ROM exceeds declared size");
        full.update(buffer.data(),count);
        const auto skip=total<16?std::min<std::size_t>(count,16-total):0;
        if(skip)std::memcpy(header.data()+total,buffer.data(),skip);
        const auto payloadSkip=snesPayload && total<SnesCopierHeader?
            std::min<std::size_t>(count,SnesCopierHeader-total):skip*(nes?1:0);
        if(payload && count>payloadSkip)payload->update(buffer.data()+payloadSkip,count-payloadSkip);
        total+=count;
    }
    if(bytes<0 || total!=identity.size || unzCloseCurrentFile(zip.get())!=UNZ_OK)
        throw std::runtime_error("ZIP ROM data/CRC verification failed");
    check(cancelled);
    identity.sha1=full.finish();
    if(snesPayload)identity.snesPayloadSha1=payload->finish();
    else if(payload && completeNesPayload(header,total))identity.nesPayloadSha1=payload->finish();
    return identity;
}

// Inspect only the bounded directory. Native arcade packages are never extracted
// or reduced to one member; this does not assert that the emulation set is complete.
void validateNativeZip(const std::filesystem::path& path,const ScrapeCancelled& cancelled){
    check(cancelled);std::unique_ptr<void,ZipCloser> zip(unzOpen64(path.c_str()));
    unz_global_info64 global{};
    if(!zip || unzGetGlobalInfo64(zip.get(),&global)!=UNZ_OK || !global.number_entry || global.number_entry>65536)
        throw std::runtime_error("Invalid native ZIP directory");
    int status=unzGoToFirstFile(zip.get());bool file=false;
    for(ZPOS64_T i=0;i<global.number_entry;++i){
        check(cancelled);unz_file_info64 info{};std::array<char,4097> name{};
        if(status!=UNZ_OK || unzGetCurrentFileInfo64(zip.get(),&info,name.data(),name.size(),nullptr,0,nullptr,0)!=UNZ_OK ||
           !info.size_filename || info.size_filename>4096 || std::strlen(name.data())!=info.size_filename || (info.flag&1))
            throw std::runtime_error("Invalid native ZIP member");
        if(name[info.size_filename-1]!='/' && info.uncompressed_size)file=true;
        if(i+1<global.number_entry)status=unzGoToNextFile(zip.get());
    }
    if(!file)throw std::runtime_error("Empty native ZIP package");
}
