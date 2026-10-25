#pragma once
#include "M3UParser.h"
#include <filesystem>
#include <map>
#include <pugixml.hpp>
namespace media {
// Bounded, SDL-free playlist persistence/network policy. Sources are private;
// the UI receives labels/IDs and one immutable prepared catalog, never URLs in logs.
Playlist readCatalog(const std::filesystem::path& path);
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args);
}
