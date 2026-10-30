#pragma once
#include "RcloneApi.h"
#include <filesystem>
#include <istream>
#include <map>
#include <pugixml.hpp>
namespace cloud {
struct Account{std::string key,name,type,remote;bool connected=false;};
std::string fingerprint(const std::string& bytes);
std::vector<Account> accounts(RcloneApi& api,const std::filesystem::path& config);
Account account(RcloneApi& api,const std::filesystem::path& config,const std::string& key);
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args,std::istream& input);
}
