#include "LibraryCache.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <fcntl.h>
#include <unistd.h>

namespace {
namespace fs = std::filesystem;
constexpr std::size_t fileLimit = 8 * 1024 * 1024;
constexpr std::size_t diskLimit = 32 * 1024 * 1024;
constexpr std::size_t entryLimit = 64;
constexpr std::size_t stringLimit = 1024 * 1024;
constexpr std::size_t gameLimit = 100000;
constexpr char magic[] = "RRLIB002";

std::uint64_t checksum(std::string_view bytes)
{
    // Integrity check for accidental corruption, not an authentication scheme.
    std::uint64_t value = UINT64_C(14695981039346656037);
    for (unsigned char c : bytes) { value ^= c; value *= UINT64_C(1099511628211); }
    return value;
}

struct Writer {
    std::string bytes;
    void number(std::uint64_t value, unsigned count) {
        if (bytes.size() + count > fileLimit) throw std::runtime_error("Cache too large");
        for (unsigned i = 0; i < count; ++i) bytes.push_back(static_cast<char>(value >> (8*i)));
    }
    void text(const std::string& text) {
        if (text.size() > stringLimit || bytes.size() + 4 + text.size() > fileLimit)
            throw std::runtime_error("Cache string too large");
        number(text.size(), 4); bytes += text;
    }
};

struct Reader {
    std::string_view bytes;
    std::uint64_t number(unsigned count) {
        if (bytes.size() < count) throw std::runtime_error("Truncated cache");
        std::uint64_t value = 0;
        for (unsigned i = 0; i < count; ++i) value |= std::uint64_t(static_cast<unsigned char>(bytes[i])) << (8*i);
        bytes.remove_prefix(count); return value;
    }
    std::string text() {
        const auto size = number(4);
        if (size > stringLimit || size > bytes.size()) throw std::runtime_error("Invalid cache string");
        std::string result(bytes.substr(0, size)); bytes.remove_prefix(size);
        return result;
    }
};

template<class GameType, class Function>
void fields(GameType& game, Function function)
{
    for (auto* value : {&game.name, &game.path, &game.description, &game.image,
            &game.marquee, &game.video, &game.developer, &game.publisher,
            &game.genre, &game.players, &game.releaseDate, &game.systemId, &game.systemTitle, &game.logicalRoot, &game.relativePath}) function(*value);
}

bool cacheName(const fs::path& path)
{
    const auto name = path.filename().string();
    return name.size() == 27 && name.substr(0,7) == "lib-v1-" && name.substr(23) == ".bin" &&
        name.find_first_not_of("0123456789abcdef", 7) == 23;
}

struct Temporary {
    fs::path path;
    int fd = -1;
    explicit Temporary(const fs::path& target) {
        auto name = target.string() + ".tmp.XXXXXX";
        fd = mkstemp(name.data());
        if (fd < 0) throw std::runtime_error("Cannot stage library cache");
        path = name;
    }
    ~Temporary() {
        if (fd >= 0) close(fd);
        if (!path.empty()) { std::error_code error; fs::remove(path, error); }
    }
};
}

LibraryCache::LibraryCache(fs::path directory) : directory_(std::move(directory)) {}

fs::path LibraryCache::defaultDirectory()
{
    if (const char* cache = std::getenv("XDG_CACHE_HOME")) {
        if (fs::path(cache).is_absolute()) return fs::path(cache) / "retrorun-launcher/library";
    }
    if (const char* home = std::getenv("HOME")) {
        if (fs::path(home).is_absolute()) return fs::path(home) / ".cache/retrorun-launcher/library";
    }
    return {}; // No valid writable-user location: keep the in-memory cache only.
}

fs::path LibraryCache::path(const std::string& key) const
{
    std::ostringstream name;
    name << "lib-v1-" << std::hex << std::setw(16) << std::setfill('0') << checksum(key) << ".bin";
    return directory_ / name.str();
}

std::optional<std::vector<Game>> LibraryCache::load(const std::string& key, const std::string& revision) const
{
    if (directory_.empty()) return std::nullopt;
    try {
        const auto file = path(key);
        if (!fs::is_regular_file(fs::symlink_status(file))) return std::nullopt;
        const auto size = fs::file_size(file);
        if (size < 28 || size > fileLimit) return std::nullopt;
        std::ifstream input(file, std::ios::binary);
        std::string header(24, '\0');
        if (!input.read(header.data(), header.size()) || header.compare(0,8,magic)) return std::nullopt;
        Reader head{std::string_view(header).substr(8)};
        const auto keySize = head.number(4), revisionSize = head.number(4), hash = head.number(8);
        if (keySize != key.size() || revisionSize != revision.size() ||
            keySize > 65536 || revisionSize > 1024 || 24+keySize+revisionSize+4 > size) return std::nullopt;
        std::string identity(keySize+revisionSize, '\0');
        if (!input.read(identity.data(), identity.size()) ||
            identity != key+revision) return std::nullopt;
        // Stale metadata is rejected before reading/deserializing the game payload.
        std::string payload(size-24-identity.size(), '\0');
        if (!input.read(payload.data(), payload.size()) || checksum(payload) != hash) return std::nullopt;
        Reader reader{payload};
        const auto count = reader.number(4);
        if (count > gameLimit || count > reader.bytes.size()/53) return std::nullopt;
        std::vector<Game> games; games.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            Game game;
            fields(game, [&](std::string& value) { value = reader.text(); });
            static_assert(sizeof(float) == 4, "Cache format requires 32-bit float");
            const auto rating = static_cast<std::uint32_t>(reader.number(4));
            std::memcpy(&game.rating, &rating, 4);
            const auto plays = static_cast<std::uint32_t>(reader.number(4));
            std::int32_t signedPlays; std::memcpy(&signedPlays, &plays, 4);
            game.playCount = signedPlays;
            const auto favorite = reader.number(1);
            if (favorite > 1 || !std::isfinite(game.rating)) return std::nullopt;
            game.favorite = favorite != 0;
            const auto state=reader.number(1), origin=reader.number(1);
            if(state>3 || origin>2)return std::nullopt;
            game.metadataState=static_cast<MetadataState>(state);
            game.artworkOrigin=static_cast<ArtworkOrigin>(origin);
            games.push_back(std::move(game));
        }
        if (!reader.bytes.empty()) return std::nullopt;
        return games;
    } catch (const std::exception&) { return std::nullopt; }
}

bool LibraryCache::save(const std::string& key, const std::string& revision, const std::vector<Game>& games) const
{
    if (directory_.empty()) return false;
    try {
        if (key.size() > 65536 || revision.size() > 1024 || games.size() > gameLimit) return false;
        Writer payload; payload.number(games.size(), 4);
        for (const auto& game : games) {
            fields(game, [&](const std::string& value) { payload.text(value); });
            if (!std::isfinite(game.rating)) return false;
            std::uint32_t rating; std::memcpy(&rating, &game.rating, 4);
            payload.number(rating, 4);
            payload.number(static_cast<std::uint32_t>(game.playCount), 4);
            payload.number(game.favorite ? 1 : 0, 1);
            payload.number(static_cast<unsigned>(game.metadataState),1);
            payload.number(static_cast<unsigned>(game.artworkOrigin),1);
        }
        Writer header; header.bytes.assign(magic,8);
        header.number(key.size(),4); header.number(revision.size(),4); header.number(checksum(payload.bytes),8);
        if (header.bytes.size()+key.size()+revision.size()+payload.bytes.size() > fileLimit) return false;
        fs::create_directories(directory_);
        const auto target = path(key);
        Temporary temporary(target);
        for (const auto part : {std::string_view(header.bytes), std::string_view(key),
                std::string_view(revision), std::string_view(payload.bytes)}) {
            std::size_t offset = 0;
            while (offset < part.size()) {
                const auto written = write(temporary.fd, part.data()+offset, part.size()-offset);
                if (written < 0 && errno == EINTR) continue;
                if (written <= 0) return false;
                offset += written;
            }
        }
        if (fsync(temporary.fd) != 0) return false;
        const auto closed = close(temporary.fd); temporary.fd = -1;
        if (closed != 0) return false;
        fs::rename(temporary.path, target); temporary.path.clear();
        trim(target);
        return true;
    } catch (const std::exception&) { return false; }
}

void LibraryCache::trim(const fs::path& keep) const
{
    struct File { fs::path path; fs::file_time_type time; std::uintmax_t size; };
    std::vector<File> files;
    std::uintmax_t total = fs::file_size(keep);
    for (const auto& entry : fs::directory_iterator(directory_)) {
        if (entry.path() == keep || !cacheName(entry.path()) ||
            !fs::is_regular_file(entry.symlink_status())) continue;
        const auto size = entry.file_size();
        files.push_back({entry.path(), entry.last_write_time(), size}); total += size;
    }
    // FIFO by creation/replacement time: no extra write for every cache read.
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.time < b.time; });
    std::size_t count = files.size()+1;
    for (const auto& file : files) {
        if (total <= diskLimit && count <= entryLimit) break;
        std::error_code error;
        if (fs::remove(file.path, error)) { total -= file.size; --count; }
    }
}

bool LibraryCache::clear() const
{
    if (directory_.empty()) return true;
    std::error_code error;
    if (!fs::exists(directory_, error)) return !error;
    fs::directory_iterator it(directory_, error), end;
    bool success = !error;
    while (!error && it != end) {
        if (cacheName(it->path())) {
            std::error_code removal;
            fs::remove(it->path(), removal);
            if (removal) success = false;
        }
        it.increment(error);
    }
    return success && !error;
}
