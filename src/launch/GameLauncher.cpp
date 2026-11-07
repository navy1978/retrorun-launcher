#include "GameLauncher.h"
#include "library/FreeGameIndex.h"
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace {
namespace fs = std::filesystem;

fs::path resolve(const std::string& value, const fs::path& base)
{
    fs::path path(value);
    if (value.rfind("~/", 0) == 0) {
        const char* home = std::getenv("HOME");
        if (!home) throw std::runtime_error("HOME is unset: " + value);
        path = fs::path(home) / value.substr(2);
    }
    if (path.is_relative()) path = base / path;
    return fs::absolute(path).lexically_normal();
}

void requireFile(const fs::path& path)
{
    if (!fs::is_regular_file(path))
        throw std::runtime_error("File not found: " + path.string());
}

fs::path executablePath(const std::string& value, const fs::path& base)
{
    if (value.empty()) throw std::runtime_error("RetroRun executable is empty");
    if (value.find('/') != std::string::npos) {
        auto path = resolve(value, base);
        requireFile(path);
        if (access(path.c_str(), X_OK) != 0)
            throw std::runtime_error("Executable permission denied: " + path.string());
        return path;
    }
    const char* env = std::getenv("PATH");
    std::istringstream paths(env ? env : "");
    std::string directory;
    while (std::getline(paths, directory, ':')) {
        const auto path = fs::absolute(fs::path(directory) / value).lexically_normal();
        if (fs::is_regular_file(path) && access(path.c_str(), X_OK) == 0) return path;
    }
    throw std::runtime_error("Executable not found in PATH: " + value);
}

std::string quote(const std::string& value)
{
    std::string result = "'";
    for (char c : value) result += c == '\'' ? "'\\''" : std::string(1, c);
    return result + "'";
}

std::string legacyCommand(const std::string& command, const System& system,
                          const fs::path& rom)
{
    // Expand the original template in one pass: filenames containing tokens
    // must not themselves be interpreted as templates.
    std::string result;
    for (std::size_t i = 0; i < command.size();) {
        if (command.compare(i, 5, "%ROM%") == 0) {
            result += quote(rom.string()); i += 5;
        } else if (command.compare(i, 8, "%SYSTEM%") == 0) {
            result += quote(system.name); i += 8;
        } else if (command.compare(i, 10, "%BASENAME%") == 0) {
            result += quote(rom.stem().string()); i += 10;
        } else result += command[i++];
    }
    return result;
}
}

LaunchRequest GameLauncher::prepare(const System& system, const Game& game,
                                    const fs::path& configDirectory) const
{
    auto rom = resolve(game.path, configDirectory);
    requireFile(rom);
    if (!system.retroRun) {
        if (system.command.empty())
            throw std::runtime_error("No <retrorun> or <command> for system '" + system.name + "'");
        // Preserve trusted EmulationStation shell commands and their existing
        // inherited working directory. Structured launches never use a shell.
        return {{"/bin/sh", "-c", legacyCommand(system.command, system, rom)}, {}};
    }
    const auto& config = *system.retroRun;
    LaunchRequest request;
    request.arguments.push_back(executablePath(config.executable, configDirectory).string());
    request.workingDirectory = config.workingDirectory.empty()
        ? fs::absolute(configDirectory) : resolve(config.workingDirectory, configDirectory);
    if (!fs::is_directory(request.workingDirectory))
        throw std::runtime_error("Working directory not found: " + request.workingDirectory.string());

    if (config.core.empty()) throw std::runtime_error("Missing <retrorun><core>");
    fs::path core;
    if (config.core.find('/') != std::string::npos) {
        core = resolve(config.core, configDirectory);
    } else {
        // An unusable user override is reported, never silently replaced.
        const auto user = resolve(config.userCores, configDirectory) / config.core;
        core = fs::exists(fs::symlink_status(user))
            ? user : resolve(config.systemCores, configDirectory) / config.core;
    }
    requireFile(core);
    // Managed packages may explicitly declare different DOSBox launch formats.
    const auto root=resolve(system.path,configDirectory);pugi::xml_document managed;
    if(free_game_index::load(managed,root))for(auto item:managed.child("freeGames").children("game")){
        auto entry=free_game_index::game(root,item);if(!entry || fs::path(entry->path)!=rom)continue;
        if(item.child("coreLaunch")){
            auto choice=item.find_child_by_attribute("coreLaunch","core",core.stem().string().c_str());
            if(!choice)throw std::runtime_error("This Free Game package does not support the selected core");
            const auto file=std::string(choice.attribute("file").value());if(!free_game_index::relative(file))throw std::runtime_error("Invalid Free Game launch format");
            auto alternate=free_game_index::game(root,choice);if(!alternate)throw std::runtime_error("Free Game launch file is missing or unsafe");rom=alternate->path;
        }
        break;
    }
    request.corePath=core;
    request.systemDirectory=request.workingDirectory; // RetroRun defaults -d to ".".
    if (!config.config.empty()) {
        const auto file = resolve(config.config, configDirectory);
        requireFile(file);
        request.arguments.insert(request.arguments.end(), {"-c", file.string()});
    }
    if (!config.systemDirectory.empty()) {
        const auto directory = resolve(config.systemDirectory, configDirectory);
        if (fs::exists(directory) && !fs::is_directory(directory))
            throw std::runtime_error("BIOS/system path is not a directory: " + directory.string());
        request.systemDirectory=directory;
        request.arguments.insert(request.arguments.end(), {"-d", directory.string()});
    }
    if (!config.saveDirectory.empty()) {
        const auto directory = resolve(config.saveDirectory, configDirectory);
        fs::create_directories(directory);
        if (access(directory.c_str(), W_OK | X_OK) != 0)
            throw std::runtime_error("Save directory is not writable: " + directory.string());
        request.arguments.insert(request.arguments.end(), {"-s", directory.string()});
    }
    request.arguments.insert(request.arguments.end(), {core.string(), rom.string()});
    return request;
}
