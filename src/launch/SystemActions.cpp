#include "SystemActions.h"

LaunchResult requestSystemPowerOff()
{
#if defined(__linux__)
    return runProcess({{"/usr/bin/systemctl", "--no-block", "poweroff"}, {}});
#else
    return {-1, 0, "System shutdown is supported only on Linux"};
#endif
}

LaunchResult requestSystemReboot()
{
#if defined(__linux__)
    return runProcess({{"/usr/bin/systemctl", "--no-block", "reboot"}, {}});
#else
    return {-1, 0, "System reboot is supported only on Linux"};
#endif
}
