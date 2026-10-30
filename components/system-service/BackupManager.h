#pragma once
#include <map>
#include <string>
#include <istream>
#include <pugixml.hpp>
namespace backup_manager {
// High-level UI contract: opaque backup/account IDs and fixed data categories.
bool handles(const std::string& operation);
void handle(pugi::xml_node out,const std::map<std::string,std::string>& arguments,std::istream& input);
}
