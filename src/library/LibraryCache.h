#pragma once
#include "model/Game.h"
#include <filesystem>
#include <optional>
#include <vector>

// Disposable, local game snapshots. No SDL, XML or process dependencies.
class LibraryCache
{
public:
    explicit LibraryCache(std::filesystem::path directory = {});
    static std::filesystem::path defaultDirectory();
    std::optional<std::vector<Game>> load(const std::string& key, const std::string& revision) const;
    bool save(const std::string& key, const std::string& revision, const std::vector<Game>& games) const;
    bool clear() const;

private:
    std::filesystem::path path(const std::string& key) const;
    void trim(const std::filesystem::path& keep) const;
    std::filesystem::path directory_;
};
