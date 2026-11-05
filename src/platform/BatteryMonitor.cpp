#include "BatteryMonitor.h"
#include <fstream>
#include <cmath>
#include <algorithm>
#include <unistd.h>

void BatteryMonitor::initialize(std::uint32_t now,const std::filesystem::path& batteryRoot,
                                const std::filesystem::path& checkpoint)
{
    batteryRoot_=batteryRoot;checkpoint_=checkpoint;
    fixtureReader_.reset();if(!batteryRoot.empty())fixtureReader_.emplace(batteryRoot);
    reader_=fixtureReader_?&*fixtureReader_:&defaultPowerSupplyReader();
    detailed_=false;haveRead_=false;revision_=0;identity_.clear();status_.clear();sourceIdentity_.clear();resetStatistics(now);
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
    const bool alertDue=now-sampled_>=(first_?5000u:30000u);
    const bool detailDue=detailed_ && now-detailedAt_>=1000u;
    if(!alertDue&&!detailDue)return {};
    if(detailDue || !haveRead_ || now-lastRead_>=1000u){if(fixtureReader_)reader_->sample(now,detailed_);else reader_->sampleNow(detailed_);lastRead_=now;haveRead_=true;}
    if(detailDue){
        if(now-detailedAt_>5000u)resetStatistics(now);
        detailedAt_=now;observe(now);++revision_;
    }
    if(!alertDue)return {};
    sampled_=now;first_=false;
    const auto& info=reader_->information().battery;
    BatteryStatus battery;
    if(info.capacityPercent)battery.percent=*info.capacityPercent;
    if(info.status=="Discharging")battery.power=BatteryStatus::Power::Discharging;
    else if(info.status=="Charging")battery.power=BatteryStatus::Power::Charging;
    else if(info.status=="Full"||info.status=="Not charging")battery.power=BatteryStatus::Power::External;
    if(battery.percent<0 || battery.power==BatteryStatus::Power::Unknown)return {};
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

void BatteryMonitor::setDiagnosticsActive(bool active,std::uint32_t now){
    if(active==detailed_)return;
    detailed_=active;resetStatistics(now);
    if(active){detailedAt_=now-1000u;reader_->invalidate();}
}
void BatteryMonitor::resetStatistics(std::uint32_t now){
    count_=head_=0;ring_={};statistics_={};stableSince_=now;
}
void BatteryMonitor::observe(std::uint32_t now){
    const auto& info=reader_->information();const auto& b=info.battery;
    std::string sources;
    for(const auto& source:info.sources){sources+=source.id;sources+=source.online?(*source.online?"=1;":"=0;"):"=?;";}
    if(!info.batteryDetected || b.id!=identity_ || b.status!=status_ || sources!=sourceIdentity_){
        resetStatistics(now);identity_=b.id;status_=b.status;sourceIdentity_=std::move(sources);
    }
    if(!info.batteryDetected)return;
    const bool discharge=b.status=="Discharging"&&!info.externalOnline;
    const bool supported=discharge && (b.timeToEmptySeconds ||
        (b.currentAmps && (b.remainingCapacityMah || (b.fullCapacityMah&&b.capacityPercent))) ||
        (b.powerWatts && b.energyNowWh));
    ring_[head_]={b.currentAmps.value_or(0),b.powerWatts.value_or(0),bool(b.currentAmps),bool(b.powerWatts)};
    head_=(head_+1)%ring_.size();count_=std::min<unsigned>(count_+1,ring_.size());
    double current=0,power=0,squares=0;unsigned nc=0,np=0;
    for(unsigned i=0;i<count_;++i){const auto& sample=ring_[i];if(sample.haveCurrent){current+=sample.current;squares+=sample.current*sample.current;++nc;}if(sample.havePower){power+=sample.power;++np;}}
    statistics_={};statistics_.samples=count_;
    if(nc>=2)statistics_.averageCurrentAmps=current/nc;
    if(np>=2)statistics_.averagePowerWatts=power/np;
    if(nc>=10){const auto mean=current/nc;const auto variance=std::max(0.,squares/nc-mean*mean);
        if(std::sqrt(variance)>std::max(.001,std::abs(mean)*.5)){resetStatistics(now);statistics_.runtimeSupported=supported;return;}}
    statistics_.runtimeSupported=supported;
    statistics_.stable=discharge && count_>=30 && now-stableSince_>=60000u;
    if(!statistics_.stable)return;
    std::optional<double> hours;
    if(b.timeToEmptySeconds)hours=*b.timeToEmptySeconds/3600.;
    else if(statistics_.averageCurrentAmps && nc==count_ && *statistics_.averageCurrentAmps<-.001 && b.remainingCapacityMah)
        hours=*b.remainingCapacityMah/(-*statistics_.averageCurrentAmps*1000);
    else if(statistics_.averagePowerWatts && np==count_ && *statistics_.averagePowerWatts<-.001 && b.energyNowWh)
        hours=*b.energyNowWh/-*statistics_.averagePowerWatts;
    else if(statistics_.averageCurrentAmps && nc==count_ && *statistics_.averageCurrentAmps<-.001 && b.fullCapacityMah&&b.capacityPercent)
        hours=(*b.fullCapacityMah * *b.capacityPercent/100.)/(-*statistics_.averageCurrentAmps*1000);
    if(hours&&*hours>=0&&*hours<=30*24)statistics_.estimatedRuntimeHours=hours;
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
