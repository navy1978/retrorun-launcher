#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <sys/types.h>

class ScrapeJob {
public:
    ~ScrapeJob() { stop(); }
    static std::filesystem::path resolveExecutable(const std::filesystem::path& launcherDirectory);
    bool start(const std::filesystem::path& executable, const std::filesystem::path& config,
               const std::string& system, bool overwrite = false,
               const std::string& rom = {}, bool clearMetadata = false,
               const std::vector<std::string>& coverArguments = {});
    bool poll();
    const std::vector<std::string>& candidates()const{return candidates_;}
    bool clearingMetadata() const { return clearing_; }
    bool usesScreenScraper() const { return screenScraper_; }
    bool succeeded() const { return !running() && success_; }
    bool changedMetadata() const { return updated_; }
    bool running() const { return pid_ > 0; }
    const std::string& message() const { return message_; }
    void cancel();
    void stop();
private:
    pid_t pid_ = -1;
    int output_ = -1;
    bool clearing_=false, screenScraper_=false;
    bool result_ = false, updated_ = false, success_ = false;
    std::string buffer_, message_;
    std::vector<std::string> candidates_;
};
