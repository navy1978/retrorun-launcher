#include "LibretroScraper.h"
#include "RdbReader.h"
#include "MetadataIndex.h"
#include "DiscIdentity.h"
#include "NesPayload.h"
#include "ZipIdentity.h"
#include "ArtworkNames.h"
#include "catalog/SystemCatalog.h"
#include <iostream>
#include <chrono>
#include "library/RomScanner.h"
#include <curl/curl.h>
#include <openssl/evp.h>
#include <pugixml.hpp>
#include <array>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <memory>
#include <set>
#include <cctype>
#include <limits>
#include <stdexcept>
#include <sys/file.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>

namespace {
namespace fs = std::filesystem;
bool isZipArchive(const fs::path& path) {
    auto extension=path.extension().string();
    for(auto& c:extension)c=std::tolower(static_cast<unsigned char>(c));
    return extension==".zip";
}
void checkCancellation(const ScrapeCancelled& cancelled) {
    if (cancelled && cancelled()) throw std::runtime_error("Scrape cancelled");
}
std::string encode(const std::string& text) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string result;
    for (unsigned char c : text) {
        if ((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-' || c=='_' || c=='.' || c=='~') result += c;
        else { result += '%'; result += digits[c>>4]; result += digits[c&15]; }
    }
    return result;
}
fs::path selectedRom(const System& system,const fs::path& config,const fs::path& requested) {
    const auto root=fs::absolute(RomScanner::resolveRomPath(system,config)).lexically_normal();
    const auto path=fs::absolute(requested.is_absolute()?requested:root/requested).lexically_normal();
    auto extension=path.extension().string();for(auto& c:extension)c=std::tolower(static_cast<unsigned char>(c));
    bool allowed=false;for(auto value:system.extensions){for(auto& c:value)c=std::tolower(static_cast<unsigned char>(c));if(value==extension)allowed=true;}
    const auto relative=path.lexically_relative(root);
    const auto* profile=catalogSystem(system.name);
    const bool nested=profile && profile->disc;
    if(relative.empty() || *relative.begin()==".." || (!nested && path.parent_path()!=root) || !allowed || !fs::is_regular_file(path))throw std::runtime_error("Selected ROM is outside this system or unsupported");
    return path;
}
std::string databaseName(const std::string& system) {
    if (const auto* entry=catalogSystem(system)) return std::string(entry->database);
    throw std::runtime_error("System is not in the reviewed scraper catalog");
}
struct TemporaryFile {
    fs::path path; int fd = -1;
    explicit TemporaryFile(const fs::path& target) {
        std::string name = target.string()+".tmp.XXXXXX";
        fd = mkstemp(name.data());
        if (fd < 0) throw std::runtime_error("Cannot create scraper temporary file");
        path = name;
    }
    ~TemporaryFile() { if (fd >= 0) close(fd); if (!path.empty()) { std::error_code ec; fs::remove(path,ec); } }
    void commit(const fs::path& target) {
        if (fsync(fd) != 0) throw std::runtime_error("Cannot sync scraper output");
        fs::rename(path,target); path.clear();
    }
};
struct Download {
    int fd; std::size_t total = 0, limit; const ScrapeCancelled* cancelled;
};
size_t writeDownload(char* data, size_t size, size_t count, void* pointer) {
    auto& out = *static_cast<Download*>(pointer);
    if (size && count > SIZE_MAX/size) return 0;
    const auto bytes = size*count;
    if (bytes > out.limit-out.total) return 0;
    std::size_t offset = 0;
    while (offset < bytes) {
        const auto n = write(out.fd,data+offset,bytes-offset);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        offset += static_cast<std::size_t>(n);
    }
    out.total += bytes;
    return bytes;
}
int transferProgress(void* pointer, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto* cancelled = static_cast<const ScrapeCancelled*>(pointer);
    return *cancelled && (*cancelled)() ? 1 : 0;
}
bool validPng(const fs::path& path) {
    std::ifstream in(path,std::ios::binary); std::array<unsigned char,24> head{};
    if (!in.read(reinterpret_cast<char*>(head.data()),head.size())) return false;
    const unsigned char magic[] = {137,80,78,71,13,10,26,10};
    if (std::memcmp(head.data(),magic,8) || std::memcmp(head.data()+12,"IHDR",4)) return false;
    auto number = [&](int offset) { std::uint32_t value = 0; for (int i=0;i<4;++i) value=(value<<8)|head[offset+i]; return value; };
    const auto w = number(16), h = number(20);
    return w && h && w<=2048 && h<=2048;
}
void set(pugi::xml_node node, const char* key, const std::string& value) {
    if (value.empty()) return;
    auto child = node.child(key); if (!child) child = node.append_child(key);
    child.text().set(value.c_str());
}
}

namespace {
std::string romRangeSha1(const fs::path& path, std::uint64_t offset,
                        std::uint64_t length, const ScrapeCancelled& cancelled)
{
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    if (!context || EVP_DigestInit_ex(context.get(),EVP_sha1(),nullptr) != 1) throw std::runtime_error("Cannot initialize ROM hash");
    std::ifstream input(path,std::ios::binary);
    if (!input) throw std::runtime_error("Cannot read ROM");
    input.seekg(static_cast<std::streamoff>(offset));
    if (!input) throw std::runtime_error("Cannot seek ROM");
    std::array<char,65536> buffer{};
    checkCancellation(cancelled);
    while (length) {
        checkCancellation(cancelled);
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(length,buffer.size()));
        if (!input.read(buffer.data(),count)) throw std::runtime_error("ROM read failed");
        if (EVP_DigestUpdate(context.get(),buffer.data(),count) != 1)
            throw std::runtime_error("ROM hashing failed");
        length -= count;
    }
    std::array<unsigned char,EVP_MAX_MD_SIZE> digest{}; unsigned digestLength = 0;
    if (EVP_DigestFinal_ex(context.get(),digest.data(),&digestLength) != 1 || digestLength != 20) throw std::runtime_error("ROM hashing failed");
    constexpr char hex[] = "0123456789abcdef"; std::string text;
    for (unsigned i=0;i<digestLength;++i) { text += hex[digest[i]>>4]; text += hex[digest[i]&15]; }
    return text;
}

// A second identity is safe only for a complete, trainer-free PRG/CHR image.
// Do not trim arbitrary prefixes, trainers, padding or NES 2.0 miscellaneous ROMs.
bool nesPayload(const fs::path& path, std::uint64_t fileSize)
{
    std::array<unsigned char,16> header{};
    std::ifstream input(path,std::ios::binary);
    if (!input.read(reinterpret_cast<char*>(header.data()),header.size()) ||
        std::memcmp(header.data(),"NES\x1a",4) || (header[6]&4)) return false;
    return completeNesPayload(header,fileSize);
}
}

std::string romSha1(const fs::path& path, const ScrapeCancelled& cancelled)
{
    return romRangeSha1(path,0,fs::file_size(path),cancelled);
}

bool downloadScrapeFile(const std::string& url, const fs::path& destination,
                        std::size_t limit, const ScrapeCancelled& cancelled, bool followRedirects)
{
    checkCancellation(cancelled);
    TemporaryFile file(destination);
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);
    if (!curl) throw std::runtime_error("Cannot initialize HTTPS download");
    Download out{file.fd,0,limit,&cancelled};
    curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());
    curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);
    curl_easy_setopt(curl.get(),CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);
    curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,followRedirects?1L:0L);
    curl_easy_setopt(curl.get(),CURLOPT_MAXREDIRS,3L);
    curl_easy_setopt(curl.get(),CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT,10L);
    curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,60L);
    curl_easy_setopt(curl.get(),CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(curl.get(),CURLOPT_USERAGENT,"RetroRun-Launcher-Scraper/0.1");
    curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,writeDownload);
    curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&out);
    curl_easy_setopt(curl.get(),CURLOPT_NOPROGRESS,0L);
    curl_easy_setopt(curl.get(),CURLOPT_XFERINFOFUNCTION,transferProgress);
    curl_easy_setopt(curl.get(),CURLOPT_XFERINFODATA,&cancelled);
    const auto result = curl_easy_perform(curl.get());
    long status = 0; curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&status);
    checkCancellation(cancelled);
    if (status == 404) return false;
    if (result != CURLE_OK) throw std::runtime_error(std::string("HTTPS download failed: ")+curl_easy_strerror(result));
    if (status != 200) throw std::runtime_error("Unexpected download response");
    file.commit(destination);
    return true;
}

ScrapeStats scrapeLibretroSystem(const System& system, const fs::path& configDirectory,
    const fs::path& cache, const ScrapeDownload& download,
    const std::function<void(unsigned,unsigned)>& progress, const ScrapeCancelled& cancelled, ScrapeMode mode,const fs::path& onlyRom,const std::function<void(const Game&)>& missingCover,const std::function<bool(const fs::path&)>& usableArtwork, const std::string& manualTitle, const std::function<void(const std::string&)>& candidate, const ScrapeCover& accountCover)
{
    const auto usable=[&](const fs::path& p){return usableArtwork?usableArtwork(p):validPng(p);};
    const auto platform = databaseName(system.name);
    const bool disc=catalogSystem(system.name)->disc;
    std::vector<Game> games;
    if (onlyRom.empty()) games=RomScanner().scan(system,configDirectory,false);
    else { Game game;game.path=selectedRom(system,configDirectory,onlyRom).string();game.name=fs::path(game.path).stem().string();games.push_back(std::move(game)); }
    ScrapeStats stats;
    if (games.empty()) return stats;
    const fs::path romDirectory = RomScanner::resolveRomPath(system,configDirectory);
    const auto xml = romDirectory/"gamelist.xml";
    int lockFd = open((romDirectory/".retrorun-scraper.lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if (lockFd < 0) throw std::runtime_error("Cannot lock game metadata");
    struct Lock { int fd; ~Lock() { close(fd); } } lock{lockFd};
    if (flock(lockFd,LOCK_EX|LOCK_NB)) throw std::runtime_error("Another scraper is updating this system");
    pugi::xml_document document;
    const bool hadXml = fs::exists(xml);
    const auto originalTime = hadXml ? fs::last_write_time(xml) : fs::file_time_type{};
    const auto originalSize = hadXml ? fs::file_size(xml) : 0;
    if (hadXml && (originalSize > 32*1024*1024 || !document.load_file(xml.c_str())))
        throw std::runtime_error("Invalid gamelist.xml; refusing to overwrite it");
    auto list = document.child("gameList");
    if (hadXml && !list) throw std::runtime_error("Invalid gamelist.xml root");
    if (!list) list = document.append_child("gameList");
    std::unordered_map<std::string,pugi::xml_node> nodes;
    for (auto node : list.children("game")) {
        fs::path path=node.child_value("path");
        if (path.empty()) continue;
        if (path.is_relative()) path=romDirectory/path;
        nodes.emplace(fs::absolute(path).lexically_normal().string(),node);
    }
    if (mode == ScrapeMode::Missing) {
        games.erase(std::remove_if(games.begin(),games.end(),[&](const Game& game) {
            checkCancellation(cancelled);
            if (disc) return false; // Track dependencies must be revalidated, not only descriptor mtime.
            const auto found=nodes.find(game.path);
            if (found!=nodes.end()) {
                const auto node=found->second;
                const auto source=node.child("retrorunScrape");
                const std::string hash=source.attribute("sha1").as_string();
                if(isZipArchive(game.path)){
                    const std::string kind=source.attribute("identification").as_string();
                    const bool native=catalogSystem(system.name)->nativeArchive;
                    if(!native && kind!="zip-content-v1")return false;
                    if(native && kind!="arcade-rom-name-v1" && kind!="sha1-v1" && !kind.empty())return false;
                }
                if (std::string(source.attribute("source").as_string())!="Libretro" ||
                    std::string(source.attribute("databaseCommit").as_string())!=LibretroDatabaseCommit ||
                    std::string(source.attribute("metadataPolicy").as_string())!=LibretroMetadataPolicy ||
                    hash.size()!=40 || hash.find_first_not_of("0123456789abcdef")!=std::string::npos ||
                    !*node.child_value("name")) return false;
                std::error_code error;
                const auto size=fs::file_size(game.path,error);
                if (error || source.attribute("fileSize").as_string()!=std::to_string(size)) return false;
                const auto modified=fs::last_write_time(game.path,error);
                if (error || source.attribute("fileTime").as_string()!=std::to_string(static_cast<long long>(modified.time_since_epoch().count()))) return false;
                fs::path image=node.child_value("image");
                if (image.empty()) return false;
                if (image.is_relative()) image=romDirectory/image;
                if (!usable(image)) return false;
                ++stats.skipped;
                ++stats.artworkFound; // Completed skip already verified its existing image.
                return true;
            }
            return false;
        }),games.end());
        if (games.empty()) { if (progress) progress(0,0); return stats; }
    }
    std::string databaseError;
    std::vector<LibretroRecord> records;
    try {
    fs::create_directories(cache);
    const auto database = cache/(platform+"-"+LibretroDatabaseCommit+".rdb");
    if (!fs::exists(database)) {
        const auto url = "https://raw.githubusercontent.com/libretro/libretro-database/"+std::string(LibretroDatabaseCommit)+"/rdb/"+encode(platform+".rdb");
        if (!download(url,database,32*1024*1024)) throw std::runtime_error("Libretro system database not found");
        std::ofstream source(database.string()+".source.txt");
        source << "Libretro Database (CC-BY-SA-4.0)\nhttps://github.com/libretro/libretro-database\n" << url << '\n';
    }
    records = readLibretroDatabase(database);
    }catch(const std::exception& error){checkCancellation(cancelled);if(!missingCover)throw;databaseError=error.what();}
    if(candidate){
        if(!databaseError.empty())throw std::runtime_error(databaseError);
        const auto fold=[](std::string value){
            for(char& c:value)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return value;
        };
        const auto query=fold(manualTitle);
        std::set<std::string> exact, partial;
        for(const auto& record:records){
            checkCancellation(cancelled);
            if(record.name.size()>512 || record.name.find_first_of("\r\n")!=std::string::npos)continue;
            const auto title=fold(record.name);
            if(title==query)exact.insert(record.name);
            else if(title.find(query)!=std::string::npos)partial.insert(record.name);
        }
        unsigned count=0;
        for(const auto* titles:{&exact,&partial})
            for(const auto& title:*titles){if(count++>=30)return stats;candidate(title);}
        return stats;
    }
    const auto manualRecord=std::find_if(records.begin(),records.end(),[&](const auto& record){
        return !manualTitle.empty() && record.name==manualTitle;
    });
    if(!manualTitle.empty() && manualRecord==records.end())throw std::runtime_error("Selected title is unavailable");
    const MetadataIndex metadataIndex(records,system.name);
    std::string repository = platform;
    for (char& c : repository) if (c==' ') c='_';
    struct NameSource {const char* id;bool attempted=false;std::unique_ptr<ArtworkNames> names;};
    std::array<NameSource,2> nameSources{{{"no-intro",false,nullptr},{"tosec",false,nullptr}}};
    const auto loadNames=[&](NameSource& source)->const ArtworkNames* {
        if(source.attempted)return source.names.get();
        source.attempted=true;
        const auto path=cache/(platform+"-"+source.id+"-"+LibretroDatabaseCommit+".dat");
        try{
            if(!fs::exists(path)){
                const auto url="https://raw.githubusercontent.com/libretro/libretro-database/"+
                    std::string(LibretroDatabaseCommit)+"/metadat/"+source.id+"/"+encode(platform+".dat");
                if(!download(url,path,32*1024*1024))return nullptr;
                std::ofstream(path.string()+".source.txt")<<"Libretro Database (CC-BY-SA-4.0)\n"<<url<<'\n';
            }
            source.names=std::make_unique<ArtworkNames>(path,cancelled);
        }catch(const std::exception& error){
            checkCancellation(cancelled);
            std::cerr<<"Artwork name source "<<source.id<<" unavailable: "<<error.what()<<'\n';
        }
        return source.names.get();
    };
    unsigned done = 0;
    const auto total = static_cast<unsigned>(games.size());
    if (progress) progress(0,total);
    for (const auto& game : games) {
        const auto matchedBefore=stats.matched;
        checkCancellation(cancelled);
        try {
            if(!databaseError.empty())throw std::runtime_error(databaseError);
            auto size = fs::file_size(game.path);
            const auto fileSize=size;
            const auto fileTime=fs::last_write_time(game.path);
            const bool zipped=isZipArchive(game.path) && !catalogSystem(system.name)->nativeArchive;
            ZipIdentity zipIdentity;
            std::string hash,serial;
            std::optional<MetadataMatch> match;
            std::vector<std::pair<fs::path,std::pair<std::uintmax_t,fs::file_time_type>>> dependencies;
            if(manualRecord!=records.end()){
                match=MetadataMatch{*manualRecord,{manualRecord->sha1}};
                match->record.size=0;
                hash=manualRecord->sha1.empty()?romRangeSha1(game.path,0,size,cancelled):manualRecord->sha1;
            }else if (system.name=="neogeocd") {
                const auto identity=identifyNeoCdTrack(game.path,cancelled);
                hash=identity.sha1;size=identity.bytes;match=metadataIndex.find(hash,size);
                for(const auto& path:identity.files)dependencies.push_back({path,{fs::file_size(path),fs::last_write_time(path)}});
            } else if (disc) {
                const auto identity=identifyDisc(game.path,system.name,cancelled);
                serial=identity.serial;
                for (const auto& path:identity.files) dependencies.push_back({path,{fs::file_size(path),fs::last_write_time(path)}});
                match=metadataIndex.findSerial(serial,system.name,identity.trackBytes,identity.region);
                // Stable asset key is explicitly a serial-derived identity, not a ROM SHA-1.
                if (match) {
                    const auto key=platform+":"+match->record.name;
                    unsigned char digest[20];unsigned length=0;
                    if (EVP_Digest(key.data(),key.size(),digest,&length,EVP_sha1(),nullptr)!=1 || length!=20) throw std::runtime_error("Cannot hash disc identity");
                    constexpr char hex[]="0123456789abcdef";
                    for (auto byte:digest) { hash+=hex[byte>>4];hash+=hex[byte&15]; }
                }
            } else if(zipped) {
                zipIdentity=identifyZipRom(game.path,system.extensions,system.name=="nes",cancelled,system.name=="snes");
                size=zipIdentity.size;hash=zipIdentity.sha1;match=metadataIndex.find(hash,size);
            } else { hash=romRangeSha1(game.path,0,size,cancelled);match=metadataIndex.find(hash,size); }
            bool arcadeName=false;
            if(!match && isZipArchive(game.path) && isArcadeSystem(system.name)){
                match=metadataIndex.findArchiveName(fs::path(game.path).filename().string(),size);
                if(match){validateNativeZip(game.path,cancelled);arcadeName=true;}
            }
            const auto wholeRomHash=hash;
            const auto wholeRomSize=size;
            unsigned headerBytes = 0;
            if (!disc && !metadataIndex.contains(hash) && system.name == "nes" &&
                (zipped ? !zipIdentity.nesPayloadSha1.empty() : nesPayload(game.path,size))) {
                headerBytes = 16;
                size -= headerBytes;
                hash = zipped ? zipIdentity.nesPayloadSha1 : romRangeSha1(game.path,headerBytes,size,cancelled);
                match = metadataIndex.find(hash,size);
            }
            if(!match && !metadataIndex.contains(hash) && system.name=="snes" && snesHeadered(size)){
                const auto payload=zipped?zipIdentity.snesPayloadSha1:romRangeSha1(game.path,SnesCopierHeader,size-SnesCopierHeader,cancelled);
                if(auto known=metadataIndex.find(payload,size-SnesCopierHeader)){
                    match=std::move(known);hash=payload;size-=SnesCopierHeader;headerBytes=SnesCopierHeader;
                }
            }
            if (!match) { ++stats.unmatched; }
            else {
                const auto& record = match->record;
                if (record.size && record.size != size) { ++stats.unmatched; }
                else {
                    // Reject a changed ROM before touching this game's metadata.
                    if (fs::file_size(game.path)!=fileSize || fs::last_write_time(game.path)!=fileTime)
                        throw std::runtime_error("ROM changed during scraping");
                    for (const auto& dependency:dependencies)
                        if (fs::file_size(dependency.first)!=dependency.second.first || fs::last_write_time(dependency.first)!=dependency.second.second)
                            throw std::runtime_error("Disc track changed during scraping");
                    pugi::xml_node node;
                    const auto existing=nodes.find(game.path);
                    if (existing!=nodes.end()) node=existing->second;
                    if (!node) { node = list.append_child("game"); set(node,"path","./"+fs::path(game.path).lexically_relative(romDirectory).generic_string()); nodes.emplace(game.path,node); }
                    const auto metadata=[&](const char* key,const std::string& value) {
                        if (mode==ScrapeMode::All || !*node.child_value(key)) set(node,key,value);
                    };
                    metadata("name",record.name); metadata("developer",record.developer); metadata("genre",record.genre);
                    if (record.year) metadata("releasedate",std::to_string(record.year));
                    // Narratives, personal data and unsupported XML fields are deliberately preserved.
                    auto provenance = node.child("retrorunScrape");
                    if (!provenance) provenance = node.append_child("retrorunScrape");
                    for(auto attribute=provenance.first_attribute();attribute;){
                        const auto next=attribute.next_attribute();
                        if(std::strncmp(attribute.name(),"artwork",7)!=0)provenance.remove_attribute(attribute);
                        attribute=next;
                    }
                    provenance.append_attribute("fileSize") = std::to_string(fileSize).c_str();
                    provenance.append_attribute("fileTime") = std::to_string(static_cast<long long>(fileTime.time_since_epoch().count())).c_str();
                    provenance.append_attribute("source") = "Libretro";
                    provenance.append_attribute("databaseCommit") = LibretroDatabaseCommit;
                    provenance.append_attribute("metadataPolicy") = LibretroMetadataPolicy;
                    std::string metadataHashes;
                    for (const auto& source:match->sourceHashes) {
                        if (!metadataHashes.empty()) metadataHashes+=' ';
                        metadataHashes+=source;
                    }
                    provenance.append_attribute("metadataSha1") = metadataHashes.c_str();
                    if(!manualTitle.empty()){
                        provenance.append_attribute("identification")="manual-title-v1";
                        provenance.append_attribute("manualTitle")=manualTitle.c_str();
                    }else if(arcadeName){
                        provenance.append_attribute("identification")="arcade-rom-name-v1";
                        provenance.append_attribute("romName")=record.romName.c_str();
                        provenance.append_attribute("sha1")=hash.c_str();
                    } else if (system.name=="neogeocd") {
                        provenance.append_attribute("identification")="disc-track-sha1-v1";
                        provenance.append_attribute("sha1")=hash.c_str();
                        provenance.append_attribute("trackBytes")=std::to_string(size).c_str();
                    } else if (disc) {
                        provenance.append_attribute("identification")="disc-serial-v1";
                        provenance.append_attribute("serial")=serial.c_str();
                        provenance.append_attribute("assetKey")=hash.c_str();
                    } else provenance.append_attribute("sha1") = hash.c_str();
                    if(zipped && manualTitle.empty()) {
                        provenance.append_attribute("identification")="zip-content-v1";
                        provenance.append_attribute("archiveMember")=zipIdentity.member.c_str();
                        provenance.append_attribute("contentSize")=std::to_string(zipIdentity.size).c_str();
                    }
                    if (manualTitle.empty() && (system.name == "nes" || system.name=="snes")) provenance.append_attribute("headerBytes") = headerBytes;
                    provenance.append_attribute("releasePrecision") = "year";
                    ++stats.matched;
                    const std::string artSource=provenance.attribute("artworkSource").value();
                    const std::string artHash=provenance.attribute("artworkSha1").value();
                    const bool wrongManualCover=artSource=="rdb-manual-title" && artHash!=hash &&
                        std::find(match->sourceHashes.begin(),match->sourceHashes.end(),artHash)==match->sourceHashes.end();
                    if(!manualTitle.empty() || wrongManualCover){
                        node.remove_child("image");
                        for(auto attribute=provenance.first_attribute();attribute;){
                            const auto next=attribute.next_attribute();
                            if(std::strncmp(attribute.name(),"artwork",7)==0)provenance.remove_attribute(attribute);
                            attribute=next;
                        }
                    }
                    fs::path existingImage=node.child_value("image");
                    if (!existingImage.empty() && existingImage.is_relative()) existingImage=romDirectory/existingImage;
                    const bool keepImage=!existingImage.empty() && usable(existingImage);
                    if (!keepImage) fs::create_directories(romDirectory/"images");
                    std::unordered_set<std::string> triedNames;
                    const auto tryArtwork=[&](const std::string& upstreamName,const char* source,
                                              const std::string& identity,std::uint64_t bytes)->bool {
                        std::string name=upstreamName;
                        for(char& c:name)if(std::strchr("&*/:`<>?\\|\"",c))c='_';
                        if(!triedNames.insert(name).second)return false;
                        for(const char* type:{"Named_Boxarts","Named_Snaps"}){
                            checkCancellation(cancelled);
                            const auto filename=hash+"-"+type+".png";
                            const auto image=romDirectory/"images"/filename;
                            const bool cached=fs::exists(image) && validPng(image);
                            bool available=cached;
                            if(!available){
                                // GitHub raw returns a symlink blob as a short target filename.
                                // Follow only sibling PNGs in the same repository and artwork directory.
                                auto target=name+".png";
                                for(int hop=0;hop<4;++hop){
                                    const auto url="https://raw.githubusercontent.com/libretro-thumbnails/"+repository+"/master/"+type+"/"+encode(target);
                                    if(!download(url,image,8*1024*1024))break;
                                    if(validPng(image)){available=true;break;}
                                    std::string alias;
                                    if(fs::file_size(image)<=255){
                                        std::ifstream link(image,std::ios::binary);
                                        std::getline(link,alias,'\0');
                                    }
                                    fs::remove(image);
                                    if(alias.size()<5 || alias.substr(alias.size()-4)!=".png" ||
                                        alias.find_first_of("/\\\r\n:")!=std::string::npos ||
                                        alias.front()=='.' || alias==target)break;
                                    target=std::move(alias);
                                }
                            }
                            if(!available)continue;
                            set(node,"image","./images/"+filename);
                            const auto attribute=[&](const char* key,const std::string& value){
                                auto item=provenance.attribute(key);if(!item)item=provenance.append_attribute(key);item=value.c_str();
                            };
                            if(!cached || !provenance.attribute("artworkName")){
                                attribute("artworkName",upstreamName);attribute("artworkSource",source);
                                attribute("artworkSha1",identity);attribute("artworkSize",std::to_string(bytes));
                                attribute("artworkDatabaseCommit",LibretroDatabaseCommit);
                            }else if(!provenance.attribute("artworkSource"))attribute("artworkSource","cache");
                            return true;
                        }
                        return false;
                    };
                    const bool manual=!manualTitle.empty();
                    const auto& artworkHash=manual?manualRecord->sha1:hash;
                    const auto artworkSize=manual?manualRecord->size:size;
                    bool artworkFound=keepImage;
                    if (!artworkFound && accountCover && !manual && system.name!="neogeocd") {
                        const auto filename=hash+"-ScreenScraper.png";
                        const auto image=romDirectory/"images"/filename;
                        try {
                            TemporaryFile staged(image);
                            if (accountCover(game.path,disc?std::string{}:wholeRomHash,wholeRomSize,serial,staged.path)
                                && usable(staged.path)) {
                                // The download atomically replaced the reserved temporary path.
                                fs::rename(staged.path,image);
                                set(node,"image","./images/"+filename);
                                auto source=provenance.attribute("artworkSource");
                                if(!source)source=provenance.append_attribute("artworkSource");
                                source="ScreenScraper";
                                ++stats.accountCovers;
                                artworkFound=true;
                            }
                        } catch (const std::exception&) {
                            checkCancellation(cancelled);
                            std::cerr<<"ScreenScraper cover unavailable; using Libretro artwork\n";
                        }
                    }
                    artworkFound=artworkFound || tryArtwork(record.name,manual?"rdb-manual-title":"rdb",artworkHash,artworkSize);
                    // This pinned TOSEC hash names the same QuackShot revision
                    // that the thumbnail repository labels as Rev A.
                    if(!artworkFound && system.name=="megadrive" &&
                        artworkHash=="7b1bd16fb817cc5e2af238cebe8521aaca8f6195" && artworkSize==1310720){
                        artworkFound=tryArtwork("QuackShot Starring Donald Duck (World) (Rev A)",
                            manual?"rdb-manual-title":"verified-thumbnail-alias",artworkHash,artworkSize);
                    }
                    if(!artworkFound && (manual || !disc)){
                        // Alternative names must attest the same byte-identical
                        // release. NES header removal uses the existing strict
                        // trainer-free payload policy, never arbitrary trimming.
                        std::vector<std::pair<std::string,std::uint64_t>> identities;
                        if(manual){if(!artworkHash.empty() && artworkSize)identities.emplace_back(artworkHash,artworkSize);}
                        else identities.emplace_back(wholeRomHash,wholeRomSize);
                        if(!manual && system.name=="snes" && headerBytes)
                            identities.emplace_back(hash,size);
                        if(!manual && system.name=="nes" && (zipped ? !zipIdentity.nesPayloadSha1.empty() : nesPayload(game.path,wholeRomSize))){
                            const auto payloadHash=zipped?zipIdentity.nesPayloadSha1:
                                (headerBytes==16?hash:romRangeSha1(game.path,16,wholeRomSize-16,cancelled));
                            identities.push_back({payloadHash,wholeRomSize-16});
                        }
                        for(auto& source:nameSources){
                            if(identities.empty())break;
                            const auto* names=loadNames(source);if(!names)continue;
                            for(const auto& identity:identities){
                                for(const auto& name:names->find(identity.first,identity.second)){
                                    if(tryArtwork(name,manual?"rdb-manual-title":source.id,identity.first,identity.second)){artworkFound=true;break;}
                                }
                                if(artworkFound)break;
                            }
                            if(artworkFound)break;
                        }
                    }
                }
            }
        } catch (const std::exception& error) {
            checkCancellation(cancelled); if(stats.matched==matchedBefore)++stats.failed;
            std::cerr<<"Identification/scrape failed for "<<fs::path(game.path).filename()<<": "<<error.what()<<'\n';
        }
        // Identity and artwork availability are separate results. Count the
        // actual retained image, also for unmatched/error entries with old art.
        bool hasArtwork=false;
        const auto saved=nodes.find(game.path);
        if(saved!=nodes.end()){
            fs::path image=saved->second.child_value("image");
            if(!image.empty()){
                if(image.is_relative())image=romDirectory/image;
                hasArtwork=usable(image);
            }
        }
        if(hasArtwork)++stats.artworkFound;else ++stats.artworkMissing;
        // Metadata success and synthetic artwork are independent. Retain all
        // real fields on artwork/network failure; generated art is never image.
        auto node=saved!=nodes.end()?saved->second:pugi::xml_node{};
        if(!node && !missingCover){if(progress)progress(++done,total);continue;}
        if(!node){node=list.append_child("game");set(node,"path","./"+fs::path(game.path).lexically_relative(romDirectory).generic_string());nodes.emplace(game.path,node);}
        auto provenance=node.child("retrorunScrape");if(!provenance)provenance=node.append_child("retrorunScrape");
        auto state=provenance.attribute("state");if(!state)state=provenance.append_attribute("state");
        const bool realMetadata=stats.matched>matchedBefore || *node.child_value("name") || *node.child_value("desc");
        state=stats.matched>matchedBefore?(hasArtwork?"success":"partial"):(realMetadata?"partial":"failed");
        auto origin=provenance.attribute("cover");if(!origin)origin=provenance.append_attribute("cover");
        origin=hasArtwork?"original":"absent";
        if(!hasArtwork && missingCover){
            Game fallback=game;fallback.name=node.child_value("name");fallback.systemId=system.name;fallback.systemTitle=system.fullName;
            fallback.logicalRoot=system.path;fallback.relativePath=fs::path(game.path).lexically_relative(romDirectory).generic_string();
            fs::path original=node.child_value("image");if(!original.empty() && original.is_relative())original=romDirectory/original;fallback.image=original.string();
            try{missingCover(fallback);origin="generated";}catch(const std::exception& error){std::cerr<<"Cover fallback unavailable: "<<error.what()<<'\n';}
        }
        if (progress) progress(++done,total);
    }
    checkCancellation(cancelled);
    if (!stats.matched && !missingCover) return stats;
    if (fs::exists(xml) != hadXml || (hadXml && (fs::last_write_time(xml)!=originalTime || fs::file_size(xml)!=originalSize)))
        throw std::runtime_error("gamelist.xml changed during scraping; no metadata was overwritten");
    if (hadXml) {
        const auto backup = xml.string()+".before-libretro";
        if (!fs::exists(backup)) fs::copy_file(xml,backup);
    }
    TemporaryFile output(xml);
    if (!document.save_file(output.path.c_str(),"  ",pugi::format_default,pugi::encoding_utf8)) throw std::runtime_error("Cannot save game metadata");
    output.commit(xml);
    stats.metadataChanged=true;
    return stats;
}

ScrapeStats clearGameMetadata(const System& system,const fs::path& configDirectory,const fs::path& onlyRom,const ScrapeCancelled& cancelled) {
    checkCancellation(cancelled);
    const auto directory=fs::absolute(RomScanner::resolveRomPath(system,configDirectory)).lexically_normal();
    const auto xml=directory/"gamelist.xml";ScrapeStats stats;
    const auto target=onlyRom.empty()?fs::path{}:selectedRom(system,configDirectory,onlyRom);
    if(!fs::exists(xml))return stats;
    int fd=open((directory/".retrorun-scraper.lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0)throw std::runtime_error("Cannot lock game metadata");
    struct Lock{int fd;~Lock(){close(fd);}} lock{fd};
    if(flock(fd,LOCK_EX|LOCK_NB))throw std::runtime_error("Another scraper is updating this system");
    const auto time=fs::last_write_time(xml);const auto size=fs::file_size(xml);
    pugi::xml_document doc;if(size>32*1024*1024 || !doc.load_file(xml.c_str()) || !doc.child("gameList"))throw std::runtime_error("Invalid gamelist.xml; refusing to clear metadata");
    for(auto game:doc.child("gameList").children("game")){
        checkCancellation(cancelled);
        fs::path path=game.child_value("path");if(path.is_relative())path=directory/path;path=fs::absolute(path).lexically_normal();
        if(!target.empty() && path!=target)continue;
        bool changed=false;
        for(const char* field:{"name","desc","image","marquee","video","thumbnail","developer","publisher","genre","players","releasedate","rating","retrorunScrape"})
            while(auto node=game.child(field)){game.remove_child(node);changed=true;}
        // Paths, favorites, play counts, last played, hidden flags and unknown
        // user XML remain untouched. Referenced artwork/ROM/save files are retained.
        if(changed)++stats.matched;else ++stats.skipped;
    }
    if(!stats.matched)return stats;
    if(fs::file_size(xml)!=size || fs::last_write_time(xml)!=time)throw std::runtime_error("gamelist.xml changed; no metadata cleared");
    checkCancellation(cancelled);
    const auto backups=directory/".retrorun-metadata-backups";fs::create_directories(backups);
    const auto unique=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(getpid());
    fs::copy_file(xml,backups/("gamelist-before-clear-"+unique+".xml"));
    if(fs::file_size(xml)!=size || fs::last_write_time(xml)!=time)throw std::runtime_error("gamelist.xml changed; no metadata cleared");
    TemporaryFile output(xml);
    if(!doc.save_file(output.path.c_str(),"  ",pugi::format_default,pugi::encoding_utf8))throw std::runtime_error("Cannot save cleared metadata");
    checkCancellation(cancelled);
    output.commit(xml);return stats;
}
