#include "BatteryMonitor.h"
#include <fstream>
#include <unistd.h>

void BatteryMonitor::initialize(std::uint32_t now,const std::filesystem::path& batteryRoot,
                                const std::filesystem::path& checkpoint)
{
    batteryRoot_=batteryRoot;checkpoint_=checkpoint;
#ifdef __linux__
    if (checkpoint_.empty() && batteryRoot_.empty())
        checkpoint_="/run/retrorun-launcher/battery-alerts";
#endif
    notified_=0;sampled_=now;first_=true;
    if (!checkpoint_.empty()) {
        std::ifstream input(checkpoint_);unsigned saved=0;
        if (input>>saved && saved<=7) {
            input>>std::ws;
            if (input.eof()) notified_=saved;
        }
    }
}

std::optional<unsigned> BatteryMonitor::poll(std::uint32_t now)
{
    // Delay the first sample until after the usable interface is presented.
    if (now-sampled_<(first_?5000u:30000u)) return {};
    sampled_=now;first_=false;
    const auto battery=readBatteryStatus(batteryRoot_);
    if (battery.percent<0 || battery.power==BatteryStatus::Power::Unknown) return {};
    constexpr unsigned thresholds[]={20,10,5};
    const unsigned before=notified_;
    std::optional<unsigned> alert;
    for (unsigned i=0;i<3;++i) {
        const unsigned bit=1u<<i;
        if (battery.power!=BatteryStatus::Power::Discharging) {
            // Charging must recover three points past a threshold to rearm it.
            if (battery.percent>=static_cast<int>(thresholds[i]+3)) notified_&=~bit;
        } else if (battery.percent<=static_cast<int>(thresholds[i])) {
            if (!(notified_&bit)) alert=thresholds[i];
            notified_|=bit;
        }
    }
    // A large drop produces only the most urgent newly crossed threshold.
    if (notified_!=before) save();
    return alert;
}

void BatteryMonitor::save() const
{
    if (checkpoint_.empty()) return;
    std::error_code error;
    if (!checkpoint_.parent_path().empty()) {
        std::filesystem::create_directories(checkpoint_.parent_path(),error);
        if (error) return;
    }
    auto temporary=checkpoint_;
    temporary+=".tmp-"+std::to_string(getpid());
    {
        std::ofstream output(temporary,std::ios::trunc);
        output<<notified_<<'\n';output.close();
        if (!output) { std::filesystem::remove(temporary,error);return; }
    }
    // Volatile /run checkpoint: atomic replacement, without SD writes/fsync.
    std::filesystem::rename(temporary,checkpoint_,error);
    if (error) std::filesystem::remove(temporary,error);
}
