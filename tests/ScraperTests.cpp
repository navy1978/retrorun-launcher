#include "scrape/LibretroScraper.h"
#include "scrape/RdbReader.h"
#include "scrape/MetadataIndex.h"
#include "scrape/ZipIdentity.h"
#include "scrape/ArtworkNames.h"
#include <zlib.h>
#include "library/RomScanner.h"
#include <pugixml.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace fs=std::filesystem;
static void require(bool value,const char* error) { if (!value) throw std::runtime_error(error); }
static void write(const fs::path& file,const std::string& bytes) { std::ofstream out(file,std::ios::binary); out.write(bytes.data(),bytes.size()); }
static std::string text(const std::string& value) {
    require(value.size()<256,"Fixture too long");
    return std::string(1,static_cast<char>(0xd9))+static_cast<char>(value.size())+value;
}
static std::string database(bool ambiguous=false,
    const std::string& hash="a9993e364706816aba3e25717850c26c9cd0d89d",unsigned size=3) {
    auto record=[&](const std::string& name) {
        std::string out(1,static_cast<char>(0x88));
        out+=text("name")+text(name)+text("developer")+text("Fixture Studio");
        out+=text("genre")+text("Puzzle")+text("sha1")+text(hash);
        out+=text("releaseyear")+std::string("\xcd\x07\xc5",3);
        out+=text("size")+static_cast<char>(0xce);
        for (int i=3;i>=0;--i) out+=static_cast<char>((size>>(8*i))&255);
        out+=text("unknown")+std::string("\x81",1)+text("nested")+std::string("\x93\x01\xc0",3)+text("skip");
        out+=text("publisher")+text("Not displayed");
        return out;
    };
    std::string records=record("Known Fixture");
    if (ambiguous) records+=record("Different Name Same Hash");
    records+=static_cast<char>(0xc0);
    std::string out("RARCHDB\0",8);
    const auto offset=16+records.size();
    for (int i=7;i>=0;--i) out+=static_cast<char>((static_cast<std::uint64_t>(offset)>>(8*i))&255);
    return out+records+std::string("\x81",1)+text("count")+static_cast<char>(ambiguous ? 2 : 1);
}
// Small stored ZIP builder for synthetic unit fixtures (no external tools).
static std::string storedZip(const std::string& name,const std::string& bytes){
    std::string out;
    auto number=[&](std::uint32_t value,int count){for(int i=0;i<count;++i)out+=static_cast<char>(value>>(8*i));};
    const auto crc=crc32(0,reinterpret_cast<const Bytef*>(bytes.data()),bytes.size());
    number(0x04034b50,4);number(20,2);number(0,2);number(0,2);number(0,4);
    number(crc,4);number(bytes.size(),4);number(bytes.size(),4);number(name.size(),2);number(0,2);out+=name;out+=bytes;
    const auto offset=out.size();number(0x02014b50,4);number(20,2);number(20,2);number(0,2);number(0,2);number(0,4);
    number(crc,4);number(bytes.size(),4);number(bytes.size(),4);number(name.size(),2);number(0,2);number(0,2);
    number(0,2);number(0,2);number(0,4);number(0,4);out+=name;
    const auto length=out.size()-offset;number(0x06054b50,4);number(0,4);number(1,2);number(1,2);number(length,4);number(offset,4);number(0,2);return out;
}
int main() {
    const auto root=fs::temp_directory_path()/("retrorun-scraper-test-"+std::to_string(getpid()));
    try {
        fs::create_directories(root/"gb"); fs::create_directories(root/"cache");
        struct Cleanup { fs::path path; ~Cleanup(){std::error_code e;fs::remove_all(path,e);} } cleanup{root};
        System system;system.name="gb";system.path="gb";system.extensions={".gb"};
        require(!RomScanner::hasGames(system,root),"Empty systems must be hidden");
        write(root/"gb/readme.txt","text");fs::create_directories(root/"gb/nested");write(root/"gb/nested/ignored.gb","abc");
        require(!RomScanner::hasGames(system,root),"Unsupported files/subdirectories should not make a system visible");
        write(root/"gb/Test.GB","abc");write(root/"gb/Unknown.gb","xyz");
        require(RomScanner::hasGames(system,root),"Uppercase ROM extension should be recognized");
        write(root/"gb/gamelist.xml","broken");
        require(RomScanner::hasGames(system,root),"Presence probe must not parse metadata");
        require(romSha1(root/"gb/Test.GB")=="a9993e364706816aba3e25717850c26c9cd0d89d","SHA1 vector mismatch");
        write(root/"empty","");
        require(romSha1(root/"empty")=="da39a3ee5e6b4b0d3255bfef95601890afd80709","Empty SHA1 vector mismatch");
        bool cancelled=false;
        try{romSha1(root/"gb/Test.GB",[]{return true;});}catch(...){cancelled=true;}
        require(cancelled,"Hash cancellation was ignored");
        const auto db=root/"cache"/(std::string("Nintendo - Game Boy-")+LibretroDatabaseCommit+".rdb");
        write(db,database());
        const auto records=readLibretroDatabase(db);
        require(records.size()==1 && records[0].developer=="Fixture Studio" && records[0].year==1989,"RDB fields not decoded");
        const std::string xml="<gameList><game><path>./Test.GB</path><name>Old</name><desc>User description</desc><favorite>true</favorite><playcount>42</playcount><custom>keep</custom></game></gameList>";
        write(root/"gb/gamelist.xml",xml);
        unsigned downloads=0,progress=0;
        auto fetch=[&](const std::string&,const fs::path& target,std::size_t) {
            ++downloads;
            std::string png("\x89PNG\r\n\x1a\n",8);png+=std::string("\0\0\0\x0dIHDR\0\0\0\x01\0\0\0\x01",16);
            write(target,png);return true;
        };
        auto result=scrapeLibretroSystem(system,root,root/"cache",fetch,[&](unsigned,unsigned){++progress;});
        require(result.matched==1 && result.unmatched==1 && result.failed==0,"Exact matches/unmatched counts wrong");
        require(result.artworkFound==1 && result.artworkMissing==1,"Artwork and identity counts were conflated");
        pugi::xml_document doc;require(doc.load_file((root/"gb/gamelist.xml").c_str()),"Updated XML invalid");
        auto game=doc.child("gameList").child("game");
        require(std::string(game.child_value("name"))=="Known Fixture","Canonical name not applied");
        require(std::string(game.child_value("desc"))=="User description" && std::string(game.child_value("custom"))=="keep" &&
                std::string(game.child_value("playcount"))=="42" && std::string(game.child_value("favorite"))=="true","Personal/custom metadata was lost");
        require(std::string(game.child_value("releasedate"))=="1989","Release year must not invent month/day");
        require(!std::string(game.child_value("image")).empty() && downloads==1 && progress==3,"Artwork/progress missing");
        require(fs::exists(root/"gb/gamelist.xml.before-libretro"),"Original XML was not backed up");
        auto offline=[](const std::string&,const fs::path&,std::size_t)->bool {throw std::runtime_error("Unexpected network access");};
        result=scrapeLibretroSystem(system,root,root/"cache",offline);
        require(result.matched==1 && result.failed==0,"Cached scrape should work offline");
        write(db,database(true));
        result=scrapeLibretroSystem(system,root,root/"cache",offline);
        require(result.matched==0 && result.unmatched==2,"Ambiguous hashes must never auto-match");
        write(db,"RARCHDB");bool malformed=false;
        try{readLibretroDatabase(db);}catch(...){malformed=true;}
        require(malformed,"Malformed database accepted");
        write(db,database());write(root/"gb/gamelist.xml","broken");
        bool protectedXml=false;
        try{scrapeLibretroSystem(system,root,root/"cache",offline);}catch(...){protectedXml=true;}
        require(protectedXml,"Malformed user XML should be preserved");
        fs::remove(root/"gb/gamelist.xml");
        result=scrapeLibretroSystem(system,root,root/"cache",offline);
        require(doc.load_file((root/"gb/gamelist.xml").c_str()),"New metadata XML missing");
        require(!doc.child("gameList").child("game").child("desc"),"Scraper invented a description");
        // Synthetic NES fixtures contain no commercial game data. Exercise the
        // actual import path, including database mapping, size and provenance.
        fs::create_directories(root/"nes");
        System nes;nes.name="nes";nes.path="nes";nes.extensions={".nes"};
        const auto nesDb=root/"cache"/(std::string("Nintendo - Nintendo Entertainment System-")+LibretroDatabaseCommit+".rdb");
        const auto nesFile=root/"nes/Fixture.nes";
        std::string header("NES\x1a",4);header.resize(16,0);header[4]=1;header[5]=1;
        const std::string payload(16384+8192,'x');
        write(root/"payload",payload);
        const auto payloadHash=romSha1(root/"payload");
        auto checkNes=[&](const std::string& bytes,const std::string& hash,unsigned size,
                          unsigned matched,unsigned skipped,bool ambiguous=false) {
            fs::remove(root/"nes/gamelist.xml");
            write(nesFile,bytes);write(nesDb,database(ambiguous,hash,size));
            const auto stats=scrapeLibretroSystem(nes,root,root/"cache",fetch);
            require(stats.matched==matched && stats.unmatched==1-matched && stats.failed==0,"NES identification result wrong");
            std::ifstream input(nesFile,std::ios::binary);
            require(std::string(std::istreambuf_iterator<char>(input),{})==bytes,"Scraper modified NES ROM");
            if (matched) {
                require(doc.load_file((root/"nes/gamelist.xml").c_str()),"NES XML missing");
                auto source=doc.child("gameList").child("game").child("retrorunScrape");
                require(source.attribute("headerBytes").as_uint()==skipped &&
                        source.attribute("sha1").as_string()==hash,"NES hash provenance wrong");
            } else require(!fs::exists(root/"nes/gamelist.xml"),"Unmatched NES created metadata");
        };
        write(nesFile,header+payload);
        const auto fullHash=romSha1(nesFile);
        checkNes(header+payload,fullHash,16+payload.size(),1,0); // exact headered
        checkNes(header+payload,fullHash,16+payload.size(),0,0,true); // ambiguous full file
        checkNes(header+payload,payloadHash,payload.size(),1,16); // iNES fallback
        checkNes(payload,payloadHash,payload.size(),1,0); // exact headerless
        checkNes(header+payload,payloadHash,payload.size()+16,0,0); // wrong database size
        checkNes(header+payload,payloadHash,payload.size(),0,0,true); // ambiguous payload
        auto nes2=header;nes2[7]=8;
        checkNes(nes2+payload,payloadHash,payload.size(),1,16);
        nes2[9]=static_cast<char>(0xff);nes2[4]=14<<2;nes2[5]=13<<2;
        checkNes(nes2+payload,payloadHash,payload.size(),1,16); // NES 2.0 exponent sizes
        nes2[5]=static_cast<char>(255);
        write(root/"payload",std::string(16384,'x'));
        checkNes(nes2+std::string(16384,'x'),romSha1(root/"payload"),16384,0,0); // overflow size
        auto invalid=header;invalid[6]=4;
        checkNes(invalid+payload,payloadHash,payload.size(),0,0); // no trainer stripping
        invalid=header;invalid[0]='X';
        checkNes(invalid+payload,payloadHash,payload.size(),0,0);
        invalid=header;invalid[7]=4;
        checkNes(invalid+payload,payloadHash,payload.size(),0,0); // unknown header version
        checkNes(header+payload+"trailer",payloadHash,payload.size(),0,0);
        checkNes(header+payload.substr(1),payloadHash,payload.size(),0,0);
        checkNes(header,payloadHash,payload.size(),0,0);
        invalid=header;invalid[7]=8;invalid[14]=1;
        checkNes(invalid+payload,payloadHash,payload.size(),0,0); // miscellaneous ROMs
        // ZIP identity matches the actual ROM and retains original archive XML
        // paths/personal data. NES payload policy is identical inside/outside ZIP.
        const auto zipPath=root/"nes/Archived.ZIP";
        const auto zipBytes=storedZip("folder/Fixture.NES",header+payload);
        write(zipPath,zipBytes);nes.extensions.push_back(".zip");
        const auto zipIdentity=identifyZipRom(zipPath,nes.extensions,true);
        write(nesFile,header+payload);
        require(zipIdentity.sha1==romSha1(nesFile) && zipIdentity.size==header.size()+payload.size() &&
            zipIdentity.nesPayloadSha1==payloadHash && zipIdentity.member=="folder/Fixture.NES","ZIP identity differs from raw ROM");
        int cancellationCalls=0;bool zipCancelled=false;
        try{identifyZipRom(zipPath,nes.extensions,true,[&]{return ++cancellationCalls>=4;});}
        catch(const std::exception& e){zipCancelled=std::string(e.what())=="Scrape cancelled";}
        require(zipCancelled,"ZIP streaming ignored cancellation");
        write(nesDb,database(false,payloadHash,payload.size()));
        write(root/"nes/gamelist.xml","<gameList><game><path>./Archived.ZIP</path><favorite>true</favorite><playcount>7</playcount></game></gameList>");
        result=scrapeLibretroSystem(nes,root,root/"cache",fetch,{}, {},ScrapeMode::All,zipPath);
        require(result.matched==1 && result.failed==0,"ZIP NES payload did not match database");
        require(doc.load_file((root/"nes/gamelist.xml").c_str()),"ZIP metadata missing");
        auto archived=doc.child("gameList").child("game");
        auto archivedSource=archived.child("retrorunScrape");
        require(std::string(archived.child_value("path"))=="./Archived.ZIP" &&
            std::string(archived.child_value("favorite"))=="true" && std::string(archived.child_value("playcount"))=="7" &&
            std::string(archivedSource.attribute("identification").as_string())=="zip-content-v1" &&
            archivedSource.attribute("headerBytes").as_uint()==16,"ZIP metadata lost archive path or personal data");
        result=scrapeLibretroSystem(nes,root,root/"cache",offline,{}, {},ScrapeMode::Missing,zipPath);
        require(result.skipped==1 && result.matched==0,"Completed ZIP was unnecessarily rescanned");
        std::ifstream zipAfter(zipPath,std::ios::binary);
        require(std::string(std::istreambuf_iterator<char>(zipAfter),{})==zipBytes,"ZIP ROM was modified");
        fs::create_directories(root/"no-artwork");
        System noArt=system;noArt.path="no-artwork";
        write(root/"no-artwork/Game.gb","abc");
        result=scrapeLibretroSystem(noArt,root,root/"cache",[](const std::string&,const fs::path&,std::size_t){return false;});
        require(result.matched==1 && result.failed==0 && result.artworkFound==0 && result.artworkMissing==1,
                "An identified ROM with unavailable thumbnails must report missing artwork");
        unsigned generated=0;
        auto fallback=[&](const Game& item){++generated;require(item.name=="Known Fixture" && item.relativePath=="Game.gb","fallback lost real metadata/identity");};
        result=scrapeLibretroSystem(noArt,root,root/"cache",[](const std::string&,const fs::path&,std::size_t){return false;},{},{},ScrapeMode::Missing,{},fallback);
        require(generated==1 && result.matched==1 && result.artworkFound==0 && result.artworkMissing==1,"synthetic counted as provider art");
        require(doc.load_file((root/"no-artwork/gamelist.xml").c_str()),"partial metadata missing");
        auto partial=doc.child("gameList").child("game");
        require(std::string(partial.child("retrorunScrape").attribute("state").value())=="partial" && std::string(partial.child("retrorunScrape").attribute("cover").value())=="generated" && !*partial.child_value("image"),"synthetic overloaded image/success");
        result=scrapeLibretroSystem(noArt,root,root/"cache",[](const std::string&,const fs::path&,std::size_t)->bool{throw std::runtime_error("temporary network error");},{},{},ScrapeMode::Missing,{},fallback);
        require(generated==2 && result.matched==1 && result.failed==0,"artwork network error turned real metadata into total failure");
        result=scrapeLibretroSystem(noArt,root,root/"cache",fetch,{},{},ScrapeMode::Missing,{},fallback);
        require(result.matched==1 && result.artworkFound==1 && generated==2,"synthetic blocked next original scrape");
        result=scrapeLibretroSystem(noArt,root,root/"cache",offline,{},{},ScrapeMode::All,{},fallback);
        require(result.artworkFound==1 && result.failed==0 && generated==2,"temporary failure erased real artwork");
        fs::create_directories(root/"account-cover");
        System accountSystem=system;accountSystem.path="account-cover";
        write(root/"account-cover/Account.gb","abc");
        unsigned accountRequests=0;
        const ScrapeCover accountCover=[&](const fs::path& rom,const std::string& hash,
            std::uintmax_t size,const std::string& serial,const fs::path& stage){
            ++accountRequests;
            require(rom.filename()=="Account.gb" && hash=="a9993e364706816aba3e25717850c26c9cd0d89d"
                && size==3 && serial.empty(),"ScreenScraper lost the ROM identity");
            return fetch("",stage,0);
        };
        result=scrapeLibretroSystem(accountSystem,root,root/"cache",offline,{}, {},
            ScrapeMode::Missing,{},fallback,{}, {},{},accountCover);
        require(accountRequests==1 && result.artworkFound==1 && result.failed==0,
            "Account cover was not imported before Libretro artwork");
        require(doc.load_file((root/"account-cover/gamelist.xml").c_str()),"Account cover list missing");
        auto accountEntry=doc.child("gameList").child("game");
        require(std::string(accountEntry.child("retrorunScrape").attribute("artworkSource").value())=="ScreenScraper"
            && fs::is_regular_file(root/"account-cover"/accountEntry.child_value("image")),"Account cover provenance missing");
        result=scrapeLibretroSystem(accountSystem,root,root/"cache",offline,{}, {},
            ScrapeMode::Missing,{},fallback,{}, {},{},accountCover);
        require(accountRequests==1 && result.skipped==1,"Existing cover made another account request");
        fs::create_directories(root/"offline-cover");System offlineCover=system;offlineCover.path="offline-cover";write(root/"offline-cover/Offline.gb","abc");
        result=scrapeLibretroSystem(offlineCover,root,root/"offline-cache",offline,{},{},ScrapeMode::Missing,{},[&](const Game&){++generated;});
        require(result.failed==1 && result.artworkFound==0 && generated==3,"database failure skipped fallback or invented scrape success");
        // Alternative thumbnail names are source-attested SHA1+size aliases,
        // never inferred from the user's title or by removing release tags.
        fs::create_directories(root/"artwork-aliases");
        System aliasSystem=system;aliasSystem.path="artwork-aliases";
        write(root/"artwork-aliases/Game.gb","abc");
        const auto dat=root/"cache"/(std::string("Nintendo - Game Boy-no-intro-")+LibretroDatabaseCommit+".dat");
        const auto tosec=root/"cache"/(std::string("Nintendo - Game Boy-tosec-")+LibretroDatabaseCommit+".dat");
        const std::string verified="a9993e364706816aba3e25717850c26c9cd0d89d";
        const auto datRecord=[&](const std::string& title,const std::string& rom,unsigned bytes=3,const std::string& sha=std::string{}){
            return "game ( name \""+title+"\" region \"\" rom ( name \""+rom+"\" size "+std::to_string(bytes)+" sha1 "+(sha.empty()?verified:sha)+" ) )\n";
        };
        const auto aliasDat=datRecord("Source title (USA) (Rev 1)","Source spelling (1991)(Studio)(US)(Rev 1).gb");
        write(dat,"clrmamepro ( name \"Fixture\" )\n"+aliasDat);
        ArtworkNames names(dat);
        require(names.find(verified,3)==std::vector<std::string>{"Source title (USA) (Rev 1)","Source spelling (1991)(Studio)(US)(Rev 1)"},
                "DAT game/original ROM aliases were not preserved");
        require(names.find(verified,4).empty() && names.find(std::string(40,'f'),3).empty(),"DAT accepted wrong hash or size");
        bool aliasCancelled=false;try{ArtworkNames stopped(dat,[]{return true;});}catch(...){aliasCancelled=true;}
        require(aliasCancelled,"DAT parsing ignored cancellation");
        unsigned aliasDownloads=0;
        auto aliasFetch=[&](const std::string& url,const fs::path& target,std::size_t limit){
            if(url.find("Named_Boxarts/Source%20spelling%20%281991%29%28Studio%29%28US%29%28Rev%201%29.png")==std::string::npos)return false;
            ++aliasDownloads;return fetch(url,target,limit);
        };
        result=scrapeLibretroSystem(aliasSystem,root,root/"cache",aliasFetch);
        require(result.matched==1 && result.artworkFound==1 && result.artworkMissing==0 && aliasDownloads==1,"Verified alternate filename artwork was not retrieved");
        require(doc.load_file((root/"artwork-aliases/gamelist.xml").c_str()),"Alias metadata missing");
        auto aliasGame=doc.child("gameList").child("game");auto aliasSource=aliasGame.child("retrorunScrape");
        require(std::string(aliasGame.child_value("name"))=="Known Fixture" &&
            std::string(aliasSource.attribute("artworkName").as_string())=="Source spelling (1991)(Studio)(US)(Rev 1)" &&
            std::string(aliasSource.attribute("artworkSha1").as_string())==verified &&
            std::string(aliasSource.attribute("artworkSource").as_string())=="no-intro","Artwork alias changed game identity or lost provenance");
        result=scrapeLibretroSystem(aliasSystem,root,root/"cache",offline,{}, {},ScrapeMode::Missing);
        require(result.skipped==1 && result.artworkFound==1 && aliasDownloads==1,"Completed alias artwork was redownloaded");
        // Ambiguous sources may not silently select another release.
        write(dat,aliasDat+datRecord("Different release (Europe)","Wrong region.gb"));
        require(ArtworkNames(dat).find(verified,3).empty(),"Conflicting source identities were silently merged");
        write(dat,"game ( name \"Truncated\" rom (");
        bool invalidDat=false;try{ArtworkNames invalidNames(dat);}catch(...){invalidDat=true;}
        require(invalidDat,"Truncated source DAT was accepted");
        // TOSEC fallback works independently when No-Intro has no exact digest.
        write(dat,datRecord("Unrelated title","Unrelated.gb",3,std::string(40,'f')));
        write(tosec,aliasDat);
        fs::remove_all(root/"artwork-aliases/images");fs::remove(root/"artwork-aliases/gamelist.xml");
        result=scrapeLibretroSystem(aliasSystem,root,root/"cache",aliasFetch);
        require(result.artworkFound==1 && aliasDownloads==2,"Second verified DAT source was not used");
        require(doc.load_file((root/"artwork-aliases/gamelist.xml").c_str()),"TOSEC metadata missing");
        require(std::string(doc.child("gameList").child("game").child("retrorunScrape").attribute("artworkSource").as_string())=="tosec","Wrong source recorded for TOSEC artwork");
        // Valid NES ROM with full-file RDB match may use its conservatively
        // verified PRG/CHR payload to resolve a differently named No-Intro entry.
        const auto nesDat=root/"cache"/(std::string("Nintendo - Nintendo Entertainment System-no-intro-")+LibretroDatabaseCommit+".dat");
        write(nesDat,datRecord("NES alternate title","Source spelling (1991)(Studio)(US)(Rev 1).nes",payload.size(),payloadHash));
        write(nesDb,database(false,fullHash,header.size()+payload.size()));
        fs::remove_all(root/"nes/images");fs::remove(root/"nes/gamelist.xml");
        result=scrapeLibretroSystem(nes,root,root/"cache",aliasFetch,{}, {},ScrapeMode::All,zipPath);
        require(result.matched==1 && result.artworkFound==1,"Headered NES match did not resolve a payload-backed artwork name");
        require(doc.load_file((root/"nes/gamelist.xml").c_str()),"NES artwork alias metadata missing");
        aliasSource=doc.child("gameList").child("game").child("retrorunScrape");
        require(std::string(aliasSource.attribute("sha1").as_string())==fullHash &&
            std::string(aliasSource.attribute("artworkSha1").as_string())==payloadHash,"Artwork matching replaced primary ROM hash");
        // Missing-only mode skips completed unchanged ROMs before loading a DB
        // or hashing/downloading, and never rewrites an all-skipped gamelist.
        fs::create_directories(root/"complete");
        System complete;complete.name="gb";complete.path="complete";complete.extensions={".gb"};
        write(root/"complete/Fixture.gb","abc");write(db,database());
        result=scrapeLibretroSystem(complete,root,root/"cache",fetch);
        require(result.matched==1,"Initial completion fixture failed");
        const auto completeXml=root/"complete/gamelist.xml";
        auto read=[](const fs::path& path) {std::ifstream in(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};
        const auto original=read(completeXml);
        fs::remove(db);
        result=scrapeLibretroSystem(complete,root,root/"cache",offline,{}, {},ScrapeMode::Missing);
        require(result.skipped==1 && result.matched==0 && result.failed==0 && read(completeXml)==original,
                "Completed games must skip database access and XML rewriting");
        write(db,database());
        result=scrapeLibretroSystem(complete,root,root/"cache",fetch,{}, {},ScrapeMode::All);
        require(result.skipped==0 && result.matched==1,"Overwrite mode must revisit completed games");
        require(doc.load_file(completeXml.c_str()),"Complete metadata missing");
        fs::remove(root/"complete"/doc.child("gameList").child("game").child_value("image"));
        result=scrapeLibretroSystem(complete,root,root/"cache",fetch,{}, {},ScrapeMode::Missing);
        require(result.skipped==0 && result.matched==1,"Missing artwork must remain retryable");
        write(root/"complete/Fixture.gb","different ROM");
        result=scrapeLibretroSystem(complete,root,root/"cache",fetch,{}, {},ScrapeMode::Missing);
        require(result.skipped==0 && result.unmatched==1,"Changed ROM must be reidentified");
        write(root/"complete/Fixture.gb","abc");
        require(doc.load_file(completeXml.c_str()),"Complete metadata missing");
        auto source=doc.child("gameList").child("game").child("retrorunScrape");
        source.remove_attribute("fileSize");source.remove_attribute("fileTime");
        doc.child("gameList").child("game").child("name").text().set("My title");
        doc.child("gameList").child("game").child("developer").text().set("My developer");
        doc.save_file(completeXml.c_str());
        const auto previousDownloads=downloads;
        result=scrapeLibretroSystem(complete,root,root/"cache",fetch,{}, {},ScrapeMode::Missing);
        require(result.skipped==0 && result.matched==1,"Legacy metadata needs one verified upgrade");
        require(doc.load_file(completeXml.c_str()) && std::string(doc.child("gameList").child("game").child_value("name"))=="My title" &&
                std::string(doc.child("gameList").child("game").child_value("developer"))=="My developer" && downloads==previousDownloads,
                "Missing-only mode overwrote existing fields or redownloaded artwork");
        // Metadata is joined using exact hash first. Cross-variant enrichment
        // needs exact canonical name, explicit region and equal ROM byte count.
        LibretroRecord sparse;sparse.name="Fixture (Europe)";sparse.sha1=std::string(40,'a');sparse.region="Europe";sparse.size=128;sparse.year=1991;
        auto rich=sparse;rich.sha1=std::string(40,'b');rich.developer="Verified Studio";rich.genre="Puzzle";
        std::vector<LibretroRecord> variants{sparse,rich};
        auto merged=MetadataIndex(variants).find(sparse.sha1,128);
        require(merged && merged->record.developer=="Verified Studio" && merged->record.genre=="Puzzle" && merged->record.year==1991 &&
                merged->sourceHashes.size()==2,"Compatible variant metadata was not enriched");
        auto disagree=rich;disagree.sha1=std::string(40,'c');disagree.genre="Action";
        variants.push_back(disagree);merged=MetadataIndex(variants).find(sparse.sha1,128);
        require(merged && merged->record.genre.empty() && merged->record.developer=="Verified Studio","Conflicting field must stay missing without discarding agreed data");
        variants={sparse,rich};variants[1].region="USA";
        require(MetadataIndex(variants).find(sparse.sha1,128)->record.developer.empty(),"Different regions were merged");
        variants[1]=rich;variants[1].size=256;
        require(MetadataIndex(variants).find(sparse.sha1,128)->record.developer.empty(),"Different ROM sizes were merged");
        variants[1]=rich;variants[1].name="Fixture (Europe) (Rev 1)";
        require(MetadataIndex(variants).find(sparse.sha1,128)->record.developer.empty(),"Different revisions were merged");
        variants={sparse,rich};variants[0].region.clear();
        require(MetadataIndex(variants).find(sparse.sha1,128)->record.developer.empty(),"Unknown region must not be guessed");
        variants={sparse,rich};variants[1].sha1=sparse.sha1;
        require(MetadataIndex(variants).find(sparse.sha1,128)->record.developer=="Verified Studio","Duplicate exact-hash records lost complementary metadata");
        variants[1].name="Another game";
        require(!MetadataIndex(variants).find(sparse.sha1,128),"Conflicting names for same hash must reject identity");
        variants={sparse,rich};variants[0].developer="Exact Studio";
        require(MetadataIndex(variants).find(sparse.sha1,128)->record.developer=="Exact Studio","Enrichment replaced exact source data");
        std::cout << "Hash matching, bounded RDB, visibility, cache and safe XML tests passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
