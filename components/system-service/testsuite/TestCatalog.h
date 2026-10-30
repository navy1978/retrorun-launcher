#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace emulator_tests {
struct Entry {
 std::string id,system,name,description,type,author,version,license,licenseUrl,notice,source,url,file,archive,member,sha256,payloadSha256,reason,bios,recommendedCore;
 std::vector<std::string> arguments,architectures,devices;
 std::uint64_t maxBytes=0;
 bool available()const{return reason.empty();}
};
struct Catalog {std::string version,notice;std::vector<Entry> entries;};
Catalog parseCatalog(const std::string& json);
Catalog loadCatalog(const std::filesystem::path& file);
bool safeName(const std::string& value);
std::string sha256File(const std::filesystem::path& file);
bool verified(const std::filesystem::path& file,const std::string& hash);
}
