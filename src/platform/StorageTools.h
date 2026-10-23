#pragma once
#include <filesystem>
#include <vector>
#include <string>

struct StorageEntry {std::filesystem::path path;std::string name;bool directory=false;};
struct StorageListing {std::vector<StorageEntry> entries;bool partial=false;std::string error;};
// Normalize configured candidates on request; deduplicate aliases and expose
// a common games folder only when it is a safe, non-root parent.
std::vector<StorageEntry> discoverStorageRoots(const std::vector<StorageEntry>& candidates);
StorageListing listStorageDirectory(const std::filesystem::path& root,const std::filesystem::path& directory);

// Explicit, cancellable work. No thread, startup scan or shell process.
class MacMetadataCleanup {
public:
    void begin(std::vector<std::filesystem::path> roots);
    bool tick();
    void cancel(){running_=false;iterator_={};roots_.clear();}
    bool running()const{return running_;}
    std::size_t removed()const{return removed_;}
    std::size_t skipped()const{return skipped_;}
    bool partial()const{return partial_;}
private:
    bool removeMetadata(const std::filesystem::path& file);
    std::vector<std::filesystem::path> roots_;
    std::size_t root_=0,visited_=0,removed_=0,skipped_=0;
    bool running_=false,partial_=false;
    std::filesystem::recursive_directory_iterator iterator_;
};
