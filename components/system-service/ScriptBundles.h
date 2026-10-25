#pragma once
#include <map>
#include <string>
#include <pugixml.hpp>
namespace script_bundles {
// Explicit user-imported local utilities only. Never download/install bundles.
// A name/version manifest validates structure, not authorship or trust.
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args);
}
