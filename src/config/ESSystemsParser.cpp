#include "ESSystemsParser.h"

#include <pugixml.hpp>

#include <sstream>
#include <stdexcept>

std::vector<System> ESSystemsParser::parse(const std::string& filePath) const
{
    pugi::xml_document document;
    const pugi::xml_parse_result result = document.load_file(filePath.c_str());

    if (!result) {
        throw std::runtime_error(
            "Unable to parse EmulationStation systems configuration '" +
            filePath + "': " + result.description()
        );
    }

    const pugi::xml_node systemList = document.child("systemList");

    if (!systemList) {
        throw std::runtime_error(
            "Invalid EmulationStation systems configuration: missing <systemList>"
        );
    }

    std::vector<System> systems;

    for (const pugi::xml_node systemNode : systemList.children("system")) {
        System system;

        system.name = systemNode.child_value("name");
        system.fullName = systemNode.child_value("fullname");
        system.path = systemNode.child_value("path");
        system.extensions = splitExtensions(systemNode.child_value("extension"));
        system.platform = systemNode.child_value("platform");
        system.theme = systemNode.child_value("theme");

        // A system without a name or ROM path is not useful to the launcher.
        if (system.name.empty() || system.path.empty()) {
            continue;
        }

        systems.push_back(std::move(system));
    }

    return systems;
}

std::vector<std::string> ESSystemsParser::splitExtensions(const std::string& value)
{
    std::vector<std::string> extensions;
    std::istringstream stream(value);
    std::string extension;

    while (stream >> extension) {
        extensions.push_back(extension);
    }

    return extensions;
}
