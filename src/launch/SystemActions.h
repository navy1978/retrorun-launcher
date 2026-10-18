#pragma once
#include "PosixProcess.h"

// Ask the OS to perform a clean shutdown; platform commands stay outside the UI.
LaunchResult requestSystemPowerOff();
LaunchResult requestSystemReboot();
