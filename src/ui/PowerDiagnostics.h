#pragma once
#include "platform/BatteryMonitor.h"
#include "UtilityRowDecoration.h"
#include <vector>
struct PowerDiagnosticRows {
    std::vector<std::string> labels,values;
    std::vector<UtilityRowDecoration> decorations;
};
// Presentation only: consumes a snapshot, never opens sysfs or updates estimates.
PowerDiagnosticRows powerDiagnosticRows(const PowerInformation&,const BatteryMonitor::Statistics&);
