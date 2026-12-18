#pragma once
#include <optional>
#include <string>

// Optional notification source. Linux implementation receives local datagrams;
// other platforms are a stub. It never reads or changes the mixer.
class VolumeFeedback
{
public:
    ~VolumeFeedback() { close(); }
    VolumeFeedback() = default;
    VolumeFeedback(const VolumeFeedback&) = delete;
    VolumeFeedback& operator=(const VolumeFeedback&) = delete;
    bool open(const std::string& path = "/run/retrorun-launcher/volume.sock");
    void close();
    std::optional<int> takeLatest(bool* hitLimit = nullptr);
private:
    int socket_ = -1;
    std::string path_;
};
