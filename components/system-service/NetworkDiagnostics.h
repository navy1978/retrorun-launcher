#pragma once
#include <pugixml.hpp>
#include <string>

// On-demand, read-only platform checks. Called by the service worker only.
namespace network_diagnostics {
std::string parsePublicAddress(const std::string& body);
void inspect(pugi::xml_node result);
}
