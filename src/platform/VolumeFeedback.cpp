#include "VolumeFeedback.h"
#ifdef __linux__
#include <charconv>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <string_view>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#endif

bool VolumeFeedback::open(const std::string& path)
{
    close();
#ifdef __linux__
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path.empty() || path.size() >= sizeof(address.sun_path)) return false;
    std::memcpy(address.sun_path, path.c_str(), path.size()+1);
    struct stat existing{};
    if (lstat(path.c_str(), &existing) == 0) {
        // Do not remove ordinary files, symlinks or another live receiver.
        if (!S_ISSOCK(existing.st_mode)) return false;
        const int probe = ::socket(AF_UNIX, SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC, 0);
        if (probe < 0) return false;
        const bool live = connect(probe, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0;
        const int reason = errno;
        ::close(probe);
        if (live || (reason != ECONNREFUSED && reason != ENOENT) || unlink(path.c_str()) != 0) return false;
    }
    socket_ = ::socket(AF_UNIX, SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC, 0);
    if (socket_ < 0) return false;
    if (bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(socket_); socket_ = -1; return false;
    }
    path_ = path;
    chmod(path.c_str(), 0600);
    return true;
#else
    (void)path;
    return false;
#endif
}

void VolumeFeedback::close()
{
#ifdef __linux__
    if (socket_ >= 0) { ::close(socket_); socket_ = -1; }
    if (!path_.empty()) { unlink(path_.c_str()); path_.clear(); }
#endif
}

std::optional<int> VolumeFeedback::takeLatest(bool* hitLimit)
{
    std::optional<int> latest;
    if (hitLimit) *hitLimit = false;
#ifdef __linux__
    if (socket_ < 0) return latest;
    timespec time{};
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) return latest;
    const auto now = static_cast<unsigned long long>(time.tv_sec)*1000 + time.tv_nsec/1000000;
    // Bound work even if a sender floods the queue. No allocation for messages.
    for (int i = 0; i < 64; ++i) {
        char message[96]{};
        const auto bytes = recv(socket_, message, sizeof(message)-1, MSG_DONTWAIT|MSG_TRUNC);
        if (bytes < 0) break;
        if (bytes == 0 || bytes >= static_cast<decltype(bytes)>(sizeof(message)) ||
            std::strlen(message) != static_cast<std::size_t>(bytes)) continue;
        std::string_view value(message,static_cast<std::size_t>(bytes));
        if (value.substr(0,5) != "RRV1 ") continue;
        value.remove_prefix(5);
        const bool atLimit = value.size() >= 2 && value.substr(value.size()-2) == " !";
        if (atLimit) value.remove_suffix(2);
        const auto separator = value.find(' ');
        if (separator == std::string_view::npos || separator > 3) continue;
        unsigned percent = 0; unsigned long long sent = 0;
        const auto level = std::from_chars(value.data(),value.data()+separator,percent);
        const auto timestamp = std::from_chars(value.data()+separator+1,value.data()+value.size(),sent);
        if (level.ec == std::errc{} && level.ptr == value.data()+separator &&
            timestamp.ec == std::errc{} && timestamp.ptr == value.data()+value.size() &&
            percent <= 100 && (!atLimit || percent == 0 || percent == 100) &&
            sent <= now && now-sent <= 1500) {
            latest = static_cast<int>(percent);
            if (hitLimit && atLimit) *hitLimit = true;
        }
    }
#endif
    return latest;
}
