#pragma once
#include "model/Game.h"
#include "model/System.h"
#include "launch/PosixProcess.h"
#include <filesystem>
#include <map>
#include <vector>
#include <pugixml.hpp>
namespace demoscene {
struct Entry {Game game;std::filesystem::path folder;std::map<std::string,std::string> options;std::string error;};
std::filesystem::path libraryPath(const std::filesystem::path& systems,const std::filesystem::path& preferences);
std::vector<Entry> scan(const std::filesystem::path& root);
LaunchRequest prepare(const Entry&,const std::filesystem::path& systems,const std::filesystem::path& preferences);
void handle(pugi::xml_node,const std::map<std::string,std::string>&);
}
