#include "DeviceStatus.h"
#include <arpa/inet.h>
#include <fstream>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>

DeviceStatus readDeviceStatus()
{
    DeviceStatus status;
#if defined(__linux__)
    std::ifstream capacity("/sys/class/power_supply/battery/capacity");
    int value = -1;
    if (capacity >> value && value >= 0 && value <= 100) status.batteryPercent = value;
    std::ifstream state("/sys/class/power_supply/battery/status");
    std::string charging;
    if (state >> charging) status.charging = charging == "Charging";
#endif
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
