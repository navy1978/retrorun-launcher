#pragma once

#include <string>
#include <vector>

struct System
{
    std::string name;
    std::string fullName;
    std::string path;
    std::vector<std::string> extensions;
    std::string platform;
    std::string theme;
};
