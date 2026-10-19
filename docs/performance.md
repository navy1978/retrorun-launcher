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
  status/progress changes. Sample battery/network every five seconds and local
  time every second; redraw status only when its displayed value changes.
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
  --label systems-idle --interval 10 --samples 3
```

Leave the selected screen unchanged during sampling. Repeat on the game list
with overflowing text, with short text, and during navigation. Compare the same
hardware, governor, display mode and content. Keep startup, scraping and game
execution separate from idle samples. Record whether the UI is responsive and
visually correct; CPU/RSS measurements do not measure frame rate or input latency.

The script reads process CPU ticks, uptime and resident pages from Linux procfs,
and tick/page sizes from the process auxiliary vector. All timing and reporting
run on the development host; nothing is installed as a benchmark daemon.
A process restart invalidates the sample.

For an effects comparison, use START → Animations: OFF, close the menu and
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
