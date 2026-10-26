#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <istream>
#include "model/DateTimeOptions.h"

struct InformationField { std::string label,value; };
enum class CapacityKind { Memory,Storage };
struct CapacityInfo {
    std::string label;
    std::uint64_t total=0,used=0,available=0;
    bool readOnly=false;
    CapacityKind kind=CapacityKind::Storage;
};
struct SystemInformation {
    std::vector<InformationField> fields;
    std::vector<CapacityInfo> capacities;
};
struct QuickInfoStatus {
    int batteryPercent=-1;
    bool charging=false;
    std::string ipAddress,localTime,localDate;
};
// Portable, on-demand service. The application supplies snapshots to its views.
// Static device/version fields are cached; capacities are sampled on request.
class SystemInfoService {
public:
    SystemInformation information(const std::filesystem::path& componentDirectory,const std::filesystem::path& gamesDirectory={},const std::string& launcherVersion="development");
    QuickInfoStatus quickStatus(bool clock24Hour=true,DateFormat format=DateFormat::YearMonthDay) const;
private:
    std::vector<InformationField> staticFields_;
};
// Pure parsers also used by the native backend; no SDL or renderer dependency.
std::optional<CapacityInfo> parseMemoryInformation(std::istream& input);
struct StorageMount { std::string device,path,type; bool readOnly=false; };
std::vector<StorageMount> parseStorageMounts(std::istream& input);
std::vector<CapacityInfo> readCapacityInformation();
std::vector<std::string> readSystemInformation(const std::filesystem::path& componentDirectory,const std::string& launcherVersion="development");
QuickInfoStatus readQuickInfoStatus(bool clock24Hour=true,DateFormat dateFormat=DateFormat::YearMonthDay);
