#include "ESSystemsParser.h"
#include <pugixml.hpp>
#include <sstream>
#include <stdexcept>
#include <utility>

std::vector<System> ESSystemsParser::parse(const std::string& filePath) const
{
    pugi::xml_document document;
    const auto result = document.load_file(filePath.c_str());

    if (!result) {
        throw std::runtime_error(
            "Unable to parse EmulationStation systems configuration '" +
            filePath + "': " + result.description()
        );
    }

    const auto systemList = document.child("systemList");
    if (!systemList) {
        throw std::runtime_error(
            "Invalid EmulationStation systems configuration: missing <systemList>"
        );
    }

    std::vector<System> systems;

    for (const auto systemNode : systemList.children("system")) {
        System system;
        system.name = systemNode.child_value("name");
        system.fullName = systemNode.child_value("fullname");
        system.path = systemNode.child_value("path");
        system.extensions = splitExtensions(systemNode.child_value("extension"));
        system.platform = systemNode.child_value("platform");
        system.theme = systemNode.child_value("theme");
        system.command = systemNode.child_value("command");
        if (const auto launch = systemNode.child("retrorun")) {
            RetroRunConfig config;
            const auto read = [&](const char* name, std::string& value) {
                if (const auto node = launch.child(name)) value = node.text().as_string();
            };
            read("executable", config.executable);
            read("core", config.core);
            read("userCores", config.userCores);
            read("systemCores", config.systemCores);
            read("workingDirectory", config.workingDirectory);
            read("config", config.config);
            read("saveDirectory", config.saveDirectory);
            read("systemDirectory", config.systemDirectory);
            system.retroRun = std::move(config);
        }

        if (!system.name.empty() && !system.path.empty()) {
            systems.push_back(std::move(system));
        }
    }

    return systems;
}

std::vector<std::string> ESSystemsParser::splitExtensions(const std::string& value)
{
    std::vector<std::string> result;
    std::istringstream stream(value);
    std::string item;

    while (stream >> item) {
        result.push_back(item);
    }

    return result;
}
