#include "scrape/LibretroScraper.h"
#include "scrape/RdbReader.h"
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
static std::string database(bool ambiguous=false) {
    auto record=[](const std::string& name) {
        std::string out(1,static_cast<char>(0x88));
        out+=text("name")+text(name)+text("developer")+text("Fixture Studio");
        out+=text("genre")+text("Puzzle")+text("sha1")+text("a9993e364706816aba3e25717850c26c9cd0d89d");
        out+=text("releaseyear")+std::string("\xcd\x07\xc5",3);
        out+=text("size")+std::string(1,3);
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
        std::cout << "Hash matching, bounded RDB, visibility, cache and safe XML tests passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
