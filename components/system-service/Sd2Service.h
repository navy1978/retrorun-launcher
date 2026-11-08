#pragma once
#include <map>
#include <string>
#include <pugixml.hpp>
namespace sd2_service {
void handle(pugi::xml_node result,const std::map<std::string,std::string>& arguments);
}
