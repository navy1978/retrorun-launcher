#include "library/GameLibrary.h"
#include "library/SystemOrder.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace fs = std::filesystem;
static void require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}
struct Fixture {
    fs::path root;
    Fixture() {
        auto name = (fs::temp_directory_path() / "retrorun-library-XXXXXX").string();
        const auto path = mkdtemp(name.data());
        if (!path) throw std::runtime_error("Cannot create fixture");
        root = path;
    }
    ~Fixture() { std::error_code error; fs::remove_all(root, error); }
    System system(const std::string& name) {
        fs::create_directories(root / name);
        std::ofstream(root / name / "Game.gb") << "fixture";
        System result; result.name = name; result.path = name;
        result.extensions = {".gb"};
        return result;
    }
    void metadata(const System& system, const std::string& title) {
        const auto path = root / system.path / "gamelist.xml";
        std::ofstream(path) << "<gameList><game><path>./Game.gb</path><name>" << title
            << "</name><developer>Fixture studio</developer><favorite>true</favorite>"
               "<desc>Existing description</desc></game></gameList>";
    }
};

int main()
{
    try {
        std::vector<System> systems(5);
        systems[0].name="snes";systems[0].fullName="Super Nintendo";
        systems[1].name="gb-z";systems[1].fullName="game boy";
        systems[2].name="arcade";systems[2].fullName="Arcade";
        systems[3].name="gb-a";systems[3].fullName="Game Boy";
        systems[4].name="Mega Drive"; // Missing display name falls back to ID.
        sortSystemsByDisplayName(systems);
        const char* expected[]={"arcade","gb-a","gb-z","Mega Drive","snes"};
        for(std::size_t i=0;i<systems.size();++i)require(systems[i].name==expected[i],"Systems are not ordered by case-insensitive display name");
        Fixture fixture;
        auto ordered=fixture.system("ordered");
        const std::string description(4096,'d');
        {
            std::ofstream xml(fixture.root/"ordered/gamelist.xml");
            xml<<"<gameList><game><path>./Game.gb</path><name>ALPHA 2</name><desc>"<<description
                <<"</desc><developer>Studio</developer><publisher>Publisher</publisher><genre>Puzzle</genre>"
                  "<players>2</players><releasedate>19900101T000000</releasedate><rating>0.75</rating>"
                  "<playcount>12</playcount><favorite>true</favorite><image>./images/cover.png</image>"
                  "<marquee>./images/title.png</marquee><video>./videos/demo.mp4</video></game></gameList>";
        }
        for(const char* name:{"alpha","Alpine","zebra"})std::ofstream(fixture.root/"ordered"/(std::string(name)+".gb"));
        const auto sorted=RomScanner{}.scan(ordered,fixture.root);
        require(sorted.size()==4 && sorted[0].name=="alpha" && sorted[1].name=="ALPHA 2" &&
            sorted[2].name=="Alpine" && sorted[3].name=="zebra","Case-insensitive prefix ordering changed");
        const auto& transferred=sorted[1];
        require(transferred.path==(fixture.root/"ordered/Game.gb").string() && transferred.description==description &&
            transferred.developer=="Studio" && transferred.publisher=="Publisher" && transferred.genre=="Puzzle" &&
            transferred.players=="2" && transferred.releaseDate=="19900101T000000" && transferred.rating==0.75f &&
            transferred.playCount==12 && transferred.favorite &&
            transferred.image==(fixture.root/"ordered/images/cover.png").string() &&
            transferred.marquee==(fixture.root/"ordered/images/title.png").string() &&
            transferred.video==(fixture.root/"ordered/videos/demo.mp4").string(),"Scanner lost metadata or media paths");
        require(RomScanner{}.scan(ordered,fixture.root,false)[2].name=="Game","Metadata-free filename fallback changed");
        auto counted=fixture.system("counts");
        std::ofstream(fixture.root/"counts/Second.GB") << "fixture";
        std::ofstream(fixture.root/"counts/cover.png") << "not a ROM";
        std::ofstream(fixture.root/"counts/archive.zip") << "not configured";
        fs::create_directories(fixture.root/"counts/directory.gb");
        std::ofstream(fixture.root/"counts/directory.gb/nested.gb") << "nested";
        require(RomScanner::countGames(counted,fixture.root)==2 &&
                RomScanner{}.scan(counted,fixture.root,false).size()==2,
                "Count must match discovery: uppercase extensions, regular files, no recursion");
        fs::remove(fixture.root/"counts/Second.GB");
        require(RomScanner::countGames(counted,fixture.root)==1,"Deleted ROM stayed in count");
        counted.extensions={".nes"};
        require(RomScanner::countGames(counted,fixture.root)==0,"Count ignored configured extensions");
        counted.path="missing-count-directory";
        bool countFailed=false;
        try {RomScanner::countGames(counted,fixture.root);} catch(const fs::filesystem_error&) {countFailed=true;}
        require(countFailed,"Missing directory must not report a successful zero count");
        System psx; psx.name="psx"; psx.path="psx"; psx.extensions={".cue",".chd"};
        const auto disc=fixture.root/"psx/Bust A Move";
        fs::create_directories(disc);
        std::ofstream(disc/"Game.cue") << "fixture";
        std::ofstream(disc/"Track 01.bin") << "track";
        fs::create_directories(fixture.root/"psx/images");
        std::ofstream(fixture.root/"psx/images/ignored.chd") << "ignore";
        fs::create_directory_symlink(fixture.root/"psx",disc/"loop");
        require(RomScanner::hasGames(psx,fixture.root) && RomScanner::countGames(psx,fixture.root)==1,
                "Nested CUE must be visible once, without tracks/artwork/symlink recursion");
        GameLibrary discs; discs.setCacheDirectory(fixture.root/"disc-cache");
        const auto initialDisc=discs.games(psx,fixture.root);
        require(initialDisc->size()==1 && initialDisc->front().path==(disc/"Game.cue").string(),"Nested disc path lost");
        require(discs.games(psx,fixture.root)==initialDisc,"Unchanged disc list lost memory cache");
        GameLibrary discRestart; discRestart.setCacheDirectory(fixture.root/"disc-cache");
        require(discRestart.games(psx,fixture.root)->size()==1 && std::string(discRestart.lastLoadSource())=="disk cache","Nested disc disk cache not reused");
        const auto rootTime=fs::last_write_time(fixture.root/"psx");
        std::ofstream(disc/"Second.CHD") << "fixture";
        fs::last_write_time(disc,fs::last_write_time(disc)+std::chrono::seconds(4));
        require(fs::last_write_time(fixture.root/"psx")==rootTime && discs.games(psx,fixture.root)->size()==2,
                "Nested folder change did not invalidate cache");
        auto gb = fixture.system("gb");
        auto gbc = fixture.system("gbc");
        auto gba = fixture.system("gba");
        fixture.metadata(gb, "Original title");
        GameLibrary library(1024 * 1024, 2);
        const auto first = library.games(gb, fixture.root);
        require(first->size() == 1 && first->front().name == "Original title" &&
                first->front().favorite && first->front().description == "Existing description",
                "Metadata was not preserved");
        require(library.games(gb, fixture.root) == first, "Unchanged library was rescanned/copied");
        const auto color = library.games(gbc, fixture.root);
        require(library.games(gb, fixture.root) == first, "Returning to cached system must reuse snapshot");
        library.games(gba, fixture.root);
        require(library.games(gb, fixture.root) == first, "LRU evicted most recently used snapshot");
        require(library.games(gbc, fixture.root) != color, "LRU failed to evict least recently used snapshot");
        require(color->size() == 1, "Eviction invalidated snapshot still owned by a view");

        const auto old = library.games(gb, fixture.root);
        fixture.metadata(gb, "A changed and longer title");
        const auto changed = library.games(gb, fixture.root);
        require(changed != old && changed->front().name == "A changed and longer title",
                "Metadata edit did not invalidate cached data");
        require(old->front().name == "Original title", "Published snapshot was mutated");
        const auto xml = fixture.root / "gb/gamelist.xml";
        const auto previousTime = fs::last_write_time(xml);
        fixture.metadata(gb, "B changed and longer title"); // Same length, mtime alone must detect edit.
        fs::last_write_time(xml, previousTime + std::chrono::seconds(4));
        require(library.games(gb, fixture.root)->front().name == "B changed and longer title",
                "Same-size metadata edit was not detected");
        std::ofstream(fixture.root / "gb/Second.gb") << "fixture";
        const auto directoryTime = fs::last_write_time(fixture.root / "gb");
        fs::last_write_time(fixture.root / "gb", directoryTime + std::chrono::seconds(4));
        require(library.games(gb, fixture.root)->size() == 2, "Added ROM did not invalidate list");
        fs::remove(fixture.root / "gb/Second.gb");
        fs::last_write_time(fixture.root / "gb", directoryTime + std::chrono::seconds(8));
        require(library.games(gb, fixture.root)->size() == 1, "Deleted ROM stayed visible");
        fs::remove(xml);
        require(library.games(gb, fixture.root)->front().name == "Game", "Deleted metadata stayed cached");
        require(library.games(gb, fixture.root) == library.games(gb, fixture.root),
                "Missing metadata should still allow caching");

        auto filtered = gb; filtered.extensions = {".nes"};
        require(library.games(filtered, fixture.root)->empty(), "Extension configuration reused wrong list");
        Fixture other;
        other.system("gb"); other.metadata(gb, "Other root");
        require(library.games(gb, other.root)->front().name == "Other root",
                "Relative ROM paths ignored configuration directory");
        auto relocated = gb; relocated.path = "gbc";
        require(library.games(relocated, fixture.root)->front().path == color->front().path,
                "Changed ROM directory reused wrong list");

        const auto beforeClear = library.games(gb, fixture.root);
        library.clear();
        require(library.games(gb, fixture.root) != beforeClear, "Explicit refresh did not invalidate cache");
        GameLibrary tiny(1);
        const auto oversized = tiny.games(gb, fixture.root);
        require(tiny.games(gb, fixture.root) != oversized, "Oversized list retained beyond budget");
        GameLibrary disabled(1024 * 1024, 0);
        const auto disabledFirst = disabled.games(gb, fixture.root);
        require(disabled.games(gb, fixture.root) != disabledFirst, "Zero system limit retained a snapshot");
        auto absent = gb; absent.path = "missing";
        const auto missing = library.games(absent, fixture.root);
        require(missing->empty(), "Missing system directory must be empty");
        fs::create_directories(fixture.root / "missing");
        std::ofstream(fixture.root / "missing/Found.gb") << "fixture";
        require(library.games(absent, fixture.root)->size() == 1, "Missing directory cached indefinitely");
        const auto cacheDirectory = fixture.root / "persistent";
        GameLibrary writer;
        writer.setCacheDirectory(cacheDirectory);
        const auto saved = writer.games(gb, fixture.root);
        require(std::string(writer.lastLoadSource()) == "scan", "First persistent load must scan");
        GameLibrary restarted;
        restarted.setCacheDirectory(cacheDirectory);
        restarted.clear(false); // Application startup preserves persisted entries.
        const auto persisted = restarted.games(gb, fixture.root);
        require(std::string(restarted.lastLoadSource()) == "disk cache" &&
                persisted->front().path == saved->front().path, "Process restart did not reuse disk cache");
        require(restarted.games(gb, fixture.root) == persisted &&
                std::string(restarted.lastLoadSource()) == "memory cache", "RAM cache did not take precedence");
        fixture.metadata(gb, "New metadata after process exit");
        GameLibrary afterEdit; afterEdit.setCacheDirectory(cacheDirectory);
        require(afterEdit.games(gb, fixture.root)->front().name == "New metadata after process exit" &&
                std::string(afterEdit.lastLoadSource()) == "scan", "Persistent cache accepted stale metadata");
        afterEdit.clear();
        require(afterEdit.games(gb, fixture.root)->front().name == "New metadata after process exit" &&
                std::string(afterEdit.lastLoadSource()) == "scan", "Explicit refresh reused disk snapshot");
        for (const auto& entry : fs::directory_iterator(cacheDirectory)) std::ofstream(entry.path()) << "partial";
        GameLibrary corrupt; corrupt.setCacheDirectory(cacheDirectory);
        require(corrupt.games(gb, fixture.root)->size() == 1 &&
                std::string(corrupt.lastLoadSource()) == "scan", "Corrupt cache did not fall back to scanner");
        GameLibrary repaired; repaired.setCacheDirectory(cacheDirectory);
        repaired.games(gb, fixture.root);
        require(std::string(repaired.lastLoadSource()) == "disk cache", "Invalid snapshot was not replaced");
        std::ofstream(fixture.root/"not-a-directory") << "file";
        GameLibrary unwritable; unwritable.setCacheDirectory(fixture.root/"not-a-directory/cache");
        require(unwritable.games(gb, fixture.root)->size() == 1, "Optional cache failure blocked ROM list");
        std::cout << "Lazy snapshots, invalidation, LRU limits and ownership passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
