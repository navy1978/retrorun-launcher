#pragma once
#include <pugixml.hpp>
#include <map>
#include <string>
#include <functional>
namespace achievement_activity {
// Connect requests use POST; credentials never appear in URLs/argv or replies.
using Fetch=std::function<std::string(const std::string&,const std::string&)>;
std::string download(const std::string& url,const std::string& body={});
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args,Fetch fetch=download);
}
