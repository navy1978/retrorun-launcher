#pragma once
#include "DeviceStatus.h"
#include "PowerSupply.h"
#include <cstdint>
#include <optional>

// No thread or shell commands. The application calls poll only while awake.
class BatteryMonitor {
public:
    void initialize(std::uint32_t now, const std::filesystem::path& batteryRoot = {},
                    const std::filesystem::path& checkpoint = {});
    std::optional<unsigned> poll(std::uint32_t now);
    void setDiagnosticsActive(bool active,std::uint32_t now);
    const PowerInformation& information()const{return reader_->information();}
    struct Statistics {
        std::optional<double> averageCurrentAmps,averagePowerWatts,estimatedRuntimeHours;
        bool runtimeSupported=false,stable=false;
        unsigned samples=0;
    };
    const Statistics& statistics()const{return statistics_;}
    unsigned revision()const{return revision_;}
    static constexpr unsigned thresholds[]={20,10,5};
    static unsigned warningThreshold(int percent){for(auto level:{5u,10u,20u})if(percent>=0&&percent<=int(level))return level;return 0;}

private:
    void save() const;
    void resetStatistics(std::uint32_t now);
    void observe(std::uint32_t now);
    struct Sample {double current=0,power=0;bool haveCurrent=false,havePower=false;};
    std::array<Sample,60> ring_{};
    std::optional<PowerSupplyReader> fixtureReader_;
    PowerSupplyReader* reader_=nullptr;
    Statistics statistics_;
    unsigned count_=0,head_=0,revision_=0;
    std::uint32_t detailedAt_=0,stableSince_=0,lastRead_=0;
    bool detailed_=false,haveRead_=false;
    std::string identity_,status_,sourceIdentity_;

    std::filesystem::path batteryRoot_,checkpoint_;
    unsigned notified_=0;
    std::uint32_t sampled_=0;
    bool first_=true;
};
