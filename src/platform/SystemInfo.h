#pragma once
#include <filesystem>
#include <string>
#include <vector>

// Read only when the user opens Info, never from the rendering loop.
std::vector<std::string> readSystemInformation(const std::filesystem::path& componentDirectory);
