#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <pugixml.hpp>
#include <cstdio>
namespace manuals {
struct Game {std::string system,title;std::filesystem::path rom,root;};
struct Preferences {bool online=true;std::string preferred="en",fallback="en",region="eu";unsigned noticeVersion=0;};
struct Credentials {std::string developer,password,software="RetroRun",user,userPassword;bool available()const{return !developer.empty() && !password.empty() && !software.empty();}};
struct Candidate {std::string language,region,url,provider;};
struct Result {std::filesystem::path path;std::vector<Candidate> candidates;std::string status;};
class ManualProvider {
public:
 virtual ~ManualProvider()=default;
 virtual const char* name()const=0;
 virtual bool available()const=0;
 virtual Result find(const Game&,const Preferences&)=0;
};
class LocalManualProvider final:public ManualProvider {
public:
 const char* name()const override{return "Local";}bool available()const override{return true;}
 Result find(const Game&,const Preferences&)override;
};
// HTTP boundary is injectable for synthetic tests; UI never handles provider URLs.
using Fetch=std::function<std::string(const std::string&,std::size_t)>;
class ScreenScraperManualProvider final:public ManualProvider {
 Credentials credentials_;Fetch fetch_;
public:
 ScreenScraperManualProvider(Credentials,Fetch);
 const char* name()const override{return "ScreenScraper";}
 bool available()const override{return credentials_.available();}
 Result find(const Game&,const Preferences&)override;
};
using Download=std::function<void(const std::string&,FILE*)>;
std::filesystem::path downloadToCache(const Candidate&,const std::filesystem::path&,Download);
Credentials buildCredentials();
std::vector<Candidate> parseScreenScraper(const std::string&);
Candidate choose(std::vector<Candidate>,const Preferences&);
bool validPdf(const std::filesystem::path&);
std::string cacheKey(const Game&);
void handle(pugi::xml_node,const std::map<std::string,std::string>&);
}
