#include "LibretroScraper.h"
#include "ScreenScraper.h"
#include "artwork/VintageCoverAssets.h"
#include "library/RomScanner.h"
#include "config/ESSystemsParser.h"
#include <curl/curl.h>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace { volatile sig_atomic_t stopping = 0; void stop(int) { stopping = 1; } }
int main(int argc, char** argv)
{
    std::signal(SIGTERM,stop); std::signal(SIGINT,stop);
    try {
        std::filesystem::path config, cache, rom, account;
        bool clear=false;
        std::vector<std::filesystem::path> coverRoots;
        std::map<std::string,std::filesystem::path> coverAssets;
        std::string coverFont;
        std::string system, manualTitle;
        bool search=false;
        ScrapeMode mode=ScrapeMode::Missing;
        for (int i=1;i<argc;++i) {
            const std::string option = argv[i];
            if (i+1>=argc) throw std::runtime_error("Expected --systems FILE --system NAME [--cache DIR] [--mode missing|all]");
            if (option=="--systems") config=argv[++i];
            else if (option=="--screenscraper-account") account=argv[++i];
            else if (option=="--system") system=argv[++i];
            else if (option=="--cover-root")coverRoots.emplace_back(argv[++i]);
            else if (option=="--cover-font")coverFont=argv[++i];
            else if (option=="--cover-asset"){
                const std::string entry=argv[++i];const auto split=entry.find('=');
                if(split==std::string::npos || !safeThemePath(entry.substr(0,split)))throw std::runtime_error("Invalid cover asset");
                coverAssets[entry.substr(0,split)]=entry.substr(split+1);
            }
            else if (option=="--cache") cache=argv[++i];
            else if (option=="--rom") rom=argv[++i];
            else if(option=="--find-title" || option=="--apply-title"){
                if(!manualTitle.empty())throw std::runtime_error("Specify one title operation");
                manualTitle=argv[++i];search=option=="--find-title";
                if(manualTitle.size()>512 || manualTitle.find_first_not_of(" \t\r\n")==std::string::npos)
                    throw std::runtime_error("Enter a search title");
            }
            else if (option=="--operation") {
                const std::string operation=argv[++i];if(operation!="scrape" && operation!="clear")throw std::runtime_error("Expected scrape|clear operation");clear=operation=="clear";
            }
            else if (option=="--mode") {
                const std::string value=argv[++i];
                if (value!="all" && value!="missing") throw std::runtime_error("Expected --mode missing|all");
                mode=value=="all"?ScrapeMode::All:ScrapeMode::Missing;
            }
            else throw std::runtime_error("Unknown scraper argument");
        }
        if (config.empty() || system.empty()) throw std::runtime_error("Expected --systems FILE --system NAME [--cache DIR] [--mode missing|all]");
        if(!manualTitle.empty() && (clear || rom.empty()))throw std::runtime_error("Title operations require a single ROM");
        if(!manualTitle.empty())mode=ScrapeMode::All;
        if (cache.empty() && !clear) {
            const char* base=std::getenv("XDG_CACHE_HOME");
            if (base && *base) cache=std::filesystem::path(base)/"retrorun-launcher/scraper";
            else {
                base=std::getenv("HOME");
                if (!base || !*base) throw std::runtime_error("Set HOME, XDG_CACHE_HOME or --cache");
                cache=std::filesystem::path(base)/".cache/retrorun-launcher/scraper";
            }
        }
        const auto systems=ESSystemsParser().parse(config.string());
        const System* selected=nullptr;
        for (const auto& item:systems) if (item.name==system) selected=&item;
        if (!selected) throw std::runtime_error("Unknown system");
        ScrapeCancelled cancelled=[] { return stopping!=0; };
        if(clear) {
            const auto result=clearGameMetadata(*selected,std::filesystem::absolute(config).parent_path(),rom,cancelled);
            std::cout<<"RESULT "<<result.matched<<" 0 0 "<<result.skipped<<std::endl;return 0;
        }
        if(SDL_Init(0))throw std::runtime_error("Cover CPU initialization failed");
        IMG_Init(IMG_INIT_PNG|IMG_INIT_JPG);
        struct MediaCleanup{~MediaCleanup(){IMG_Quit();SDL_Quit();}} mediaCleanup;
        configureThemeAssets(std::move(coverRoots),std::move(coverAssets));
        SDL_Point coverShape{1,1};unsigned references=0;
        if(!search)for(const auto& game:RomScanner().scan(*selected,std::filesystem::absolute(config).parent_path())){
            if(game.image.empty())continue;if(++references>8)break;
            const auto image=vintage::own(readFileImage(game.image));if(image){coverShape={image->w,image->h};break;}
        }
        if (curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) throw std::runtime_error("HTTPS initialization failed");
        struct Cleanup { ~Cleanup() { curl_global_cleanup(); } } cleanup;
        std::function<void(const std::string&)> candidate;
        if(search)candidate=[](const std::string& title){std::cout<<"CANDIDATE "<<title<<std::endl;};
        ScrapeCover accountCover;
        auto credentials=screenscraper::buildCredentials();
        const int providerSystem=screenscraper::systemId(system);
        if (!search && manualTitle.empty() && !account.empty()) {
            if (!providerSystem) throw std::runtime_error("ScreenScraper is unavailable for this system");
            screenscraper::loadAccount(credentials,account);
            if (credentials.user.empty()) throw std::runtime_error("Set a ScreenScraper account in Settings");
            if (!credentials.available()) throw std::runtime_error("ScreenScraper is unavailable in this build");

            accountCover=[&](const std::filesystem::path& game, const std::string& hash,
                std::uintmax_t size, const std::string& serial, const std::filesystem::path& stage) {
                const auto systemParameter="&systemeid="+std::to_string(providerSystem);
                auto lookup=screenscraper::apiUrl("jeuInfos.php",credentials)+systemParameter+
                    "&output=xml&romtype=rom&romnom="+screenscraper::encoded(game.filename().string());
                if (serial.empty()) {
                    if (hash.empty()) return false;
                    lookup+="&sha1="+hash+"&romtaille="+std::to_string(size);
                } else {
                    lookup+="&serialnum="+screenscraper::encoded(serial);
                }
                if (!downloadScrapeFile(lookup,stage,4*1024*1024,cancelled,false)) return false;
                pugi::xml_document xml;
                if (!xml.load_file(stage.c_str())) return false;
                auto entry=xml.child("Data").child("jeu");
                if (!entry) entry=xml.child("response").child("jeu");
                const auto id=entry.attribute("id").as_uint(entry.child("id").text().as_uint());
                if (!id) return false;
                const auto media=screenscraper::apiUrl("mediaJeu.php",credentials)+systemParameter+
                    "&jeuid="+std::to_string(id)+"&outputformat=png&media=";
                for (const char* region:{"wor","eu","us","jp"}) {
                    if (downloadScrapeFile(media+screenscraper::encoded(std::string("box-2D(")+region+")"),
                                           stage,8*1024*1024,cancelled,false) &&
                        vintage::own(readFileImage(stage))) return true;
                }
                return false;
            };
        }
        const auto result=scrapeLibretroSystem(*selected,std::filesystem::absolute(config).parent_path(),cache,
            [&](const std::string& url,const std::filesystem::path& path,std::size_t limit) { return downloadScrapeFile(url,path,limit,cancelled); },
            [](unsigned done,unsigned total) { std::cout << "PROGRESS " << done << ' ' << total << std::endl; },cancelled,mode,rom,[&](const Game& game){
                auto request=vintageCoverRequest(game,selected->name,coverShape);if(!coverFont.empty())request.font=coverFont;
                const auto result=vintage::compose(request);
                if(!result.surface)throw std::runtime_error("Cannot compose missing cover");
            },[](const std::filesystem::path& path){return bool(vintage::own(readFileImage(path)));},manualTitle,candidate,accountCover);
        std::cout << "RESULT " << result.matched << ' ' << result.unmatched << ' ' << result.failed << ' ' << result.skipped << std::endl;
        // Optional extension; older clients keep understanding RESULT unchanged.
        std::cout << "ARTWORK " << result.artworkFound << ' ' << result.artworkMissing << std::endl;
        if (accountCover) std::cout<<"SCREENSCRAPER "<<result.accountCovers<<std::endl;
        std::cout << "UPDATED " << (result.metadataChanged?1:0) << std::endl;
        return result.failed ? 2 : 0;
    } catch (const std::exception& error) {
        std::string message=error.what();
        for (char& c:message) if (c=='\n' || c=='\r') c=' ';
        std::cout << "ERROR " << message.substr(0,180) << std::endl;
        return stopping ? 130 : 1;
    }
}
