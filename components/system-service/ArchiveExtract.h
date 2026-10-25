#pragma once
#include <string>
#include <cstdint>
namespace file_operations {
// Caller holds storageWriteLock and supplies already-confined directory/file FDs.
struct ExtractionResult {std::uint64_t bytes=0;unsigned entries=0;};
ExtractionResult extractArchive(int source,int parent,const std::string& destination);
}
