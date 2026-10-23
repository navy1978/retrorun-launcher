#pragma once
#include <map>
#include <string>
#include <pugixml.hpp>
namespace backup_restore {
// On-demand file backend. Explicit local export / local or HTTPS manifest restore.
// A manifest describes data only; it never contains shell commands or packages.
void handle(pugi::xml_node result,const std::map<std::string,std::string>& arguments);
}
