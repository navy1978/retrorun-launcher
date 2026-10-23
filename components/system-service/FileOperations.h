#pragma once
#include <map>
#include <string>
#include <pugixml.hpp>
namespace file_operations {
// Explicit requests only. Paths are relative to caller-selected storage roots;
// all components are opened without following symbolic links.
void handle(pugi::xml_node result,const std::map<std::string,std::string>& arguments);
}
