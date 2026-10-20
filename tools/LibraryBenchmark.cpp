#include "library/GameLibrary.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <sys/resource.h>

// Host/target diagnostic, deliberately excluded from the normal build/image.
// Supply a synthetic ROM directory and an isolated writable cache directory.
int main(int argc, char** argv)
{
    try {
        if (argc != 4 || (std::string(argv[1]) != "scan" && std::string(argv[1]) != "library"))
            throw std::runtime_error("Usage: library-benchmark scan|library ROM_DIRECTORY CACHE_DIRECTORY");
        System system; system.name = "gb"; system.path = argv[2]; system.extensions = {".gb"};
        auto measure = [&](auto operation, auto source) {
            const auto start = std::chrono::steady_clock::now();
            const auto games = operation();
            const auto microseconds = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now()-start).count();
            rusage usage{};
            const bool memoryAvailable=getrusage(RUSAGE_SELF,&usage)==0;
#ifdef __APPLE__
            const double peakMiB=usage.ru_maxrss/(1024.0*1024.0);
#else
            const double peakMiB=usage.ru_maxrss/1024.0;
#endif
            std::cout << "{\"source\":\"" << source() << "\",\"games\":" << games->size()
                << ",\"milliseconds\":" << microseconds/1000.0;
            if(memoryAvailable)std::cout<<",\"process_peak_rss_mib\":"<<peakMiB;
            std::cout<<"}\n";
        };
        if (std::string(argv[1]) == "scan") {
            measure([&] { return std::make_shared<const std::vector<Game>>(RomScanner{}.scan(system, "/")); },
                    [] { return "scanner"; });
        } else {
            GameLibrary library; library.setCacheDirectory(argv[3]);
            measure([&] { return library.games(system, "/"); }, [&] { return library.lastLoadSource(); });
            measure([&] { return library.games(system, "/"); }, [&] { return library.lastLoadSource(); });
        }
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
