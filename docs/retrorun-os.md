# RetroRun OS

RetroRun OS boots directly into RetroRun Launcher on the RG351MP (RK3326).
The launcher is an independent SDL2 frontend; RetroRun is the separate libretro
runtime. The source is preparing `1.0.0-rc.1`; a fresh image test remains required.

The image selects its own launcher, service packages and core set. It does not
need a desktop or EmulationStation frontend. GAMES stores user content; runtime
and core binaries live on the OS side. Proprietary BIOS/ROM content is not bundled.

## Provenance

The build engine, hardware integration and some package recipes derive from
AmberELEC and its upstream projects. Original headers, licenses and third-party
asset credits remain applicable. RetroRun branding replaces obsolete product
branding, not authorship. Removing or resetting Git history does not remove that
provenance. Unsupported hardware and unused recipes in a source tree do not imply
that they are included in an installed image.

## Lifecycle and performance

The launcher and its shared backend leave memory during gameplay. A libc
supervisor waits for RetroRun and restores navigation. systemd handles service
crashes; no extra resident process-scanning daemon is added. Media playback uses
external mpv and preserves the SDL handoff strategy already tested on RG351MP.

Measure boot, UI RAM/CPU, launch/return, decoding and battery behavior on the real
hardware. Do not infer performance improvements from another distribution's
unmatched measurements. See [component boundaries](component-boundaries.md).

## Branding

The supplied RetroRun OS logo is preserved unchanged.

![RetroRun OS logo](../resources/branding/retrorun-os-logo.png)
