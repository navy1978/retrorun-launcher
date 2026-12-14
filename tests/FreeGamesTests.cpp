#include "freegames/FreeGames.h"
#include "testsuite/TestCatalog.h"
#include "library/RomScanner.h"
#include "ui/FileImage.h"
#include "library/GameLibrary.h"
#include "library/FreeGameIndex.h"
#include "launch/GameLauncher.h"
#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool value,const char* why){if(!value)throw std::runtime_error(why);}
template<class F>static void rejects(F f,const char* why){bool failed=false;try{f();}catch(...){failed=true;}require(failed,why);}
static void put(const fs::path& p,const std::string& s){fs::create_directories(p.parent_path());std::ofstream out(p,std::ios::binary);out<<s;}
static std::string read(const fs::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
static free_games::Transfer bytes(std::string text){return [text=std::move(text)](const auto&,const auto& sink,long,auto progress){for(std::size_t at=0;at<text.size();){const auto n=std::min<std::size_t>(17,text.size()-at);if(progress && !progress(at,text.size()))throw std::runtime_error("Download cancelled");sink(text.data()+at,n);at+=n;}if(progress && !progress(text.size(),text.size()))throw std::runtime_error("Download cancelled");};}
static std::string json(const free_games::Entry& e){return "{\"schema_version\":1,\"catalog_version\":\"fixture-1\",\"games\":[{\"id\":\"fixture\",\"title\":\"Own fixture\",\"system\":\"nes\",\"license\":\"Unlicense\",\"license_url\":\"https://example.invalid/license\",\"license_notice\":\"Original test fixture, no third-party game assets.\",\"source_url\":\"https://example.invalid/source\",\"download_url\":\"https://example.invalid/game\",\"sha256\":\""+e.sha256+"\",\"archive_type\":\"none\",\"install_mode\":\"direct\",\"launch_file\":\"own.nes\",\"version\":\"1\",\"download_bytes\":5,\"max_unpacked_bytes\":10000}]}";}
static std::string zip(const fs::path& p,const std::vector<std::pair<std::string,std::string>>& files,bool symlink=false){
 auto* a=archive_write_new();archive_write_set_format_zip(a);require(archive_write_open_filename(a,p.c_str())==ARCHIVE_OK,"ZIP fixture open");for(const auto& f:files){auto* entry=archive_entry_new();archive_entry_set_pathname(entry,f.first.c_str());archive_entry_set_filetype(entry,symlink?AE_IFLNK:AE_IFREG);archive_entry_set_perm(entry,0644);archive_entry_set_size(entry,symlink?0:f.second.size());if(symlink)archive_entry_set_symlink(entry,"../outside");require(archive_write_header(a,entry)==ARCHIVE_OK,"ZIP fixture header");if(!symlink)require(archive_write_data(a,f.second.data(),f.second.size())==static_cast<la_ssize_t>(f.second.size()),"ZIP fixture data");archive_entry_free(entry);}archive_write_close(a);archive_write_free(a);return read(p);
}
int main(int argc,char** argv){try{
 require(argc==2,"source required");char pattern[]="/tmp/rr-free-games-tests.XXXXXX";const fs::path root=fs::canonical(mkdtemp(pattern));struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}}cleanup{root};
 free_games::Entry e;e.id="fixture";e.title="Own fixture";e.system="nes";e.version="1";e.license="Unlicense";e.notice="Original fixture";e.licenseUrl="https://example.invalid/license";e.source="https://example.invalid/source";e.url="https://example.invalid/game";e.archive="none";e.mode="direct";e.launchFile="own.nes";e.bytes=5;e.unpackedBytes=10000;e.sha256="2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824";
 const auto text=json(e);require(free_games::parse(text).games.size()==1,"Catalog parse");
 for(const auto& invalid:{std::string("{}"),std::string("{\"schema_version\":1,\"schema_version\":1,\"games\":[]}"),text+"garbage",std::string("{\"schema_version\":1,\"catalog_version\":\"x\",\"games\":[,]}"),std::string("{\"schema_version\":1,\"catalog_version\":\"x\",\"games\":[],}")})rejects([&]{free_games::parse(invalid);},"Invalid JSON accepted");
 auto broken=text;broken.replace(broken.find("\"title\":\"Own fixture\""),21,"\"title\":123");rejects([&]{free_games::parse(broken);},"Wrong field type accepted");
 require(!free_games::safeRelative("../escape") && !free_games::safeRelative("C:\\escape") && !free_games::safeRelative("/escape") && free_games::safeRelative("folder/game.nes"),"Path validation");
 const auto cache=root/"cache/catalog.json";free_games::refresh("https://example.invalid/catalog",cache,bytes(text));require(free_games::load(cache).games.size()==1,"Validated cache");rejects([&]{free_games::refresh("https://example.invalid/catalog",cache,bytes("bad"));},"Bad refresh accepted");require(read(cache)==text,"Invalid refresh destroyed last known catalog");rejects([&]{free_games::refresh("http://example.invalid/catalog",cache,bytes(text));},"HTTP catalog accepted");
 System system;system.name="nes";system.fullName="NES";system.path=(root/"roms/nes").string();system.extensions={".nes"};fs::create_directories(system.path);put(fs::path(system.path)/"custom.nes","user-owned");put(fs::path(system.path)/"gamelist.xml","<gameList><game><path>./custom.nes</path><name>Preserved custom metadata</name></game></gameList>");
 GameLibrary library;library.setCacheDirectory(root/"library-cache");require(library.games(system,root)->size()==1,"Initial library snapshot");
 const auto first=free_games::install(e,system,root,{},bytes("hello"));
 require(read(first)=="hello" && free_games::installed(e,system,root),"Direct install/status");
 require(fs::exists(first.parent_path()/"RETROrun-LICENSE.txt"),"License missing");
 require(RomScanner::hasGames(system,root) && RomScanner::countGames(system,root)==1,"Catalog ROM leaked into system count");
 auto games=RomScanner().scan(system,root);
 require(games.size()==1 && games.front().name=="Preserved custom metadata","Catalog install changed the personal library");
 require(library.games(system,root)->size()==1,"Catalog ROM leaked into the cached library");
 put(first.parent_path()/"user-save.dat","KEEP");
 const auto second=free_games::install(e,system,root,{},bytes("hello"));
 require(first!=second && read(first.parent_path()/"user-save.dat")=="KEEP","Reinstall destroyed data");
 auto withArt=e;withArt.coverWidth=140;withArt.coverHeight=200;withArt.cover="https://example.invalid/cover.png";
 const auto pixels=read(fs::path(argv[1])/"resources/themes/default/icons/systems/ports.png");
 free_games::enrich(withArt,system,root,bytes(pixels));
 pugi::xml_document index;
 require(free_game_index::load(index,system.path),"Installed catalog index missing");
 const auto record=index.child("freeGames").find_child_by_attribute("game","id",e.id.c_str());
 const auto artwork=free_game_index::game(system.path,record);
 require(artwork && fs::equivalent(artwork->path,second) && !artwork->image.empty() &&
         read(second.parent_path()/"RETROrun-ARTWORK.image")==pixels && artwork->artworkOrigin==ArtworkOrigin::Original,
         "Installed catalog artwork or updated ROM missing from the catalog");
 auto* framed=readFileImage(artwork->image);
 require(framed && framed->w==358 && framed->h==512,"Cover aspect was not normalized");
 SDL_FreeSurface(framed);
 fs::remove(artwork->image);
 require(free_games::installed(e,system,root),"Missing optional artwork marked the game uninstalled");
 auto bad=e;bad.sha256=std::string(64,'0');rejects([&]{free_games::install(bad,system,root,{},bytes("hello"));},"Checksum mismatch accepted");require(free_games::installed(e,system,root),"Failed download changed manifest");rejects([&]{free_games::install(e,system,root,[](auto,auto){return false;},bytes("hello"));},"Cancellation ignored");rejects([&]{free_games::install(e,system,root,{},bytes("hel"));},"Interrupted download accepted");
 auto videoSystem=system;videoSystem.name="demoscene";videoSystem.path=(root/"roms/demos").string();videoSystem.extensions={".mov"};
 fs::create_directories(videoSystem.path);
 auto video=e;video.id="demo-video";video.system=videoSystem.name;video.mediaType="video";video.launchFile="demo.mov";video.releaseDate="19930000000000";
 bool videoChanged=false;
 rejects([&]{free_games::install(video,videoSystem,root,{},bytes("<html>error</html>"),&videoChanged);},"Unexpected video format accepted");
 require(!videoChanged && !free_games::installed(video,videoSystem,root,false),"Invalid video was published");
 const std::string movHeader("\0\0\0\x14" "ftypqt  ",12);
 const auto videoPath=free_games::install(video,videoSystem,root,{},bytes(movHeader),&videoChanged);
 require(videoChanged && read(videoPath)==movHeader && free_games::installed(video,videoSystem,root,false),"Changed video did not install with a warning");
 video.bytes=movHeader.size();video.unpackedBytes=video.bytes;video.sha256=emulator_tests::sha256File(videoPath);
 free_games::install(video,videoSystem,root,{},bytes(movHeader),&videoChanged);
 require(!videoChanged,"Matching video produced a warning");
 const auto installedVideo=free_games::install(video,videoSystem,root,{},bytes(movHeader));
 free_games::removeInstalled(video,videoSystem,root);
 require(!fs::exists(installedVideo) && !free_games::installed(video,videoSystem,root,false),"Removed video is still installed");
 require(fs::is_regular_file(videoPath),"Removal deleted a previous copy");
 free_games::removeInstalled(video,videoSystem,root);
 free_games::removeInstalled(e,system,root);
 require(!fs::exists(second) && read(first.parent_path()/"user-save.dat")=="KEEP" &&
         read(fs::path(system.path)/"custom.nes")=="user-owned","Removal altered data outside the current download");
 auto archive=e;archive.archive="zip";archive.mode="extract";auto data=zip(root/"safe.zip",{{"own.nes","hello"},{"data/file.txt","required data"}});archive.bytes=data.size();archive.sha256=emulator_tests::sha256File(root/"safe.zip");free_games::install(archive,system,root,{},bytes(data));require(free_games::installed(archive,system,root),"Multi-file ZIP install");
 for(const auto& path:{"../escape","/absolute","C:\\escape",".hidden"}){auto data=zip(root/"unsafe.zip",{{path,"bad"}});bad=archive;bad.bytes=data.size();bad.sha256=emulator_tests::sha256File(root/"unsafe.zip");rejects([&]{free_games::install(bad,system,root,{},bytes(data));},"Unsafe archive accepted");}
 data=zip(root/"link.zip",{{"own.nes",""}},true);bad=archive;bad.bytes=data.size();bad.sha256=emulator_tests::sha256File(root/"link.zip");rejects([&]{free_games::install(bad,system,root,{},bytes(data));},"Archive symlink accepted");
 data=zip(root/"bomb.zip",{{"own.nes",std::string(10001,'A')}});bad=archive;bad.bytes=data.size();bad.sha256=emulator_tests::sha256File(root/"bomb.zip");rejects([&]{free_games::install(bad,system,root,{},bytes(data));},"Decompression limit ignored");
 data=zip(root/"kept.zip",{{"GAME.COM","hello"},{"GAME.CFG","data"}});auto kept=e;kept.id="kept";kept.archive="zip";kept.mode="keep";kept.launchFile="game.zip";kept.bytes=data.size();kept.sha256=emulator_tests::sha256File(root/"kept.zip");system.extensions.push_back(".zip");auto keptPath=free_games::install(kept,system,root,{},bytes(data));require(read(keptPath)==data,"Compressed game was extracted unexpectedly");
 // Alternate DOS launch formats use the configured core, not a guessed ZIP rule.
 System dos;dos.name="dos";dos.path=(root/"roms/dos").string();dos.extensions={".com",".conf"};fs::create_directories(dos.path);
 auto dosEntry=e;dosEntry.id="dos-fixture";dosEntry.system="dos";dosEntry.archive="zip";dosEntry.mode="extract";dosEntry.launchFile="GAME.COM";dosEntry.coreLaunch={{"dosbox_pure_libretro","GAME.COM"},{"dosbox_svn_libretro","GAME.CONF"}};
 data=zip(root/"dos.zip",{{"GAME.COM","hello"},{"GAME.CONF","[autoexec]\nGAME.COM\n"}});dosEntry.bytes=data.size();dosEntry.sha256=emulator_tests::sha256File(root/"dos.zip");auto dosPath=free_games::install(dosEntry,dos,root,{},bytes(data));
 put(root/"cores/dosbox_pure_libretro.so","Original nonexecuted core fixture");put(root/"cores/dosbox_svn_libretro.so","Original nonexecuted core fixture");put(root/"cores/unsupported.so","Original nonexecuted core fixture");
 dos.retroRun=RetroRunConfig{};dos.retroRun->executable="/usr/bin/true";dos.retroRun->core=(root/"cores/dosbox_pure_libretro.so").string();Game dosGame;dosGame.path=dosPath.string();
 require(GameLauncher().prepare(dos,dosGame,root).arguments.back()==dosPath.string(),"DOSBox Pure COM launch changed");
 dos.retroRun->core=(root/"cores/dosbox_svn_libretro.so").string();require(GameLauncher().prepare(dos,dosGame,root).arguments.back()==(dosPath.parent_path()/"GAME.CONF").string(),"Traditional DOSBox CONF not selected");
 dos.retroRun->core=(root/"cores/unsupported.so").string();rejects([&]{GameLauncher().prepare(dos,dosGame,root);},"Unsupported DOS core was silently guessed");
 fs::remove(dosPath.parent_path()/"GAME.CONF");require(!free_games::installed(dosEntry,dos,root),"Missing required package file ignored");put(dosPath.parent_path()/"GAME.CONF","[autoexec]\nGAME.COM\n");
 auto upcoming=dosEntry;upcoming.version="2";require(!free_games::installed(upcoming,dos,root) && free_games::installed(upcoming,dos,root,false),"Available update status incorrect");
 auto confOnly=dos;confOnly.name="dos-conf";confOnly.path=(root/"roms/dos-conf").string();confOnly.extensions={".conf"};fs::create_directories(confOnly.path);auto confEntry=dosEntry;confEntry.system=confOnly.name;auto configured=free_games::install(confEntry,confOnly,root,{},bytes(data));require(configured.extension()==".CONF" && free_games::installed(confEntry,confOnly,root) && !RomScanner::hasGames(confOnly,root),"Configured extensions ignored for DOS package");
 const auto stage=fs::path(system.path)/"Free Games/.retrorun-free-stage.dead00";put(stage/".retrorun-owner","retrorun-free-games-stage-v1\n");put(stage/"partial","partial bytes");free_games::cleanupInterrupted(system,root);require(!fs::exists(stage),"Interrupted stage not reclaimed");
 auto invalid=e;invalid.launchFile="../outside.nes";rejects([&]{free_games::install(invalid,system,root,{},bytes("hello"));},"Installer trusted an unvalidated caller path");
 auto userFolder=system;userFolder.path=(root/"user-roms").string();put(fs::path(userFolder.path)/"Free Games/user.nes","USER ROM");rejects([&]{free_games::install(e,userFolder,root,{},bytes("hello"));},"Existing unmanaged folder was claimed");require(!fs::exists(fs::path(userFolder.path)/"Free Games/.retrorun-free-games.xml") && read(fs::path(userFolder.path)/"Free Games/user.nes")=="USER ROM","Unmanaged folder changed");
 auto unsafeSystem=system;unsafeSystem.path=(root/"unsafe-roms").string();fs::create_directories(unsafeSystem.path);put(root/"outside/keep","UNCHANGED");fs::create_directory_symlink(root/"outside",fs::path(unsafeSystem.path)/"Free Games");rejects([&]{free_games::install(e,unsafeSystem,root,{},bytes("hello"));},"Symlink installation folder accepted");require(read(root/"outside/keep")=="UNCHANGED","User data outside ROM root changed");
 if(geteuid()!=0){auto folder=fs::path(system.path)/"Free Games";const auto permissions=fs::status(folder).permissions();fs::permissions(folder,fs::perms::owner_read|fs::perms::owner_exec);rejects([&]{free_games::install(e,system,root,{},bytes("hello"));},"Read-only ROM folder accepted");fs::permissions(folder,permissions);}
 const auto bundled=free_games::load(fs::path(argv[1])/"resources/freegames/catalog.json");require(bundled.games.size()>=2,"Reviewed initial catalog missing");
 std::cout<<"Catalog/cache, direct/ZIP/multi-file/compressed installs, SHA256, cancellation, user-data preservation and archive confinement passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
