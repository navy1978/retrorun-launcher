#include "ManualProvider.h"
#include "ScreenScraperBuild.h"
#include <openssl/evp.h>
#include <curl/curl.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <cctype>
#include <csignal>
#include <tuple>
namespace manuals {
namespace fs=std::filesystem;
extern volatile sig_atomic_t cancelRequested;
namespace {
std::string digest(const std::string& value){unsigned char hash[32];unsigned n=0;EVP_Digest(value.data(),value.size(),hash,&n,EVP_sha256(),nullptr);std::ostringstream out;for(unsigned i=0;i<n;++i)out<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(hash[i]);return out.str();}
std::string normal(std::string s){std::string result;for(unsigned char c:s)if(std::isalnum(c))result+=char(std::tolower(c));return result;}
std::string encoded(const std::string& value){std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)throw std::runtime_error("Manual service unavailable");char* text=curl_easy_escape(curl.get(),value.c_str(),int(value.size()));if(!text)throw std::runtime_error("Manual service unavailable");std::string result=text;curl_free(text);return result;}
std::string romHash(const fs::path& path){std::ifstream input(path,std::ios::binary);if(!input)throw std::runtime_error("Game file unavailable");std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);if(!ctx || EVP_DigestInit_ex(ctx.get(),EVP_md5(),nullptr)!=1)throw std::runtime_error("Game identification unavailable");std::array<char,65536> buffer;while(input){if(cancelRequested)throw std::runtime_error("Manual request cancelled");input.read(buffer.data(),buffer.size());EVP_DigestUpdate(ctx.get(),buffer.data(),std::size_t(input.gcount()));}if(!input.eof())throw std::runtime_error("Game identification unavailable");unsigned char hash[16];unsigned n=0;EVP_DigestFinal_ex(ctx.get(),hash,&n);std::ostringstream out;for(unsigned i=0;i<n;++i)out<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(hash[i]);return out.str();}
// IDs verified against ScreenScraper's own public system catalog, 2026-10-24.
int systemId(const std::string& id){const std::map<std::string,int> ids{{"megadrive",1},{"mastersystem",2},{"segacd",20},{"sega32x",19},{"nes",3},{"snes",4},{"gb",9},{"gbc",10},{"virtualboy",11},{"gba",12},{"n64",14},{"gamegear",21},{"saturn",22},{"dreamcast",23},{"atari2600",26},{"atarijaguar",27},{"atomiswave",53},{"naomi",56},{"psx",57},{"psp",61},{"dos",135}};auto it=ids.find(id);return it==ids.end()?0:it->second;}
}
bool validPdf(const fs::path& path){std::error_code error;const auto size=fs::file_size(path,error);if(error || size<16 || size>128*1024*1024 || !fs::is_regular_file(path,error))return false;std::ifstream in(path,std::ios::binary);char head[5];if(!in.read(head,5))return false;if(std::string(head,5)!="%PDF-")return false;in.seekg(std::streamoff(size>4096?size-4096:0));std::string tail((std::istreambuf_iterator<char>(in)),{});return tail.find("%%EOF")!=std::string::npos;}
std::string cacheKey(const Game& game){std::error_code e;auto relative=fs::relative(game.rom,game.root,e);if(e)relative=game.rom.filename();const auto size=fs::file_size(game.rom,e);if(e)throw std::runtime_error("Game file unavailable");return digest(game.system+"\n"+relative.generic_string()+"\n"+std::to_string(size)+"\n"+std::to_string(fs::last_write_time(game.rom).time_since_epoch().count()));}
Result LocalManualProvider::find(const Game& game,const Preferences&){
 std::error_code error;auto relative=fs::relative(game.rom,game.root,error);if(error || relative.empty() || *relative.begin()=="..")throw std::runtime_error("Game file is outside its system folder");
 auto sibling=game.rom;sibling.replace_extension(".pdf");relative.replace_extension(".pdf");
 const auto folder=game.root/"manuals";std::vector<fs::path> paths{sibling,folder/relative,folder/(game.rom.stem().string()+".pdf")};
 // Existing ES manual metadata is optional, scoped to the exact ROM entry.
 const auto list=game.root/"gamelist.xml";auto size=fs::file_size(list,error);
 if(!error && size<=8*1024*1024){pugi::xml_document xml;if(xml.load_file(list.c_str()))for(auto node:xml.child("gameList").children("game")){
  auto rom=fs::weakly_canonical(game.root/node.child_value("path"),error);if(!error && rom==game.rom){const std::string manual=node.child_value("manual");if(!manual.empty())paths.insert(paths.begin(),game.root/manual);break;}
 }}
 for(const auto& path:paths)if(validPdf(path))return {fs::weakly_canonical(path),{},"local"};
 fs::path match;unsigned count=0;error.clear();
 for(fs::directory_iterator it(folder,error),end;!error && it!=end;it.increment(error)){
  if(++count>512)break;const auto stem=normal(it->path().stem().string());
  if((stem==normal(game.title) || stem==normal(game.rom.stem().string())) && validPdf(it->path())){if(!match.empty())return {{},{},"missing"};match=it->path();}
 }
 return {match,{},match.empty()?"missing":"local"};
}
Credentials buildCredentials(){
 Credentials out;
 const auto decode=[](const unsigned char* bytes,std::size_t n){std::string result;for(std::size_t i=0;i<n;++i)result+=char(bytes[i]^93);return result;};
 out.developer=decode(ssbuild::id,ssbuild::idSize);out.password=decode(ssbuild::password,ssbuild::passwordSize);out.software=decode(ssbuild::software,ssbuild::softwareSize);return out;
}
ScreenScraperManualProvider::ScreenScraperManualProvider(Credentials credentials,Fetch fetch):credentials_(std::move(credentials)),fetch_(std::move(fetch)){}
std::vector<Candidate> parseScreenScraper(const std::string& body){
 pugi::xml_document xml;if(body.size()>4*1024*1024 || !xml.load_buffer(body.data(),body.size()))throw std::runtime_error("Manual service returned an invalid response");
 auto game=xml.child("Data").child("jeu");if(!game)game=xml.child("response").child("jeu");if(!game)game=xml.child("jeu");if(!game)return {};
 std::vector<Candidate> result;
 // Official Web API v2 documented XML media_manuel_<region> structure.
 for(auto media:game.child("medias").child("media_manuel").children()){
  std::string key=media.name();if(key.rfind("media_manuel_",0)!=0)continue;
  result.push_back({"",key.substr(13),media.child_value(),"ScreenScraper"});if(result.size()>=128)break;
 }
 return result;
}
Candidate choose(std::vector<Candidate> candidates,const Preferences& preferences){
 if(candidates.empty())return {};
 const auto language=[&](const Candidate& c){if(!c.language.empty())return c.language;const std::map<std::string,std::string> mapping{{"it","it"},{"fr","fr"},{"de","de"},{"es","es"},{"pt","pt"},{"us","en"},{"uk","en"},{"jp","ja"}};auto it=mapping.find(c.region);return it==mapping.end()?std::string{}:it->second;};
 const auto rank=[&](const Candidate& c){const auto lang=language(c);return lang==preferences.preferred?0:c.region==preferences.region?1:lang==preferences.fallback?2:c.region=="eu" || lang=="en"?3:4;};
 std::stable_sort(candidates.begin(),candidates.end(),[&](const auto& a,const auto& b){const int ar=rank(a),br=rank(b);return ar==br?std::tie(a.region,a.language,a.url)<std::tie(b.region,b.language,b.url):ar<br;});return candidates.front();
}
Result ScreenScraperManualProvider::find(const Game& game,const Preferences& prefs){
 if(!available())return {{},{},"unconfigured"};const int id=systemId(game.system);if(!id)return {{},{},"unsupported"};
 std::string query="https://api.screenscraper.fr/api2/jeuInfos.php?output=xml&devid="+encoded(credentials_.developer)+"&devpassword="+encoded(credentials_.password)+"&softname="+encoded(credentials_.software);
 if(!credentials_.user.empty())query+="&ssid="+encoded(credentials_.user)+"&sspassword="+encoded(credentials_.userPassword);
 query+="&systemeid="+std::to_string(id)+"&romtype=rom&romnom="+encoded(game.rom.filename().string())+"&romtaille="+std::to_string(fs::file_size(game.rom))+"&md5="+romHash(game.rom);
 const auto candidates=parseScreenScraper(fetch_(query,4*1024*1024));(void)prefs;return {{},candidates,candidates.empty()?"not-found":"found"};
}
}
