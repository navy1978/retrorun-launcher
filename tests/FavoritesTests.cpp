#include "library/FavoriteCollection.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

static void require(bool value,const char* message) { if(!value)throw std::runtime_error(message); }
int main()
{
    namespace fs=std::filesystem;
    const auto root=fs::temp_directory_path()/("retrorun-favorites-"+std::to_string(getpid()));
    struct Cleanup { fs::path path; ~Cleanup(){std::error_code e;fs::remove_all(path,e);} } cleanup{root};
    try {
        fs::create_directories(root/"roms");
        const auto file=root/"config/favorites.xml";
        Game game;game.path=(root/"roms/A & B.gb").string();game.name="A & B";
        std::ofstream(game.path)<<"synthetic ROM fixture";
        const std::string metadata="<gameList><game><path>./A &amp; B.gb</path><name>A &amp; B</name><favorite>true</favorite><desc>Keep me</desc></game></gameList>";
        std::ofstream(root/"roms/gamelist.xml")<<metadata;
        FavoriteStore store;store.load(file);
        require(!store.isFavorite("gb",game),"Default favorite should be false");
        game.favorite=true;
        require(store.isFavorite("gb",game),"Existing gamelist favorite ignored");
        store.toggle("gb",game);
        require(!store.isFavorite("gb",game),"Cannot remove imported favorite");
        FavoriteStore reloaded;reloaded.load(file);
        require(!reloaded.isFavorite("gb",game),"False override did not survive restart");
        require(reloaded.isFavorite("other",game),"Favorite leaked across systems");
        reloaded.toggle("gb",game);
        require(reloaded.isFavorite("gb",game),"Toggle back failed");
        game.favorite=false;
        require(reloaded.isFavorite("gb",game),"User preference lost after metadata refresh");
        FavoriteStore persisted;persisted.load(file);
        require(persisted.isFavorite("gb",game),"Saved path/escaping did not round-trip");
        System first;first.name="gb";first.path=(root/"roms").string();first.extensions={".gb"};
        System second=first;second.name="second";
        GameLibrary library;library.setCacheDirectory(root/"cache");
        auto collection=collectFavorites(library,persisted,{first,second},root);
        require(collection.size()==2 && collection[0].system=="gb" && collection[1].system=="second",
                "Collection lost system identity for shared paths");
        require(collection[0].game.path==game.path && collection[0].game.description=="Keep me" &&
                collection[0].game.name==game.name,"Collection changed ROM identity or metadata");
        require(collection[0].game.favorite && collection[1].game.favorite,"Collection entries missing stars");
        const auto snapshot=library.games(first,root);
        persisted.toggle("second",collection[1].game); // imported true -> false override
        require(collectFavorites(library,persisted,{first,second},root).size()==1,"Removal left a stale collection row");
        require(library.games(first,root)==snapshot,"Favorite change invalidated ROM snapshot");
        std::ifstream in(root/"roms/gamelist.xml");
        require(std::string((std::istreambuf_iterator<char>(in)),{})==metadata,"Original metadata was modified");
        persisted.toggle("gb",game);
        require(collectFavorites(library,persisted,{first,second},root).empty(),"Empty favorites failed");
        // Failed atomic replacement must preserve the in-memory choice.
        fs::remove(file);fs::create_directory(file);
        bool failed=false;try {persisted.toggle("gb",game);}catch(const std::exception&){failed=true;}
        require(failed && !persisted.isFavorite("gb",game),"Failed write changed in-memory favorite");
        fs::remove(file);std::ofstream(file)<<"broken XML";
        failed=false;try{persisted.load(file);}catch(const std::exception&){failed=true;}
        require(failed && !persisted.isFavorite("gb",game),"Malformed XML replaced current state");
        std::cout<<"Favorites persistence, overrides, aggregation, identity, cache reuse and failed writes passed\n";
    } catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
