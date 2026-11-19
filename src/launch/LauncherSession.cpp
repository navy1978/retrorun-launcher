#include "LauncherSession.h"
#include <cerrno>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace {
bool validSection(const std::string& section) { return section=="systems" || section=="favorites" || section=="activity" || section=="continue" || section=="tests" || section=="demoscene" || section=="free-games" || section=="ports"; }
void validateSection(const std::string& section) {
    if (!validSection(section)) throw std::runtime_error("Invalid launcher resume section");
}
}

LauncherSession::LauncherSession(const char* executable, const std::string& systemsConfig,
                                 const std::filesystem::path& statePath)
{
    // Resolve the running binary, independent of cwd, symlinks and PATH.
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> path(size);
    if (_NSGetExecutablePath(path.data(), &size) != 0)
        throw std::runtime_error("Cannot resolve launcher executable");
    launcher_ = std::filesystem::canonical(path.data());
#elif defined(__linux__)
    launcher_ = std::filesystem::canonical("/proc/self/exe");
#else
    launcher_ = std::filesystem::canonical(executable);
#endif
    (void)executable;
    helper_ = launcher_.parent_path() / "retrorun-launcher-session";
    config_ = std::filesystem::absolute(systemsConfig).lexically_normal();
    if (!statePath.empty()) statePath_ = std::filesystem::absolute(statePath).lexically_normal();
}

std::vector<std::string> LauncherSession::prepare(const LaunchRequest& request,
                                                const std::string& system,
                                                const std::string& rom,
                                                const std::string& section,
                                                const std::filesystem::path& activityPending,
                                                const std::filesystem::path& activityFile,std::uint64_t activityStarted) const
{
    validateSection(section);
    if (request.arguments.empty()) throw std::runtime_error("Empty launch request");
    if (!std::filesystem::is_regular_file(helper_) || access(helper_.c_str(), X_OK) != 0)
        throw std::runtime_error("Session supervisor unavailable: " + helper_.string());
    std::vector<std::string> arguments{helper_.string(), launcher_.string(),
        config_.string(), system, rom, statePath_.string(), request.workingDirectory.string()};
    if (section!="systems") arguments.insert(arguments.begin()+1,{"--resume-section",section});
    if(activityPending.empty()!=activityFile.empty())throw std::runtime_error("Incomplete activity checkpoint");
    if(!activityPending.empty())arguments.insert(arguments.begin()+1,{"--activity-pending",activityPending.string(),activityFile.string()});
    const auto activityHelper=launcher_.parent_path()/"retrorun-library-service";
    if(!activityPending.empty() && activityStarted && access(activityHelper.c_str(),X_OK)==0)
        arguments.insert(arguments.begin()+1,{"--activity-duration",activityHelper.string(),std::to_string(activityStarted)});
    arguments.insert(arguments.end(), request.arguments.begin(), request.arguments.end());
    return arguments;
}

std::vector<std::string> LauncherSession::prepareRestart(const std::string& system,
                                                        const std::string& rom,
                                                const std::string& section) const
{
    validateSection(section);
    std::vector<std::string> arguments{launcher_.string(), config_.string()};
    if (!system.empty()) arguments.insert(arguments.end(), {"--resume", system, rom});
    if (section!="systems") arguments.insert(arguments.end(),{"--resume-section",section});
    if (!statePath_.empty()) arguments.insert(arguments.end(), {"--state", statePath_.string()});
    return arguments;
}

std::optional<LauncherSelection> LauncherSession::readSelection(
    const std::filesystem::path& path, const std::string& config)
{
    if (path.empty()) return std::nullopt;
    std::error_code error;
    if (std::filesystem::file_size(path, error) > 65536 || error) return std::nullopt;
    std::ifstream in(path);
    std::string version, savedConfig;
    LauncherSelection selection;
    if (!(in >> version >> std::quoted(savedConfig) >> std::quoted(selection.system)
             >> std::quoted(selection.rom)) || (version != "RRLS1" && version != "RRLS2") ||
        savedConfig != std::filesystem::absolute(config).lexically_normal().string())
        return std::nullopt;
    if (version=="RRLS2" && (!(in >> std::quoted(selection.section)) || !validSection(selection.section)))
        return std::nullopt;
    return selection;
}

void LauncherSession::saveSelection(const LauncherSelection& selection) const
{
    validateSection(selection.section);
    if (statePath_.empty()) return;
    std::filesystem::create_directories(statePath_.parent_path());
    std::ostringstream out;
    out << "RRLS2\n" << std::quoted(config_.string()) << '\n'
        << std::quoted(selection.system) << '\n' << std::quoted(selection.rom) << '\n'
        << std::quoted(selection.section) << '\n';
    const std::string data = out.str();
    std::string temporary = statePath_.string() + ".XXXXXX";
    const int fd = mkstemp(temporary.data());
    if (fd < 0) throw std::runtime_error("Cannot save launcher selection");
    std::size_t offset = 0;
    while (offset < data.size()) {
        const ssize_t written = write(fd, data.data() + offset, data.size() - offset);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) break;
        offset += static_cast<std::size_t>(written);
    }
    const bool closed = close(fd) == 0;
    if (offset != data.size() || !closed || rename(temporary.c_str(), statePath_.c_str()) != 0) {
        unlink(temporary.c_str());
        throw std::runtime_error("Cannot update launcher selection");
    }
}

int LauncherSession::replace(const std::vector<std::string>& arguments)
{
    if (arguments.empty()) return 1;
    std::vector<char*> argv;
    for (const auto& argument : arguments)
        argv.push_back(const_cast<char*>(argument.c_str()));
    argv.push_back(nullptr);
    std::cout.flush();
    std::cerr.flush();
    execv(argv.front(), argv.data());
    std::cerr << "Cannot start session supervisor: " << std::strerror(errno) << std::endl;
    return 127;
}
