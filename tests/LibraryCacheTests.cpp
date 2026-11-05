#include "library/LibraryCache.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace fs = std::filesystem;
static void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
struct Fixture {
    fs::path root;
    Fixture() {
        auto name = (fs::temp_directory_path()/"retrorun-disk-cache-XXXXXX").string();
        auto path = mkdtemp(name.data()); if (!path) throw std::runtime_error("Fixture creation failed");
        root = path;
    }
    ~Fixture() { std::error_code error; fs::remove_all(root,error); }
};
static std::string read(const fs::path& path) {
    std::ifstream in(path,std::ios::binary); return {std::istreambuf_iterator<char>(in),{}};
}
static void write(const fs::path& path,const std::string& value) {
    std::ofstream(path,std::ios::binary).write(value.data(),value.size());
}
static void repairChecksum(std::string& file) {
    auto u32 = [&](int offset) { unsigned value=0; for(int i=0;i<4;++i) value|=static_cast<unsigned char>(file[offset+i])<<(8*i); return value; };
    const auto start=24+u32(8)+u32(12);
    std::uint64_t hash=UINT64_C(14695981039346656037);
    for(std::size_t i=start;i<file.size();++i) {hash^=static_cast<unsigned char>(file[i]);hash*=UINT64_C(1099511628211);}
    for(int i=0;i<8;++i)file[16+i]=static_cast<char>(hash>>(8*i));
}
int main() {
    try {
        Fixture fixture; const auto directory=fixture.root/"cache";
        LibraryCache cache(directory);
        Game game; game.name="Test & Unicode: café"; game.path="/fixture/Game.gb";
        game.systemId="gb";game.systemTitle="Game Boy";game.logicalRoot="roms/gb";game.relativePath="Game.gb";game.metadataState=MetadataState::Partial;game.artworkOrigin=ArtworkOrigin::Generated;
        game.description="A portable puzzle game with realistic metadata.\nA second line.";
        game.image="/fixture/images/game.png";game.marquee="/fixture/marquee.png";game.video="/fixture/video.mp4";
        game.developer="Fixture developer";game.publisher="Fixture publisher";game.genre="Puzzle";
        game.players="1-2";game.releaseDate="1989";game.rating=0.875f;game.playCount=24;game.favorite=true;
        require(!cache.load("key","rev"),"Missing cache accepted");
        require(cache.save("key","rev",{game}),"Cannot write cache");
        LibraryCache restarted(directory);
        auto loaded=restarted.load("key","rev");
        require(loaded && loaded->size()==1,"New cache instance cannot read saved games");
        const auto& actual=loaded->front();
        require(actual.name==game.name && actual.path==game.path && actual.description==game.description &&
            actual.image==game.image && actual.marquee==game.marquee && actual.video==game.video &&
            actual.developer==game.developer && actual.publisher==game.publisher && actual.genre==game.genre &&
            actual.players==game.players && actual.releaseDate==game.releaseDate && actual.rating==game.rating &&
            actual.playCount==game.playCount && actual.favorite==game.favorite && actual.systemId==game.systemId && actual.systemTitle==game.systemTitle && actual.logicalRoot==game.logicalRoot && actual.relativePath==game.relativePath && actual.metadataState==game.metadataState && actual.artworkOrigin==game.artworkOrigin,"Round trip lost a metadata field");
        require(!cache.load("key","changed"),"Stale revision accepted");
        const auto file=fs::directory_iterator(directory)->path();
        const auto original=read(file);
        require(cache.save("kez","rev",{}),"Second identity write failed");
        fs::path second;
        for(const auto& entry:fs::directory_iterator(directory)) if(entry.path()!=file) second=entry.path();
        write(second,original);
        require(!cache.load("kez","rev"),"Hash filename was trusted without full identity check");
        fs::remove(second);

        for(const auto length:{0u,7u,23u,31u}) {
            write(file,original.substr(0,length)); require(!cache.load("key","rev"),"Truncated cache accepted");
        }
        auto corrupt=original;corrupt.back()^=1;write(file,corrupt);
        require(!cache.load("key","rev"),"Corrupt payload checksum accepted");
        corrupt=original;corrupt[7]='9';write(file,corrupt);
        require(!cache.load("key","rev"),"Unknown format accepted");
        corrupt=original;
        const auto payload=24+std::string("key").size()+std::string("rev").size();
        for(int i=0;i<4;++i)corrupt[payload+i]=static_cast<char>(255);
        repairChecksum(corrupt);write(file,corrupt);
        require(!cache.load("key","rev"),"Unbounded game count accepted");
        corrupt=original;
        for(int i=0;i<4;++i)corrupt[payload+4+i]=static_cast<char>(255);
        repairChecksum(corrupt);write(file,corrupt);
        require(!cache.load("key","rev"),"Unbounded string length accepted");
        corrupt=original;corrupt[corrupt.size()-3]=2;repairChecksum(corrupt);write(file,corrupt);
        require(!cache.load("key","rev"),"Invalid boolean accepted");
        corrupt=original;corrupt.back()=3;repairChecksum(corrupt);write(file,corrupt);
        require(!cache.load("key","rev"),"Invalid artwork provenance accepted");
        corrupt=original;corrupt[corrupt.size()-2]=4;repairChecksum(corrupt);write(file,corrupt);
        require(!cache.load("key","rev"),"Invalid metadata state accepted");
        corrupt=original;corrupt.push_back('x');repairChecksum(corrupt);write(file,corrupt);
        require(!cache.load("key","rev"),"Trailing payload accepted");
        write(file,original);
        auto oversized=game;oversized.description.assign(1024*1024+1,'x');
        require(!cache.save("key","rev",{oversized}),"Oversized string accepted");
        require(cache.load("key","rev")->front().name==game.name,"Failed save destroyed valid cache");
        write(file.string()+".tmp.abandoned",original.substr(0,24));
        require(cache.load("key","rev").has_value(),"Interrupted staging file affected valid snapshot");
        write(directory/"unrelated.txt","keep");
        require(cache.clear() && !cache.load("key","rev"),"Clear failed to invalidate disk cache");
        require(read(directory/"unrelated.txt")=="keep","Clear deleted an unrelated file");
        require(cache.save("empty","revision",{}) && cache.load("empty","revision")->empty(),"Empty snapshot failed");
        write(fixture.root/"blocked","regular file");
        LibraryCache blocked(fixture.root/"blocked/subdir");
        require(!blocked.save("key","rev",{game}) && !blocked.load("key","rev"),"Unwritable cache did not fail safely");
        LibraryCache disabled;
        require(!disabled.save("key","rev",{game}) && !disabled.load("key","rev"),"Disabled cache touched disk");

        for(int i=0;i<70;++i) require(cache.save("entry-"+std::to_string(i),"rev",{game}),"Pruning write failed");
        std::size_t count=0;
        for(const auto& entry:fs::directory_iterator(directory)) if(entry.path().extension()==".bin") ++count;
        require(count<=64 && cache.load("entry-69","rev").has_value(),"Disk entry bound failed");
        Game large=game;
        for(auto* value:{&large.description,&large.image,&large.marquee,&large.video,&large.developer,&large.publisher,&large.genre})
            value->assign(900000,'x');
        for(int i=0;i<6;++i) require(cache.save("large-"+std::to_string(i),"rev",{large}),"Large bounded write failed");
        std::uintmax_t bytes=0;
        for(const auto& entry:fs::directory_iterator(directory)) if(entry.path().extension()==".bin") bytes+=entry.file_size();
        require(bytes<=32*1024*1024 && cache.load("large-5","rev").has_value(),"Disk byte budget failed");
        std::cout<<"Persistent round trip, stale/corrupt/interrupted data, atomic replacement and disk bounds passed\n";
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
