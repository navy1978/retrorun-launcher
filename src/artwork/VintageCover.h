#pragma once
#include <SDL.h>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>

namespace vintage {
using Surface = std::shared_ptr<SDL_Surface>;
Surface own(SDL_Surface*);
std::uint64_t hash(const std::string&);
std::string digest(const std::string&);
std::string fields(const std::vector<std::string>&);
std::string normalize(std::string);
std::string title(const std::string& name, const std::string& path, const std::string& unknown);
std::filesystem::path cacheDirectory();
struct Request {
    std::string system, systemName, root, relative, title;
    std::string original;
    std::filesystem::path resources, font, logo, cache;
    unsigned generatorVersion=4;
    int width=384, height=384;
    bool referenceKnown=true;
    std::vector<std::string> referenceImages; // At most eight metadata-resolved candidates, read only by the worker.
    std::string identity() const;
};
struct Style { unsigned sticker, color; double stickerAngle, titleAngle; };
Style style(const Request&);
// Resolved paths are copied on UI selection/theme events; workers never consult
// the mutable theme resolver. File fingerprints and all I/O happen off the UI.
struct Result {
    enum class OriginalState { Absent, Missing, Corrupt, Transient, Valid };
    Surface surface;
    std::string key;
    std::filesystem::path png;
    bool generated=false, composed=false;
    SDL_Point referenceSize{1,1};bool referenceKnown=false;
    OriginalState originalState=OriginalState::Absent;
};
std::string key(const Request&);
Result compose(const Request&, bool allowGeneration=true); // synchronous, CPU only; also used by scraper
Surface render(const Request&); // uncached CPU renderer, useful for asset QA
struct Statistics { std::uint64_t requests=0, jobs=0, cacheHits=0, renders=0, stale=0; std::size_t queued=0, bytes=0; double lastMs=0; };
// One process-wide worker, one replaceable pending selection; results retain
// surfaces through shared ownership, including after LRU eviction.
class Worker {
public:
    Worker(); ~Worker();
    Worker(const Worker&)=delete; Worker& operator=(const Worker&)=delete;
    std::uint64_t request(Request, unsigned debounceMs=200);
    bool take(std::uint64_t ticket, Result&);
    bool lookupPending(std::uint64_t ticket) const;
    void setWakeEvent(Uint32 event);
    Statistics statistics() const;
    void invalidate();
    void stop();
private:
    struct Impl; std::unique_ptr<Impl> impl_;
};
Worker& worker();
}
