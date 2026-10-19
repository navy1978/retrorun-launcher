# Launcher rendering and measurement

CPU percentages here use **100% = one CPU core**, not the entire RK3326.
The first working target is at most 20% of one core while browsing the default
UI, with lower usage on static screens. This is a benchmark target, not a
promise for all themes, devices or library sizes.

## Rendering policy

- Cache system-screen labels in four bounded texture slots and system images in
  two slots for the current/outgoing selection. Changing a label replaces
  its slot. Clear textures before their
  renderer is destroyed and before closing fonts or SDL_ttf.
- Wait for SDL events when the screen is static, with a 100 ms housekeeping
  timeout. Input wakes the wait; the timeout does not add 100 ms to input latency.
- Redraw static screens on input, window events, renderer replacement or visible
  status/progress changes. Sample battery/network/clock only while SELECT Quick Info is visible, at most
  every five seconds; redraw only when displayed values change. Closed overlays
  perform no status polling.
- Continue rendering during overflowing game text or enabled system effects.
  Pause system effects under menus and outside the systems view. Cap
  rendering near 60 FPS even if the backend does not provide working vsync.
- No additional background thread or resident performance service is needed.

Future XML themes should resolve layout/assets when loading and cache textures.
Animations should explicitly request frames; an unchanged theme should let the
application wait for input. XML parsing must stay out of the frame loop.

## Reproduce CPU/RSS measurements

From the development host, with the console reachable by SSH:

```sh
python3 tools/benchmark-launcher.py root@CONSOLE_IP \
  --identity /path/to/ssh-key --known-hosts /path/to/known_hosts \
  --label systems-idle --interval 10 --samples 3 --context --memory
```

Leave the selected screen unchanged during sampling. Repeat on the game list
with overflowing text, with short text, and during navigation. Compare the same
hardware, governor, display mode and content. Keep startup, scraping and game
execution separate from idle samples. Record whether the UI is responsive and
visually correct; CPU/RSS measurements do not measure frame rate or input latency.

The script reads process CPU ticks, uptime and resident pages from Linux procfs,
and tick/page sizes from the process auxiliary vector. All timing and reporting
run on the development host; nothing is installed as a benchmark daemon.
A process/console restart or a different executable at a sampling boundary
invalidates the comparison. A complete game launch/return between two boundaries
cannot be detected: do not interact with the console during an idle measurement.
Check the script exit status before accepting a report; earlier output may be
incomplete if a later sample fails.

For an effects comparison, use Tools → Settings → Animations: OFF, close the menu and
measure the systems screen. Repeat with ON on the same selected system.
The saved setting in `launcher.xml` also allows testing persistence after a
launcher restart. Sample after initialization; menu rendering and library scans
must not be included in an idle comparison. CPU/RSS alone do not establish FPS
or battery impact.

## RG351MP initial comparison, 2026-10-18

RetroRun OS alpha1, KMSDRM 640x480, ondemand governor, one visible Game Boy system.
Three approximately five-second intervals per case, one launcher process:

| Case | CPU, one core | Process RSS |
| --- | --- | --- |
| Previous launcher, systems screen idle | 58.01–59.29% | 41.65 MiB |
| Cached labels and event-driven rendering, systems idle | 3.00–3.28% | 36.52 MiB |
| Updated launcher, game list with scrolling metadata/description | 11.21–11.57% | 39.41 MiB |

The updated build also includes the status bar and ROM visibility filtering.
These short samples establish a first result for this UI, not a full theme,
boot-time, energy, PSS or sustained frame-rate benchmark. Recheck with larger
libraries, artwork sets and future animated themes. Game launch/return needs
interactive regression checks on the console.

## Context and measurement limits

`--context` collects product/build identity, device model, kernel, governor,
frequency limits, systemd timing/critical chain and the first `Display ready`
journal entry. This happens once before the timed CPU samples. Missing optional
information is marked unavailable; no network credentials or user config is read.
`--memory` reads summed procfs smaps values once after the CPU intervals: RSS,
PSS, private clean/dirty mappings and swap, where permitted. PSS apportions shared
pages; neither RSS nor PSS fully accounts for GPU/display-driver allocations.
No target Python, installed monitoring agent or permanent sampling process is
required. This is a Linux target tool run from macOS/Linux development hosts.

Systemd's kernel/userspace duration excludes firmware and U-Boot. `Display ready`
is logged before fonts, visibility probing and the first rendered frame: it is
an early renderer proxy, not proof of a usable launcher. Measure power-button to
usable UI separately with an external recording. A future first-present event
can improve software timing without logging or allocating on every frame.

For a comparable baseline, record screen, theme, effects preference, content,
SD card, power state, governor and image build. Use the same scenario and timing
on AmberELEC; its idle CPU/RAM/boot values cannot be inferred from our measurements.
Repeat cold power-on checks separately from warm restarts and launcher-only
restarts. Game launch/return, cached list opening, FPS and input latency require
separate measurements; the idle sampler does not establish those metrics.

## RG351MP alpha5 baseline, 2026-10-19

Packaged launcher `a7f0715`, OS alpha5 (source published as `c5ef430e`),
KMSDRM 640x480, default theme, static Systems screen, 5 visible of 13 configured
systems. Default effects are off and no launcher.xml override was present.
Governor ondemand, CPU limits 816–1368 MHz. Three remote intervals of about
5.4–5.6 seconds, no UI input or game launch during sampling:

| Measurement | Observed |
| --- | --- |
| Launcher CPU, one core | 2.93–3.14% |
| Proc stat RSS | 38.27 MiB |
| One later smaps RSS / PSS | 35.60 / 33.96 MiB |
| Private clean / dirty mappings | 25.68 / 8.04 MiB |
| Process swap | 0 MiB |
| Systemd kernel + userspace | 2.502 + 4.693 = 7.195 s |
| First Display ready journal proxy | 7.232 s after kernel monotonic origin |

Proc stat RSS counters and a later smaps snapshot need not match: counters can
be approximate and the observations are not simultaneous. GPU memory is outside
this accounting. This short baseline is not a frame-rate/latency result or a
cold power-on measurement, and cannot establish a percentage gain over
AmberELEC without matching baseline tests.

The critical chain identifies systemd-hwdb-update before udev as a concrete boot
candidate: it recompiles an 11.7 MiB database in volatile `/run/hwdb.bin` each
boot, taking 2.879 s in this run. The inherited patch relocates the database to
/run; the image has no precompiled vendor database. Keep hardware properties and
hotplug behavior intact. Investigate generating the vendor database during the
build and retaining correct handling of user hwdb overrides before changing the
boot service. No hwdb service was disabled by this benchmark work.
