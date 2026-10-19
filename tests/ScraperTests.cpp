#include "scrape/LibretroScraper.h"
#include "scrape/RdbReader.h"
#include "scrape/MetadataIndex.h"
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
