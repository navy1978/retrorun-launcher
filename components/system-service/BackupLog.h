#pragma once
#include <string>
namespace backup_log {
void configure(const std::string& config);
void write(const std::string& event,const std::string& detail={});
std::string redact(const std::string& text);
}
