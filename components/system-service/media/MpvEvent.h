#pragma once
#include <optional>
#include <string>
namespace media {
// Bounded scalar IPC event shared by playback policy and OSD. No raw URLs/logging.
struct MpvEvent {
 std::string type,name,text,reason;
 std::optional<double> number;
 std::optional<bool> boolean;
 static std::optional<MpvEvent> parse(const std::string& json);
};
}
