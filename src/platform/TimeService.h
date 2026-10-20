#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <utility>

// These paths are backend concerns, not SDL/UI configuration. Explicit paths
// also allow fixtures without touching the development host's timezone.
struct TimeServicePaths {
    std::filesystem::path zones,cache,localtime;
    bool supported=false,updateProcess=false;
};
class TimeService {
public:
    TimeService();
    explicit TimeService(TimeServicePaths paths):paths_(std::move(paths)){}
    bool supported()const{return paths_.supported;}
    const std::vector<std::string>& zones();
    std::string timezone();
    void setTimezone(const std::string& zone);
private:
    bool valid(const std::string& zone)const;
    TimeServicePaths paths_;
    std::vector<std::string> zones_;
};
