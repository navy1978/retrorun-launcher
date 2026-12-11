#pragma once
#include "model/System.h"
#include "model/Game.h"
#include <filesystem>
#include <cstdint>
#include <functional>
#include <string>

inline constexpr unsigned SnesCopierHeader=512;
inline bool snesHeadered(std::uint64_t size){return size>SnesCopierHeader && size%32768==SnesCopierHeader;}

struct ScrapeStats { unsigned matched = 0, unmatched = 0, failed = 0, skipped = 0; unsigned artworkFound = 0, artworkMissing = 0, accountCovers = 0; bool metadataChanged = false; };
enum class ScrapeMode { All, Missing };
using ScrapeCancelled = std::function<bool()>;
// Return false only for a missing asset (HTTP 404); other failures throw.
using ScrapeDownload = std::function<bool(const std::string&, const std::filesystem::path&, std::size_t)>;
using ScrapeCover = std::function<bool(const std::filesystem::path&, const std::string&,
    std::uintmax_t, const std::string&, const std::filesystem::path&)>;
inline constexpr const char* LibretroDatabaseCommit = "12c21cf79f1e20eff6ac68b80875816c717d0a7a";
std::string romSha1(const std::filesystem::path& path, const ScrapeCancelled& cancelled = {});
bool downloadScrapeFile(const std::string& url, const std::filesystem::path& destination,
                        std::size_t limit, const ScrapeCancelled& cancelled = {}, bool followRedirects = true);
ScrapeStats scrapeLibretroSystem(const System& system, const std::filesystem::path& configDirectory,
    const std::filesystem::path& cache, const ScrapeDownload& download,
    const std::function<void(unsigned,unsigned)>& progress = {}, const ScrapeCancelled& cancelled = {},
    ScrapeMode mode = ScrapeMode::All, const std::filesystem::path& onlyRom = {},
    const std::function<void(const Game&)>& missingCover = {},
    const std::function<bool(const std::filesystem::path&)>& usableArtwork = {},
    const std::string& manualTitle = {}, const std::function<void(const std::string&)>& candidate = {},
    const ScrapeCover& accountCover = {});
ScrapeStats clearGameMetadata(const System& system,const std::filesystem::path& configDirectory,
                             const std::filesystem::path& onlyRom = {}, const ScrapeCancelled& cancelled = {});
