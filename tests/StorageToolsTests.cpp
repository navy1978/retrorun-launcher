#include "platform/StorageTools.h"
#include "platform/GameFileInfo.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){
    try{
        auto pattern=(fs::temp_directory_path()/"retrorun-storage-tools-XXXXXX").string();
        const char* made=mkdtemp(pattern.data());require(made,"Temporary storage failed");const fs::path root=made;
        struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
        fs::create_directories(root/"games/gb/nested");fs::create_directories(root/"outside");
        const auto write=[&](const fs::path& path,const std::string& bytes){std::ofstream f(path,std::ios::binary);f.write(bytes.data(),bytes.size());};
        const std::string apple("\0\5\26\7\0\2\0\0",8),store("\0\0\0\1Bud1",8);
        write(root/"games/gb/._game.gb",apple);write(root/"games/.DS_Store",store);
        write(root/"games/gb/game.gb","user ROM");write(root/"games/gb/._notes","user text");
        write(root/"outside/.DS_Store",store);fs::create_directory_symlink(root/"outside",root/"games/escape");
        fs::create_directory_symlink(root/"games",root/"games/gb/loop");
        fs::create_symlink(root/"outside/.DS_Store",root/"games/gb/._link");
        fs::create_directories(root/"games/nes");
        const auto roots=discoverStorageRoots({{root/"games/gb","Game Boy",true},{root/"games/gb","Alias",true},{root/"missing","Missing",true},{root/"games/nes","NES",true}});
        require(roots.size()==3 && roots[0].path==root/"games" && roots[0].name.empty() && roots[1].name=="Game Boy","Configured roots must deduplicate aliases and retain safe common storage");
        const auto listing=listStorageDirectory(root/"games",root/"games/gb");
        require(listing.error.empty() && listing.entries.size()==4 && listing.entries[0].directory,"Browser must list folders first and skip symlinks");
        require(!listStorageDirectory(root/"games",root/"outside").error.empty(),"Browser escaped configured storage root");
        MacMetadataCleanup cleaner;cleaner.begin({root/"games"});cleaner.cancel();cleaner.tick();
        require(fs::exists(root/"games/.DS_Store"),"Cancelled cleanup still removed files");
        cleaner.begin({root/"games",root/"games/gb",root/"games"});
        unsigned iterations=0;while(cleaner.running()){cleaner.tick();require(++iterations<1000,"Cleanup did not finish");}
        require(cleaner.removed()==2 && cleaner.skipped()==1 && !cleaner.partial(),"Cleanup counts or overlap-root handling failed");
        require(fs::exists(root/"games/gb/game.gb") && fs::exists(root/"games/gb/._notes") && fs::exists(root/"outside/.DS_Store"),"Cleanup removed user data or followed a link");
        require(fs::is_symlink(root/"games/gb/._link"),"Cleanup removed a symlink");
        const auto folder=readGameFileInfo(root/"games/gb/game.gb",root/"games");
        require(folder.bytes==8 && folder.folderBytes==17 && folder.folderPartial && folder.folder==root/"games/gb",
            "Folder facts must include actual files and exclude child symlinks");
        fs::create_directory(root/"large");for(int i=0;i<600;++i)write(root/"large"/std::to_string(i),"");
        const auto bounded=listStorageDirectory(root/"large",root/"large");
        require(bounded.partial && bounded.entries.size()==512,"File browser listing must remain bounded");
        std::cout<<"Bounded browsing, confirmed-work backend, macOS signatures, cancellation and symlink isolation passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
