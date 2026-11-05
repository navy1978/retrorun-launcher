# Battery and power diagnostics

Open Diagnostic → Battery / Power. The existing OptionsMenu renders capability-dependent rows, a compact charge bar and theme colors. Missing or invalid properties are omitted. No battery is reported as “Not detected”. Existing low-battery warning thresholds (20/10/5 percent) remain shared with the normal monitor.

## Integration

PowerSupplyReader discovers Linux /sys/class/power_supply entries and caches property paths. BatteryMonitor extends the existing alert monitor rather than creating a second service or thread. DeviceStatus uses the shared reader for the icon and Quick Info. PowerDiagnostics formats snapshots only; it contains no sysfs or estimation logic. OptionsMenu supplies semantic section, progress and severity decorations and a separate title texture cache.

Detailed sampling runs once per second while the diagnostic is visible and the application is awake. Normal alert timing remains first read after five seconds and subsequent checks every thirty seconds. Discovery is refreshed on diagnostic activation and at thirty-second intervals. No sysfs access occurs on every rendered frame. There are no new dependencies, subprocesses, DBus services or worker threads.

## Discovery and data

Supply type and capabilities take precedence over names. Battery candidates are ordered by scope (System, unspecified, Device), capacity availability, then stable identifier; the first present battery is selected. Batteries are not aggregated. Unknown external supplies remain identifiable without inventing AC/USB status. Multiple online supplies can be displayed.

Supported properties: type, scope, present, capacity, status, health, voltage_now, current_now, power_now, charge_full, charge_now, energy_full, energy_now, temp, cycle_count, time_to_empty/time_to_full (including _avg and _now variants), online, voltage_max, current_max and usb_type. Bounded uevent parsing supplies missing attributes when necessary. Reads reject malformed, overflowing and implausible numeric values independently. charge_counter is never used for remaining charge or runtime.

Standard conversions are microvolts to volts, microamps to amps, microamp-hours to mAh, microwatt-hours to Wh, tenths of Celsius to Celsius and seconds to time intervals. Current remains signed. Battery-side power is voltage multiplied by current, or power_now when the pair is unavailable; this is not wall power. Displayed discharge power uses its magnitude.

One centralized compatibility heuristic handles legacy USB limits: voltage_max between 1000 and 60000 is treated as millivolts; a paired positive current_max up to 20000 is then treated as milliamps. Otherwise standard micro-units apply. This does not alter battery measurements or infer units from current alone.

## Statistics and runtime

A fixed ring holds sixty samples. Averages require at least two values. Runtime requires discharging, at least sixty seconds of observation and at least thirty samples. Preference order is kernel time-to-empty, charge_now divided by average discharge current, energy_now divided by average discharge power, then charge_full × capacity/100 divided by average discharge current. Missing samples prevent using incomplete current/power averages as denominators. Estimates are marked with ~ and limited to plausible durations.

Closing the diagnostic, a gap over five seconds, battery/status/source transitions, or current variation exceeding 50 percent of its mean after ten samples resets statistics. Until stable, supported runtime appears as “Calculating...”. Charging time is shown only when supplied by the kernel; it is not estimated.

## Real RG351MP fixtures

| Field | Discharging | Charging |
| --- | --- | --- |
| Charge | 48% | 74% |
| Status | Discharging | Charging |
| Health | Good | Good |
| Voltage | 3.598 V | 3.744 V |
| Current | -349 mA | +829 mA |
| Battery power | Draw 1.26 W | Charge 3.10 W |
| Full capacity | 3380 mAh | 3380 mAh |
| Source | Battery | AC Adapter |
| AC / USB online | No / No | Yes / No |
| Estimated runtime after stable sampling | ~4h 39m | omitted |

Temperature, cycle count and kernel time-to-empty/full are absent in these fixtures and therefore omitted. charge_counter=0/1 is ignored. During charging the active AC limits display 4.20 V and 2.00 A.

## Validation and limitations

PowerDiagnosticsTests covers both fixtures, unusual supply names, uevent-only data, missing/malformed attributes, absence/removal/presence, multiple batteries, source transitions, unit compatibility, signed averages, runtime source priority, unstable samples and timer wrap. PowerDiagnosticsViewTests exercises real OptionsMenu rendering at 320×240, 640×480 and 1280×720, scrolling, title retention and selection preservation. Existing battery alert tests remain active.

Validated on Linux with all 128 tests passing, portable parser tests with address/undefined-behavior sanitizers, and an ARM GO2 distribution-toolchain production build with module audio enabled. Focused ARM test executables also compile. macOS full configuration is blocked by the existing libarchive >=3.8.9 requirement; cross-building every unrelated test hits existing static libarchive private dependency linkage, while the production build succeeds. The user accepted the battery diagnostic on the RG351MP. Long-duration estimate accuracy and additional physical devices remain unverified; this is not a game power benchmark or history logger.

Deploy the launcher with its matching frontend-backend library. Resource files must be regular files: copying individual assets as symlinks is incompatible with the image decoder’s O_NOFOLLOW policy. A whole resource-directory alias can be used, but a separate localized resource tree should use real files. No change to decoder protections is needed.
