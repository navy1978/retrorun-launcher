#include "ManualProvider.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
using namespace manuals;
static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){namespace fs=std::filesystem;const auto root=fs::temp_directory_path()/("rr-manual-test-"+std::to_string(getpid()));struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}}cleanup{root};try{
 fs::create_directories(root/"manuals/discs");fs::create_directories(root/"discs");std::ofstream(root/"discs/owned.gb")<<"owned fixture";
 Game game{"gb","Owned Game",fs::canonical(root/"discs/owned.gb"),root};Preferences prefs;LocalManualProvider local;
 require(local.find(game,prefs).path.empty(),"Missing manual did not remain missing");
 const auto pdf=root/"manuals/discs/owned.pdf";std::ofstream(pdf)<<"%PDF-1.4\nowned fixture\n%%EOF\n";
 require(local.find(game,prefs).path==pdf,"Subfolder ROM manual was not found");
 require(validPdf(pdf),"Valid envelope rejected");std::ofstream(root/"bad.pdf")<<"not a PDF";require(!validPdf(root/"bad.pdf"),"Invalid PDF accepted");
 const auto key=cacheKey(game);require(key.size()==64 && key.find_first_not_of("0123456789abcdef")==std::string::npos,"Unsafe cache filename");
 fs::remove(pdf);std::ofstream(root/"manuals/Owned Game.pdf")<<"%PDF-1.4\nfixture\n%%EOF\n";
 require(!local.find(game,prefs).path.empty(),"Normalized title lookup failed");
 std::ofstream(root/"manuals/owned-game.pdf")<<"%PDF-1.4\nfixture\n%%EOF\n";require(local.find(game,prefs).path.empty(),"Ambiguous normalized manuals should not be guessed");
 ScreenScraperManualProvider absent({},[](const auto&,std::size_t)->std::string{throw std::runtime_error("Unexpected network");});require(!absent.available() && absent.find(game,prefs).status=="unconfigured","Absent developer credentials attempted network");
 const std::string body="<Data><jeu><medias><media_manuel><media_manuel_it>https://api.screenscraper.fr/it.pdf</media_manuel_it><media_manuel_us>https://api.screenscraper.fr/en.pdf</media_manuel_us></media_manuel></medias></jeu></Data>";
 auto candidates=parseScreenScraper(body);prefs.preferred="it";require(choose(candidates,prefs).region=="it","Preferred language ignored");prefs.preferred="de";prefs.fallback="en";require(choose(candidates,prefs).region=="us","Fallback language ignored");
 // Synthetic transport credentials only; no call reaches the real service.
 Credentials fixture{"fixture-developer","fixture-password","RetroRun-test","",""};unsigned calls=0;
 ScreenScraperManualProvider online(fixture,[&](const std::string& url,std::size_t cap){++calls;require(url.find("md5=")!=std::string::npos && url.find("systemeid=9")!=std::string::npos,"Request lacks verified ROM/system parameters");require(url.find("ssid=")==std::string::npos,"Optional user account became mandatory");require(cap==4*1024*1024,"Unbounded response");return body;});
 require(online.find(game,prefs).candidates.size()==2 && calls==1,"Provider/transport boundary failed");
 fixture.user="player+name";fixture.userPassword="a&b";
 ScreenScraperManualProvider signedIn(fixture,[&](const std::string& url,std::size_t) {
  require(url.find("&ssid=player%2Bname&sspassword=a%26b")!=std::string::npos,"Personal account was not encoded in the API request");
  return body;
 });
 require(signedIn.find(game,prefs).status=="found","Personal account changed manual lookup");
 require(parseScreenScraper("<Data><jeu/></Data>").empty(),"Game without manuals invented a result");
 bool rejected=false;try{parseScreenScraper("not xml");}catch(const std::exception& error){rejected=std::string(error.what()).find("fixture-password")==std::string::npos;}require(rejected,"Malformed response was not sanitized");
 const Candidate media{"en","us","https://api.screenscraper.fr/fixture.pdf","ScreenScraper"};
 const auto cached=root/"cache/fixture.pdf";unsigned downloads=0;
 const auto download=[&](const std::string&,FILE* file){++downloads;const std::string pdf="%PDF-1.4\nsynthetic manual\n%%EOF\n";require(fwrite(pdf.data(),1,pdf.size(),file)==pdf.size(),"Fixture write failed");};
 require(downloadToCache(media,cached,download)==cached && validPdf(cached),"Downloaded PDF not published");
 downloadToCache(media,cached,download);require(downloads==1,"Existing valid cache downloaded again");
 fs::remove(cached);bool invalid=false;try{downloadToCache(media,cached,[](const auto&,FILE* file){fputs("broken",file);});}catch(...){invalid=true;}
 require(invalid && !fs::exists(cached),"Broken PDF published to cache");
 bool interrupted=false;try{downloadToCache(media,cached,[](const auto&,FILE* file){fputs("%PDF-1.4",file);throw std::runtime_error("Fixture cancellation");});}catch(...){interrupted=true;}
 require(interrupted && !fs::exists(cached),"Interrupted download left a valid-looking cache");
 for(const auto& entry:fs::directory_iterator(cached.parent_path()))require(entry.path().filename().string().rfind(".manual-download-",0)!=0,"Failed stage leaked");
 std::cout<<"Local lookup, ambiguity, bounded PDF/cache identity, language fallback and mocked ScreenScraper passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
