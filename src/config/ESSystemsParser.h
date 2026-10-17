#pragma once

#include "model/System.h"

#include <string>
#include <vector>

class ESSystemsParser
{
public:
    std::vector<System> parse(const std::string& filePath) const;

private:
    static std::vector<std::string> splitExtensions(const std::string& value);
};
