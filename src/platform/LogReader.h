#pragma once
#include <filesystem>
#include <memory>
#include <string>

struct LogPage {
    std::string text, error;
    bool older=false, newer=false;
};

// Bounded, user-driven reads. A journal handle exists only while its view is open.
// Linux uses the OS's journal library; other platforms report unavailable.
class LogReader {
public:
    static constexpr std::size_t pageBytes=32768;
    LogReader();
    ~LogReader();
    LogReader(const LogReader&)=delete;
    LogReader& operator=(const LogReader&)=delete;
    void openFile(const std::filesystem::path& path);
    void openSystem();
    void close();
    LogPage latest();
    LogPage older();
    LogPage newer();
private:
    struct State;
    std::unique_ptr<State> state_;
    LogPage read(int direction);
};
