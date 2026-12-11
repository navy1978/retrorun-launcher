#pragma once
#include "Credentials.h"
#include "ScreenScraperBuild.h"
#include <curl/curl.h>
#include <pugixml.hpp>
#include <cerrno>
#include <filesystem>
#include <memory>
#include <map>
#include <stdexcept>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace screenscraper {
inline std::string encoded(const std::string& value)
{
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);
    if(!curl) throw std::runtime_error("ScreenScraper unavailable");
    std::unique_ptr<char,decltype(&curl_free)> text(
        curl_easy_escape(curl.get(),value.c_str(),static_cast<int>(value.size())),curl_free);
    if(!text) throw std::runtime_error("ScreenScraper unavailable");
    return text.get();
}

inline int systemId(const std::string& system)
{
    // IDs verified against the ScreenScraper system catalog.
    static const std::map<std::string,int> ids{
        {"megadrive",1}, {"mastersystem",2}, {"nes",3}, {"snes",4},
        {"gb",9}, {"gbc",10}, {"virtualboy",11}, {"gba",12}, {"n64",14},
        {"sega32x",19}, {"segacd",20}, {"gamegear",21}, {"saturn",22}, {"dreamcast",23},
        {"atari2600",26}, {"atarijaguar",27}, {"atomiswave",53}, {"naomi",56},
        {"psx",57}, {"psp",61}, {"dos",135}
    };
    const auto entry=ids.find(system);
    return entry==ids.end()?0:entry->second;
}

inline Credentials buildCredentials()
{
    const auto decode=[](const unsigned char* bytes,std::size_t count) {
        std::string result;
        for(std::size_t i=0;i<count;++i) result+=char(bytes[i]^93);
        return result;
    };
    return {decode(ssbuild::id,ssbuild::idSize),decode(ssbuild::password,ssbuild::passwordSize),
        decode(ssbuild::software,ssbuild::softwareSize),{},{}};
}

inline void loadAccount(Credentials& credentials, const std::filesystem::path& path)
{
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
        if (errno == ENOENT) return;
        throw std::runtime_error("Cannot open ScreenScraper account storage");
    }
    struct File { int fd; ~File() { close(fd); } } file{fd};
    struct stat info{};
    if (fstat(fd, &info) || !S_ISREG(info.st_mode) || (info.st_mode & 0077) ||
        info.st_uid != geteuid() || info.st_size > 4096)
        throw std::runtime_error("ScreenScraper account storage permissions are invalid");
    char buffer[4097];
    std::size_t length = 0;
    while (length < sizeof(buffer)) {
        const auto count = read(fd, buffer + length, sizeof(buffer) - length);
        if (!count) break;
        if (count < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("Cannot read ScreenScraper account storage");
        }
        length += count;
    }
    pugi::xml_document xml;
    if (length == sizeof(buffer) || !xml.load_buffer(buffer, length))
        throw std::runtime_error("ScreenScraper account storage is invalid");
    const auto account = xml.child("account");
    const std::string user = account.child_value("username");
    const std::string password = account.child_value("password");
    if (user.empty() || user.size() > 128 || password.empty() || password.size() > 256)
        throw std::runtime_error("ScreenScraper account storage is invalid");
    credentials.user = user;
    credentials.userPassword = password;
}

inline std::string apiUrl(const char* endpoint, const Credentials& credentials)
{
    auto url = std::string("https://api.screenscraper.fr/api2/") + endpoint +
        "?devid=" + encoded(credentials.developer) + "&devpassword=" + encoded(credentials.password) +
        "&softname=" + encoded(credentials.software);
    if (!credentials.user.empty())
        url += "&ssid=" + encoded(credentials.user) + "&sspassword=" + encoded(credentials.userPassword);
    return url;
}
}
