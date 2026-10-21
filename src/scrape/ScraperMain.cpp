#include "LibretroScraper.h"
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
        std::filesystem::path config, cache, rom;
        bool clear=false;
        std::string system;
        ScrapeMode mode=ScrapeMode::Missing;
        for (int i=1;i<argc;++i) {
            const std::string option = argv[i];
            if (i+1>=argc) throw std::runtime_error("Expected --systems FILE --system NAME [--cache DIR] [--mode missing|all]");
            if (option=="--systems") config=argv[++i];
            else if (option=="--system") system=argv[++i];
            else if (option=="--cache") cache=argv[++i];
            else if (option=="--rom") rom=argv[++i];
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
        if (curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) throw std::runtime_error("HTTPS initialization failed");
        struct Cleanup { ~Cleanup() { curl_global_cleanup(); } } cleanup;
        const auto result=scrapeLibretroSystem(*selected,std::filesystem::absolute(config).parent_path(),cache,
            [&](const std::string& url,const std::filesystem::path& path,std::size_t limit) { return downloadScrapeFile(url,path,limit,cancelled); },
            [](unsigned done,unsigned total) { std::cout << "PROGRESS " << done << ' ' << total << std::endl; },cancelled,mode,rom);
        std::cout << "RESULT " << result.matched << ' ' << result.unmatched << ' ' << result.failed << ' ' << result.skipped << std::endl;
        // Optional extension; older clients keep understanding RESULT unchanged.
        std::cout << "ARTWORK " << result.artworkFound << ' ' << result.artworkMissing << std::endl;
        return result.failed ? 2 : 0;
    } catch (const std::exception& error) {
        std::string message=error.what();
        for (char& c:message) if (c=='\n' || c=='\r') c=' ';
        std::cout << "ERROR " << message.substr(0,180) << std::endl;
        return stopping ? 130 : 1;
    }
}
