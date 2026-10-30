#pragma once
#include "TestCatalog.h"
#include "../HttpsStream.h"
namespace emulator_tests {
// Shared by test and future homebrew catalog consumers. No emulator execution.
using Transfer=std::function<void(const std::string&,const https_stream::Sink&,long,https_stream::Progress)>;
void download(const Entry& entry,const std::filesystem::path& directory,https_stream::Progress progress={},Transfer transfer=https_stream::get);
}
