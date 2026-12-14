#pragma once
#include "../HttpsStream.h"
#include "model/System.h"
#include <filesystem>
#include <vector>
#include <string>
#include <map>
#include <pugixml.hpp>
namespace free_games {
struct Entry {
 std::string id,title,system,description,genre,developer,license,licenseUrl,notice,source,url,sha256,archive,mode,launchFile,version,screenshot,cover;
 std::uint64_t bytes=0,unpackedBytes=0;
 int coverWidth=0,coverHeight=0;
 // Optional verified DOS demo startup profile, written beside unchanged package files.
 std::string demoCycles,demoSoundCard,demoCpuCore,releaseDate;
 std::string mediaType;
 // Optional core-specific launch wrappers, keyed by exact libretro core stem.
 std::map<std::string,std::string> coreLaunch;
};
struct Catalog {std::string version;std::vector<Entry> games;};
using Transfer=std::function<void(const std::string&,const https_stream::Sink&,long,https_stream::Progress)>;
bool https(const std::string&);
bool safeRelative(const std::string&);
void validateEntry(const Entry&);
Catalog parse(const std::string&);
Catalog load(const std::filesystem::path&);
void refresh(const std::string& url,const std::filesystem::path& cache,Transfer transfer=https_stream::get);
std::filesystem::path install(const Entry&,const System&,const std::filesystem::path& configuration,https_stream::Progress progress={},Transfer transfer=https_stream::get,bool* videoChanged=nullptr);
std::string frameArtwork(const Entry&,const System&,const std::filesystem::path&,const std::filesystem::path&,const std::string&);
void enrich(const Entry&,const System&,const std::filesystem::path&,Transfer transfer=https_stream::get);
void removeInstalled(const Entry&,const System&,const std::filesystem::path& configuration);
void cleanupInterrupted(const System&,const std::filesystem::path& configuration);
bool installed(const Entry&,const System&,const std::filesystem::path& configuration,bool currentVersion=true);
std::filesystem::path previewFile(const Entry&,const std::filesystem::path&);
void fetchPreview(const Entry&,const std::filesystem::path&);
void handleDemoScene(pugi::xml_node,const std::map<std::string,std::string>&);
void handle(pugi::xml_node,const std::map<std::string,std::string>&);
}
