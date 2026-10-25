#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <pugixml.hpp>
namespace internet_archive {
struct Result {std::string identifier,title,creator,date,mediaType;};
struct File {std::string name,format;std::uint64_t bytes=0;bool sizeKnown=false;};
struct Search {std::uint64_t total=0;unsigned page=1;std::vector<Result> results;};
struct Item {Result summary;std::string description,license,rights;std::vector<File> files;};
using Fetch=std::function<std::string(const std::string&)>;
using Sink=std::function<void(const char*,std::size_t)>;
using Stream=std::function<void(const std::string&,const Sink&)>;
using Progress=std::function<void(std::uint64_t,std::uint64_t)>;
std::string fetch(const std::string& url);
void stream(const std::string& url,const Sink& sink);
class InternetArchiveClient {
public:
 explicit InternetArchiveClient(Fetch get=fetch,Stream transfer=stream):fetch_(std::move(get)),stream_(std::move(transfer)){}
 Search search(const std::string& query,unsigned page=1,unsigned size=25)const;
 Item getItemMetadata(const std::string& identifier)const;
 static std::string getDownloadUrl(const std::string& identifier,const std::string& filename);
 static void validateIdentifier(const std::string& identifier);
 static void validateFilename(const std::string& filename);
 std::filesystem::path preview(const Item& item,const File& file,Progress progress={})const;
 std::filesystem::path download(const Item& item,const File& file,const std::filesystem::path& root,Progress progress={})const;
private:Fetch fetch_;Stream stream_;
};
std::filesystem::path downloadDirectory(const std::filesystem::path& preferences,const std::filesystem::path& gamesRoot={});
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args,InternetArchiveClient client=InternetArchiveClient());
}
