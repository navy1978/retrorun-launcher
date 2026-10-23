#pragma once
#include <pugixml.hpp>
#include <map>
#include <string>
namespace clock_backend { void handle(pugi::xml_node,const std::map<std::string,std::string>&); }
