#include "FreeGames.h"
#include "platform/StorageMountGuard.h"
#include "../testsuite/TestCatalog.h"
#include "../StorageWriteLock.h"
#include "../ArchiveExtract.h"
#include "../NewEntry.h"
#include "../BackupEvents.h"
#include "library/FreeGameIndex.h"
#include "library/RomScanner.h"
#include <archive.h>
#include <archive_entry.h>
#include <sys/statvfs.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <array>
#include <set>
#include <ctime>
#include <algorithm>
#include <memory>
#include <fstream>
#include <csignal>
#include <sstream>
#include <string_view>
#include <iostream>
#include <chrono>
namespace free_games {
namespace fs=std::filesystem;
namespace {
struct Fd{int fd=-1;~Fd(){if(fd>=0)close(fd);}};
volatile std::sig_atomic_t cancelled=0;
void cancel(int){cancelled=1;}
void fail(const char* text){throw std::runtime_error(text);}
void writeAll(int fd,const char* data,std::size_t n){while(n){if(cancelled)fail("Download cancelled");auto done=write(fd,data,n);if(done<0 && errno==EINTR)continue;if(done<=0)fail("Cannot write game; check available storage");data+=done;n-=done;}}
void save(pugi::xml_document& doc,const fs::path& file){std::ostringstream out;doc.save(out,"",pugi::format_raw);auto pattern=file.string()+".XXXXXX";Fd fd{mkstemp(pattern.data())};if(fd.fd<0)fail("Cannot save installed games");try{const auto text=out.str();if(text.size()>1024*1024)fail("Installed games index exceeds its size limit");writeAll(fd.fd,text.data(),text.size());if(fsync(fd.fd) || rename(pattern.c_str(),file.c_str()))fail("Cannot publish installed games");}catch(...){unlink(pattern.c_str());throw;}}
// A changed download must still identify as the video container advertised in the catalog.
bool matchesVideoContainer(const fs::path& package,const fs::path& launchFile){
 std::array<char,12> header{};
 std::ifstream input(package,std::ios::binary);
 if(!input.read(header.data(),header.size()))return false;
 const std::string_view bytes(header.data(),header.size());
 auto ext=launchFile.extension().string();
 std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});
 if(ext==".avi")return bytes.substr(0,4)=="RIFF" && bytes.substr(8,4)=="AVI ";
 if(ext==".mov" || ext==".mp4")return bytes.substr(4,4)=="ftyp";
 if(ext==".mkv" || ext==".webm")return bytes.substr(0,4)=="\x1a\x45\xdf\xa3";
 if(ext==".mpg" || ext==".mpeg")return bytes.substr(0,4)==std::string_view("\0\0\x01\xba",4);
 return false;
}
void cleanupStages(const fs::path& storage){
 unsigned examined=0;
 for(const auto& entry:fs::directory_iterator(storage)){
  if(++examined>8192)break;const auto name=entry.path().filename().string();
  if(name.rfind(".retrorun-free-stage.",0)!=0 || entry.is_symlink() || !entry.is_directory())continue;
  struct stat info{};if(lstat(entry.path().c_str(),&info) || info.st_uid!=geteuid())continue;
  std::ifstream marker(entry.path()/".retrorun-owner");std::string signature;std::getline(marker,signature);
  if(signature=="retrorun-free-games-stage-v1"){std::error_code error;fs::remove_all(entry.path(),error);}
 }
}
bool extension(const std::string& name,const System& system){auto ext=fs::path(name).extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});for(auto allowed:system.extensions){std::transform(allowed.begin(),allowed.end(),allowed.begin(),[](unsigned char c){return std::tolower(c);});if(ext==allowed)return true;}return false;}
void preflight(int fd,const Entry& e){
 std::unique_ptr<archive,decltype(&archive_read_free)> a(archive_read_new(),archive_read_free);archive_read_support_format_zip(a.get());archive_read_support_filter_none(a.get());if(archive_read_open_fd(a.get(),fd,32768)!=ARCHIVE_OK)fail("Invalid ZIP package");
 archive_entry* item=nullptr;unsigned count=0;std::uint64_t bytes=0;std::set<std::string> names;int status;
 while((status=archive_read_next_header(a.get(),&item))==ARCHIVE_OK){
  if(cancelled)fail("Download cancelled");if(++count>4096)fail("Package contains too many files");const char* name=archive_entry_pathname_utf8(item);if(!name)fail("Invalid archive filename");std::string path=name;while(!path.empty() && path.back()=='/')path.pop_back();
  if(!safeRelative(path) || !names.insert(path).second || archive_entry_symlink(item) || archive_entry_hardlink(item) || archive_entry_is_encrypted(item))fail("Unsafe or duplicate archive entry");
  const auto type=archive_entry_filetype(item);if(type!=AE_IFREG && type!=AE_IFDIR)fail("Unsupported archive entry");const auto size=archive_entry_size(item);if(size<0 || std::uint64_t(size)>e.unpackedBytes-bytes)fail("Package exceeds its decompression limit");bytes+=size;
  if(archive_read_data_skip(a.get())!=ARCHIVE_OK)fail("Corrupt ZIP package");
 }if(status!=ARCHIVE_EOF || !count)fail("Corrupt ZIP package");
}
std::string downloadArtwork(const Entry& e,const fs::path& content,Transfer transfer){
 // Artwork belongs to the package, not the disposable preview cache. A missing
 // remote image must not discard an otherwise verified game installation.
 bool created=false;std::string artwork;const auto artworkUrl=e.cover.empty()?e.screenshot:e.cover;
 if(!artworkUrl.empty())try{
  backup_events::phase("artwork","Downloading game artwork...");std::string image;
  transfer(artworkUrl,[&](const char* data,std::size_t n){if(cancelled)fail("Download cancelled");if(n>2*1024*1024-image.size())fail("Artwork exceeds size limit");image.append(data,n);},15,[&](auto,auto){return !cancelled;});
  const bool png=image.size()>=24 && image.compare(0,8,"\x89PNG\r\n\x1a\n",8)==0;
  const bool jpeg=image.size()>=3 && (unsigned char)image[0]==255 && (unsigned char)image[1]==216 && (unsigned char)image[2]==255;
  if(!png && !jpeg)fail("Unsupported game artwork");
  if(png){auto u32=[&](int offset){return (std::uint32_t)(unsigned char)image[offset]<<24 | (std::uint32_t)(unsigned char)image[offset+1]<<16 | (std::uint32_t)(unsigned char)image[offset+2]<<8 | (unsigned char)image[offset+3];};const auto w=u32(16),h=u32(20);if(!w || !h || w>2048 || h>2048 || std::uint64_t(w)*h>4*1024*1024)fail("Artwork dimensions exceed limit");}
  artwork="RETROrun-ARTWORK.image";Fd output{open((content/artwork).c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0644)};if(output.fd<0)fail("Cannot save game artwork");created=true;writeAll(output.fd,image.data(),image.size());if(fsync(output.fd))fail("Cannot save game artwork");
 }catch(const std::exception& error){std::cerr<<"Free Games artwork: "<<error.what()<<'\n';std::error_code ignored;if(created)fs::remove(content/"RETROrun-ARTWORK.image",ignored);artwork.clear();}
 if(cancelled)fail("Download cancelled");
 return artwork;
}

}
void cleanupInterrupted(const System& system,const fs::path& config){
 Fd lock{storageWriteLock()};const auto root=fs::canonical(RomScanner::resolveRomPath(system,config));requireGameStorageMount(root,true);struct statvfs rootSpace{};if(statvfs(root.c_str(),&rootSpace)==0 && (rootSpace.f_flag&ST_RDONLY))fail("Game storage is read-only");const auto storage=root/"Free Games";
 std::error_code ec;if(fs::is_directory(storage,ec) && !fs::is_symlink(fs::symlink_status(storage,ec)))cleanupStages(storage);
}
bool installed(const Entry& e,const System& system,const fs::path& config,bool current){
 pugi::xml_document doc;const auto root=RomScanner::resolveRomPath(system,config);if(!free_game_index::load(doc,root))return false;
 auto item=doc.child("freeGames").find_child_by_attribute("game","id",e.id.c_str());
 if(!item || (current && (e.version!=item.attribute("version").value() || e.sha256!=item.attribute("sha256").value())) || !free_game_index::game(root,item))return false;
 const std::string bundle=item.attribute("bundle").value();if(!safeRelative(bundle))return false;
 for(auto file:item.children("file")){if(!file.attribute("required").as_bool(true))continue;const auto relative=std::string(file.attribute("path").value());if(!safeRelative(relative))return false;std::error_code ec;if(!fs::is_regular_file(root/bundle/relative,ec) || ec)return false;}return true;
}
void removeInstalled(const Entry& e,const System& system,const fs::path& config){
 validateEntry(e);
 if(e.system!=system.name)fail("Catalog system does not match configured system");
 Fd lock{storageWriteLock()};
 cancelled=0;
 const auto root=fs::canonical(RomScanner::resolveRomPath(system,config));
 requireGameStorageMount(root,true);
 const auto storage=root/"Free Games";
 pugi::xml_document doc;
 if(!free_game_index::load(doc,root))fail("Installed game index unavailable");
 auto records=doc.child("freeGames");
 const auto item=records.find_child_by_attribute("game","id",e.id.c_str());
 if(!item)return;
 const std::string bundle=item.attribute("bundle").value();
 const auto name=fs::path(bundle).filename().string();
 const std::string digest=item.attribute("sha256").value();
 const auto prefix=e.id+"-"+digest.substr(0,8)+"-";
 const auto game=free_game_index::game(root,item);
 const auto content=storage/name;
 if(!safeRelative(bundle) || fs::path(bundle).parent_path()!="Free Games" ||
    name.rfind(prefix,0)!=0 || name.size()!=prefix.size()+6 || !game ||
    !safeRelative(fs::path(game->path).lexically_relative(content).generic_string()) ||
    !fs::is_directory(fs::symlink_status(content)))fail("Unsafe installed game folder");
 for(auto other:records.children("game"))
  if(other!=item && bundle==other.attribute("bundle").value())fail("Shared installed game folder");
 auto pattern=(storage/".retrorun-remove.XXXXXX").string();
 if(!mkdtemp(pattern.data()))fail("Cannot stage download removal");
 const fs::path staging=pattern;
 try{fs::rename(content,staging/"content");}
 catch(...){fs::remove(staging);throw;}
 try{
  records.remove_child(item);
  auto revision=records.attribute("revision");
  if(!revision)revision=records.append_attribute("revision");
  revision.set_value(staging.filename().c_str());
  save(doc,storage/".retrorun-free-games.xml");
 }catch(...){
  fs::rename(staging/"content",content);
  fs::remove(staging);
  throw;
 }
 fs::remove_all(staging);
}
void enrich(const Entry& e,const System& system,const fs::path& config,Transfer transfer){
 validateEntry(e);if(e.system!=system.name)fail("Catalog system does not match configured system");
 Fd lock{storageWriteLock()};cancelled=0;const auto root=fs::canonical(RomScanner::resolveRomPath(system,config));pugi::xml_document doc;if(!free_game_index::load(doc,root))fail("Installed game index unavailable");auto records=doc.child("freeGames"),item=records.find_child_by_attribute("game","id",e.id.c_str());auto game=free_game_index::game(root,item);if(!game)fail("Installed game missing");if(!game->image.empty() && fs::path(game->image).filename()!="RETROrun-ARTWORK.image")return;
 const std::string bundle=item.attribute("bundle").value();if(!safeRelative(bundle))fail("Unsafe installed game folder");const auto content=root/bundle;
 auto artwork=fs::is_regular_file(content/"RETROrun-ARTWORK.image")?std::string("RETROrun-ARTWORK.image"):downloadArtwork(e,content,transfer);if(!artwork.empty())try{artwork=frameArtwork(e,system,config,content,artwork);}catch(const std::exception& error){std::cerr<<"Free Games framing: "<<error.what()<<'\n';artwork.clear();}if(artwork.empty())return;auto image=item.attribute("image");if(!image)image=item.append_attribute("image");image.set_value((bundle+"/"+artwork).c_str());auto file=item.append_child("file");file.append_attribute("path")=artwork.c_str();file.append_attribute("required")=false;auto revision=records.attribute("revision");if(!revision)revision=records.append_attribute("revision");revision.set_value((e.id+"-artwork-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())).c_str());save(doc,root/"Free Games/.retrorun-free-games.xml");
}

fs::path install(const Entry& e,const System& system,const fs::path& config,https_stream::Progress progress,Transfer transfer,bool* videoChanged){
 if(videoChanged)*videoChanged=false;
 validateEntry(e);const bool video=e.mediaType=="video";if(e.system!=system.name)fail("Catalog system does not match configured system");Fd lock{storageWriteLock()};cancelled=0;const auto old=std::signal(SIGTERM,cancel);using Handler=decltype(old);struct Signal{Handler previous;~Signal(){std::signal(SIGTERM,previous);}}signal{old};
 auto root=fs::canonical(RomScanner::resolveRomPath(system,config));requireGameStorageMount(root,true);struct statvfs rootSpace{};if(statvfs(root.c_str(),&rootSpace)==0 && (rootSpace.f_flag&ST_RDONLY))fail("Game storage is read-only");const auto storage=root/"Free Games";std::error_code ec;if(fs::is_symlink(fs::symlink_status(storage,ec)))fail("Unsafe game installation folder");fs::create_directory(storage);
 Fd parent{open(storage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC)};if(parent.fd<0)fail("Game storage unavailable or read-only");struct statvfs space{};if(fstatvfs(parent.fd,&space))fail("Cannot inspect game storage");if(space.f_flag&ST_RDONLY)fail("Game storage is read-only");const auto available=std::uint64_t(space.f_bavail)*space.f_frsize;
 constexpr std::uint64_t reserve=8ULL*1024*1024, videoLimit=256ULL*1024*1024;
 if(available<=reserve || (!video && available-reserve<e.bytes+e.unpackedBytes))fail("Not enough free storage");
 const auto limit=video?std::min(videoLimit,available-reserve):e.bytes;
 pugi::xml_document originalIndex;const auto indexFile=storage/".retrorun-free-games.xml";
 // Never claim an existing user folder: the scanner reserves managed folders.
 if(!fs::exists(indexFile) && !fs::is_empty(storage))fail("Free Games folder already contains unmanaged files; existing files were preserved");
 if(fs::exists(indexFile) && !free_game_index::load(originalIndex,root))fail("Installed game index is damaged; existing files were preserved");
 if(!fs::exists(indexFile)){originalIndex.append_child("freeGames");save(originalIndex,indexFile);}
 // Only reclaim our interrupted private stages, under the shared writer lock.
 // Published version folders and all user files are deliberately retained.
 cleanupStages(storage);
 std::string primary=e.launchFile;
 if(!extension(primary,system))for(const auto& option:e.coreLaunch)if(extension(option.second,system)){primary=option.second;break;}
 if(!extension(primary,system))fail("This game format is not supported by the configured system");
 auto pattern=(storage/".retrorun-free-stage.XXXXXX").string();if(!mkdtemp(pattern.data())){if(errno==EROFS)fail("Game storage is read-only");if(errno==ENOSPC)fail("Not enough free storage");if(errno==EACCES || errno==EPERM)fail("No permission to write to game storage");fail("Cannot create download folder");}const fs::path stage=pattern;struct Cleanup{fs::path path;~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}}cleanup{stage};
 {std::ofstream marker(stage/".retrorun-owner");marker<<"retrorun-free-games-stage-v1\n";if(!marker)fail("Cannot initialize game download");}
 const auto package=stage/"package";Fd file{open(package.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600)};if(file.fd<0)fail("Cannot create game download");std::uint64_t received=0;
 transfer(e.url,[&](const char* data,std::size_t n){
  if(n>limit-received){
   if(!video)fail("Download exceeds declared package size");
   if(limit<videoLimit)fail("Not enough free storage");
   fail("Video exceeds the 256 MiB download limit");
  }
  writeAll(file.fd,data,n);received+=n;
 },1800,[&](auto now,auto total){
  if(cancelled)return false;
  if(!progress)return true;
  if(!video)return progress(now,e.bytes);
  const auto expected=total>=received?total:0;
  return progress(received,expected);
 });
 if(!received || (!video && received!=e.bytes) || fsync(file.fd))fail("Incomplete game download");
 backup_events::phase("verify","Verifying game SHA-256...");
 const auto actualHash=emulator_tests::sha256File(package);
 const bool changed=received!=e.bytes || actualHash!=e.sha256;
 if(changed){
  if(!video)fail("Game checksum mismatch");
  if(!matchesVideoContainer(package,e.launchFile))fail("Downloaded file does not match the expected video format");
 }
 const auto content=stage/"content";
 if(e.mode=="extract"){
  Fd input{open(package.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC)},folder{open(stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC)};if(input.fd<0 || folder.fd<0)fail("Cannot read game package");preflight(input.fd,e);if(lseek(input.fd,0,SEEK_SET)<0)fail("Cannot read game package");backup_events::phase("extract","Extracting game...");file_operations::extractArchive(input.fd,folder.fd,"content");
 }else{fs::create_directory(content);fs::create_directories((content/e.launchFile).parent_path());fs::rename(package,content/e.launchFile);}
 if(cancelled)fail("Download cancelled");
 if(!fs::is_regular_file(content/e.launchFile))fail("Package launch file is missing");
 for(const auto& item:e.coreLaunch)if(!fs::is_regular_file(content/item.second))fail("Package core-specific launch file is missing");
 {Fd notice{open((content/"RETROrun-LICENSE.txt").c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0644)};if(notice.fd<0)fail("Cannot save game attribution");const auto text=e.title+"\n"+e.developer+"\n"+e.source+"\n"+e.license+"\n"+e.licenseUrl+"\n\n"+e.notice;writeAll(notice.fd,text.data(),text.size());if(fsync(notice.fd))fail("Cannot save game attribution");}
 if(!e.demoCycles.empty() || e.mediaType=="video"){
  // Keep all upstream bytes/notices intact; only add launcher-owned sidecars.
  for(const auto* name:{"demo.xml","metadata.xml"})if(fs::exists(content/name))fail("Demo package already contains launcher metadata");
  pugi::xml_document startup;auto demo=startup.append_child("demo");demo.append_child(e.mediaType=="video"?"content":"executable").text().set(e.launchFile.c_str());
  if(!e.demoCycles.empty()){demo.append_child("cycles").text().set(e.demoCycles.c_str());auto sound=demo.append_child("options").append_child("option");sound.append_attribute("key")="dosbox_pure_sblaster_type";sound.append_attribute("value")=e.demoSoundCard.c_str();if(!e.demoCpuCore.empty()){auto cpu=demo.child("options").append_child("option");cpu.append_attribute("key")="dosbox_pure_cpu_core";cpu.append_attribute("value")=e.demoCpuCore.c_str();}}
  save(startup,content/"demo.xml");
  pugi::xml_document metadata;auto game=metadata.append_child("gameList").append_child("game");game.append_child("path").text().set(e.launchFile.c_str());game.append_child("name").text().set(e.title.c_str());game.append_child("developer").text().set(e.developer.c_str());game.append_child("releasedate").text().set(e.releaseDate.c_str());game.append_child("desc").text().set(e.description.c_str());save(metadata,content/"metadata.xml");
 }
 auto artwork=downloadArtwork(e,content,transfer);if(!artwork.empty())try{artwork=frameArtwork(e,system,config,content,artwork);}catch(const std::exception& error){std::cerr<<"Free Games framing: "<<error.what()<<'\n';artwork.clear();}
 if(!artwork.empty() && (!e.demoCycles.empty() || e.mediaType=="video")){pugi::xml_document metadata;if(!metadata.load_file((content/"metadata.xml").c_str()))fail("Cannot update demo artwork metadata");metadata.child("gameList").child("game").append_child("image").text().set(artwork.c_str());save(metadata,content/"metadata.xml");}
 const auto suffix=stage.filename().string().substr(stage.filename().string().size()-6);const auto final=e.id+"-"+actualHash.substr(0,8)+"-"+suffix;Fd folder{open(stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC)};
 pugi::xml_document manifest;if(!free_game_index::load(manifest,root))manifest.append_child("freeGames");auto records=manifest.child("freeGames");auto revision=records.attribute("revision");if(!revision)revision=records.append_attribute("revision");revision.set_value(final.c_str());if(auto prior=records.find_child_by_attribute("game","id",e.id.c_str()))records.remove_child(prior);
 auto record=records.append_child("game");record.append_attribute("id")=e.id.c_str();record.append_attribute("version")=e.version.c_str();record.append_attribute("sha256")=actualHash.c_str();record.append_attribute("title")=e.title.c_str();record.append_attribute("developer")=e.developer.c_str();record.append_attribute("genre")=e.genre.c_str();record.append_attribute("file")=("Free Games/"+final+"/"+primary).c_str();record.append_attribute("bundle")=("Free Games/"+final).c_str();record.append_attribute("installed_at")=static_cast<unsigned long long>(std::time(nullptr));record.append_child("description").text().set(e.description.c_str());if(!artwork.empty())record.append_attribute("image")=("Free Games/"+final+"/"+artwork).c_str();
 for(const auto& entry:fs::recursive_directory_iterator(content)){if(entry.is_regular_file()){auto item=record.append_child("file");item.append_attribute("path")=entry.path().lexically_relative(content).generic_string().c_str();if(entry.path().filename()=="RETROrun-ARTWORK.image" || entry.path().filename()=="RETROrun-COVER.png")item.append_attribute("required")=false;}}
 for(const auto& entry:e.coreLaunch){auto item=record.append_child("coreLaunch");item.append_attribute("core")=entry.first.c_str();item.append_attribute("file")=("Free Games/"+final+"/"+entry.second).c_str();}
 // Publish a fresh version directory, then atomically switch the small index.
 // Previous packages (and DOS saves/configs within them) are never deleted.
 if(publishNewEntry(folder.fd,"content",parent.fd,final.c_str()))fail("Cannot install game without replacing existing data");save(manifest,storage/".retrorun-free-games.xml");fsync(parent.fd);
 if(videoChanged)*videoChanged=changed;
 return storage/final/primary;
}
}
