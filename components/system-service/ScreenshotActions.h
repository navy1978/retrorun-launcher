#pragma once
#include <pugixml.hpp>
#include <istream>
#include <string>
namespace screenshot_actions {
void remove(pugi::xml_node result,std::istream& input,const std::string& selected,bool all);
}
