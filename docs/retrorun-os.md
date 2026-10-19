# RetroRun OS direction

RetroRun OS will be a lightweight Linux distribution that boots directly into
RetroRun Launcher. The launcher remains an independent C++/SDL2 project;
RetroRun remains the separate runtime responsible for libretro core execution.

The first target is the Anbernic RG351MP (RK3326). Later targets should cover
the AmberELEC hardware range and RK3566 devices such as RG353M/V/P and RG503.

## Minimal system

Reuse proven AmberELEC bootloader, kernel and driver support for the first
prototype, then remove components that the RetroRun OS product does not need.
This is a purpose-built system, rather than AmberELEC with another launcher
running alongside its existing frontend and services.

- Boot directly into RetroRun Launcher; do not ship EmulationStation.
- Keep RetroRun and the selected libretro cores as the execution layer.
- Include only packages and services needed by the supported hardware and
  enabled features. Remove redundant frontends, unused emulators, tools and
  background services from the image.
- Preserve necessary display, input, audio, storage and power-management support.
  Select networking and update services according to the enabled product features.
- Keep the launcher free of heavyweight frameworks and unnecessary threads,
  filesystem work, XML parsing and texture creation during rendering.

Package and service removal belongs to the future OS image configuration.
The development console's current AmberELEC installation is preserved while
the launcher is validated independently.

## Performance must be measured

The goal is significantly lower overhead than AmberELEC. Record comparable
measurements on the same hardware before claiming an improvement:

- boot to a usable launcher;
- launcher startup and navigation responsiveness;
- game launch and return to a usable launcher;
- launcher RAM and CPU usage while idle and while a game runs;
- behavior over repeated launch/return cycles.

Use the current AmberELEC installation as a reference. Evaluate alternative
kernel/mainline approaches later using the same measurements.

## Ownership and updates

During gameplay the launcher UI terminates completely to release its memory.
A libc-only session supervisor waits for RetroRun and then restarts the UI with
the selected system/ROM. Only that system is reloaded; the full collection is not
rescanned. Metadata and artwork caches exist only while browsing.

Reuse systemd to restart a crashed launcher/supervisor. Store the latest selection
in a small RAM checkpoint, updated on selection changes, and cap restart loops.
Do not add a process-scanning daemon. A game process that remains alive but hangs
requires a separate, future watchdog decision.

Stable, read-only system cores belong in `/system/cores`; optional user-updated
cores belong in `/storage/cores` and take precedence. This permits rollback by
removing the user override. A core update/restore manager is future work.

## Branding

The maintainer supplied the original RetroRun OS logo below. It is preserved
unchanged in `resources/branding/retrorun-os-logo.png` for future OS branding.
Saving this asset does not introduce a splash screen or startup delay.

![RetroRun OS logo](../resources/branding/retrorun-os-logo.png)

## Launcher shell roadmap

See [navigation and service plan](navigation.md) for the inspected architecture,
new console navigation, Quick Info/status cleanup and incremental requirements
26–44. Image delivery remains per device, with shared source/packages.
