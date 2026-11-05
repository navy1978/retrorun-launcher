#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct BatteryCapabilities {
    bool capacity=false,status=false,health=false,voltageNow=false,currentNow=false,powerNow=false;
    bool chargeFull=false,chargeNow=false,energyFull=false,energyNow=false;
    bool temperature=false,cycleCount=false,timeToEmpty=false,timeToFull=false;
};
struct BatteryInformation {
    std::string id,status,health;
    BatteryCapabilities capabilities;
    std::optional<int> capacityPercent;
    std::optional<double> voltageVolts,currentAmps,powerWatts;
    std::optional<double> fullCapacityMah,remainingCapacityMah,energyFullWh,energyNowWh;
    std::optional<double> temperatureCelsius,timeToEmptySeconds,timeToFullSeconds;
    std::optional<unsigned> cycleCount;
};
enum class PowerSupplyKind { Other,Battery,AC,USB };
struct ExternalPowerInformation {
    std::string id,type;
    PowerSupplyKind kind=PowerSupplyKind::Other;
    std::optional<bool> online;
    std::optional<double> maxVoltageVolts,maxCurrentAmps;
    bool normalizedLegacyLimits=false;
};
struct PowerInformation {
    bool batteryDetected=false;
    BatteryInformation battery;
    std::vector<ExternalPowerInformation> sources;
    std::optional<bool> acOnline,usbOnline;
    bool externalOnline=false;
};
// Shared reader for normal battery status and detailed diagnostics. Paths and
// capabilities are cached; no SDL, subprocess, network or device-name dependency.
class PowerSupplyReader {
public:
    explicit PowerSupplyReader(std::filesystem::path root={});
    const PowerInformation& sample(std::uint32_t now,bool detailed=true);
    const PowerInformation& sampleNow(bool detailed=true);
    void invalidate(){discovered_=false;}
    const PowerInformation& information()const{return information_;}
private:
    static constexpr unsigned propertyCount=27;
    struct Supply {
        std::string id,type,scope;
        PowerSupplyKind kind=PowerSupplyKind::Other;
        std::filesystem::path directory,uevent;
        std::array<std::filesystem::path,propertyCount> paths;
        std::array<bool,propertyCount> provided{};
        bool hasUevent=false,inspectUevent=true;
    };
    struct Properties;
    void discover(std::uint32_t now);
    static Properties read(const Supply& supply,bool detailed);
    static Supply describe(const std::filesystem::path& directory);
    std::filesystem::path root_;
    std::vector<Supply> batteries_,sources_;
    PowerInformation information_;
    bool discovered_=false;
    std::uint32_t discoveredAt_=0;
};

// Application/UI-thread reader shared by the icon, Quick Info and monitor.
PowerSupplyReader& defaultPowerSupplyReader();
