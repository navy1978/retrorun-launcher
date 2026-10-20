#include "DeviceStatus.h"
#include <arpa/inet.h>
#include <fstream>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>

BatteryStatus readBatteryStatus(const std::filesystem::path& requested)
{
    BatteryStatus status;
    auto root=requested;
    if (root.empty()) {
#ifdef __linux__
        root="/sys/class/power_supply/battery";
#else
        return status;
#endif
    }
    std::ifstream capacity(root/"capacity");
    int value = -1;
    if (capacity >> value && value >= 0 && value <= 100) {
        capacity>>std::ws;
        if (capacity.eof()) status.percent=value;
    }
    std::ifstream state(root/"status");
    std::string power;
    if (std::getline(state,power)) {
        if (power=="Discharging") status.power=BatteryStatus::Power::Discharging;
        else if (power=="Charging") status.power=BatteryStatus::Power::Charging;
        else if (power=="Full" || power=="Not charging") status.power=BatteryStatus::Power::External;
    }
    return status;
}

DeviceStatus readDeviceStatus()
{
    DeviceStatus status;
    const auto battery=readBatteryStatus();
    status.batteryPercent=battery.percent;
    status.charging=battery.power==BatteryStatus::Power::Charging;
    ifaddrs* addresses = nullptr;
    if (getifaddrs(&addresses) != 0) return status;
    for (auto* it = addresses; it; it = it->ifa_next) {
        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET ||
            !(it->ifa_flags & IFF_UP) || (it->ifa_flags & IFF_LOOPBACK)) continue;
        const std::string name = it->ifa_name;
#if defined(__linux__)
        if (name.rfind("wl", 0) != 0) continue;
#elif defined(__APPLE__)
        if (name != "en0") continue;
#endif
        char address[INET_ADDRSTRLEN]{};
        const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(it->ifa_addr);
        if (inet_ntop(AF_INET, &ipv4->sin_addr, address, sizeof(address))) {
            status.wifiAddress = address;
            break;
        }
    }
    freeifaddrs(addresses);
    return status;
}
