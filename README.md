# RetroRun Launcher

A lightweight SDL2 game launcher designed for RetroRun and Linux handhelds.

The future [RetroRun OS direction](docs/retrorun-os.md) records the minimal
system requirements, performance goals and original OS logo.

## Current status

The launcher can:

- parse EmulationStation `es_systems.cfg`
- display the selected system image with optional floating/sliding transitions
- scan ROM directories using configured extensions
- read optional EmulationStation `gamelist.xml` metadata
- render game artwork with a texture cache
- display clipped metadata with horizontal scrolling and a full-width description with automatic vertical scrolling
- navigate systems and games with keyboard or controller
- manage favorites from the X context menu (F on keyboard), show a star and browse Favorites across systems
- launch real RetroRun with individual process arguments and return to the launcher
- resolve updated cores before stable system cores
- retain legacy EmulationStation shell launch commands
- open a compact vertical options menu with START (F1 on a keyboard)
- open compact Quick Info with SELECT (F2 or Tab); About/Info/Credits are under Tools
- use default-theme PNG system icons with a bounded seven-slot texture cache
- clear the stale boot framebuffer after the first KMS frame for black game transitions
- hide systems without recognized ROMs, with an explicit Refresh systems action
- show time, date, IP and battery/charging on demand in Quick Info
- scrape the selected cartridge system on request using exact Libretro SHA-1 matches
- restart the launcher with the current selection, or request a clean Linux reboot/shutdown

[Favorites usage and persistence](docs/favorites.md) describe the new collection
and its current session-return behavior.

The default UI language is English. Select **Tools → Settings → Language → Italiano** for
Italian; the choice is saved in `launcher.xml` and changes cached UI labels
without rebuilding the screens. See [localization](docs/localization.md) for
catalogs, supported scope and build requirements.
The default system view shows only the selected system's unframed image centered
on screen, with left/right arrows to switch systems. Icons fit two thirds of the
previous maximum size; recognized games appear above the image and system
position below. Counts are cached and refreshed on game-list entry or explicit
Refresh systems. Time, date, IP and battery are available through SELECT → Quick Info. The game list remains aligned to the top.
Tools → Settings → Theme → Animations: ON/OFF enables gentle floating and directional transitions.
The preference is saved in `launcher.xml` beside `es_systems.cfg`, survives
launcher/game restarts, and takes precedence over the optional
`RETRORUN_SYSTEM_ANIMATIONS` environment default. Static mode remains the default
without a saved preference or environment override. No settings are read per frame.
The game view places developer, year and genre beneath the framed artwork.
A separate description section appears only when an existing gamelist supplies
a description; the current Libretro importer does not invent narrative text.
Other metadata remains available to future themes.
Theme settings also offer Metadata ON/OFF (cover and extra fields hidden, list
centered) and None/Slide/Fade system transitions. Tabs switch instantly.
Tools → Settings → Screensaver selects Off/1/3/5 minutes; the first wake input
is consumed. See [theme settings](docs/theme-settings.md).

The options menu defaults to returning to the launcher. Restart and shutdown
require a second confirmation: a question above horizontal OK/Cancel buttons,
with Cancel initially selected. Left/right selects a button, A confirms and B
cancels. System reboot and
shutdown use systemd on Linux; macOS displays an unavailable message. Menu text
textures are cached, and fonts/textures are released before SDL_ttf shuts down.

The example ROM files are placeholders used only to test discovery.

## Dependencies

- CMake
- GNU gettext `msgfmt` (build time only)
- SDL2
- SDL2_ttf
- SDL2_image
- pugixml
- libcurl and OpenSSL development libraries for the optional scraper helper

### macOS

    brew install cmake sdl2 sdl2_ttf sdl2_image pugixml curl openssl gettext

### Linux (Debian/Ubuntu)

    sudo apt-get install build-essential cmake pkg-config gettext libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libpugixml-dev libcurl4-openssl-dev libssl-dev

CMake uses the libraries' imported targets when available and falls back to
`pkg-config` for older distribution packages. Linux ARM64 compilation and
process-launch tests have been verified on Ubuntu 20.04 with GCC 9.4 and CMake
3.16. A desktop build uses that distribution's libraries; build against the
handheld firmware's SDK/sysroot before treating a binary as deployable there.

## Build

    cmake -S . -B build
    cmake --build build -j 4
    (cd build && ctest --output-on-failure)

### RG351MP target SDK build

On a Linux build host with CMake and pkg-config, use an existing AmberELEC
**RG351MP target toolchain**, including its SDL2/SDL2_ttf/SDL2_image headers and
libraries. The generic compiler-only RK3326 SDK may not contain these packages.
Provide a separate pugixml source directory with its upstream CMakeLists.txt:

```sh
./tools/build-rg351mp.sh /absolute/path/to/target/toolchain /absolute/path/to/pugixml
```

The script builds pugixml statically into `build/rg351mp/deps`, then builds the
launcher, its session supervisor and process tests in `build/rg351mp/launcher-build`. An optional third
argument changes the output directory. It does not install anything into the
shared SDK or a device. The toolchain selects Cortex-A35, restricts dependency
lookup to target paths, and omits build-machine runtime library paths. Legacy
unqualified package targets (including pugixml 1.9) are supported.

Run target tests on a compatible target runtime; do not assume the build host's
Ubuntu libraries can run them. Verify the executable's required glibc/libstdc++
symbol versions and SDL libraries against the actual console before deployment.
A successful SDK build does not yet verify the display, controller or launch/
return cycle on hardware. Include pugixml's upstream license if distributing a
binary with it statically linked.

## Run

From the repository root (legacy mock paths depend on the working directory):

    cd build
    ./retrorun-launcher ../examples/es_systems.cfg

The existing example remains a mock/discovery fixture. Its ROMs are text
placeholders, not playable games.

## Real RetroRun launch configuration

Copy `examples/es_systems.retrorun.cfg` to `examples/es_systems.local.cfg`
(ignored by Git), then adapt it to your installation and real ROM directory.
Launch the local configuration from the repository root:

    ./build/retrorun-launcher examples/es_systems.local.cfg

Each system can define a structured launch block:

```xml
<retrorun>
    <executable>/usr/bin/retrorun</executable>
    <core>gambatte_libretro.so</core>
    <userCores>/storage/cores</userCores>
    <systemCores>/system/cores</systemCores>
    <workingDirectory>/storage</workingDirectory>
    <config>/storage/.config/retrorun/retrorun.cfg</config>
    <saveDirectory>/storage/saves/gb</saveDirectory>
    <systemDirectory>/storage/bios</systemDirectory>
</retrorun>
```

`GameLauncher` resolves paths and prepares an argument vector. Its process runner
uses POSIX `fork`/`execv`/`waitpid` on macOS and Linux, without a shell for structured
launches. It reports startup errors, decoded exit codes and terminating signals.
`Application` prepares the launch and exits its event loop. `main` destroys the
UI, textures, fonts, controller and SDL, then uses `execv` to replace the launcher
with the adjacent `retrorun-launcher-session` executable. This tiny C supervisor
links only libc on Linux and blocks in `waitpid` while RetroRun runs. It logs the
exit status or signal, then replaces itself with the launcher and passes the
selected system name and absolute ROM path. The tracked PID stays the same.
Deploy **both executables in the same directory**. A missing supervisor or invalid
core is reported before tearing down the usable UI. Structured launches use no
shell. There is no polling thread or process-list scan.

RetroRun's CLI was verified in its local `src/main.cpp`, config parser, SDL input
implementation, README and Makefiles, at source commit `93f6b90`:

```text
retrorun [-c CONFIG] [-d BIOS_DIRECTORY] [-s SAVE_DIRECTORY] CORE ROM
```

The core and ROM are positional paths, not core names passed to a `--core` option.
No particular working directory is required by RetroRun. Its SDL default config
is `./retrorun.cfg`; the native GO2 default is distribution-specific, and a local
`retrorun.cfg` can override that default. An explicit `-c` avoids that ambiguity.
Save and system directories default to `.` in RetroRun if their options are omitted.

Configuration rules:

- `core` is required. A filename searches `userCores` first, then `systemCores`
  (defaults `/storage/cores` and `/system/cores`). A core containing `/` is an
  explicit path and bypasses that search. Invalid user overrides produce an
  error; remove the override to restore the stable core. No downloads or core
  management UI are implemented.
- `executable` defaults to `retrorun`, resolved through the launcher's `PATH`.
  Paths containing `/` are resolved directly.
- Configured relative paths use the directory containing `es_systems.cfg`.
  `~/` is supported; shell variables and wildcards are not expanded.
- `workingDirectory` defaults to the systems configuration directory. Only the
  child's working directory changes.
- `config`, `saveDirectory` and `systemDirectory` are optional. An explicit config
  and BIOS directory must exist; save directories are created on launch.
- `<retrorun>` takes precedence over `<command>` when both exist. An invalid
  structured configuration is reported without silently running the fallback.

For Apple Silicon use a macOS ARM64 RetroRun executable and a libretro `.dylib`,
for example `~/Documents/cores/gambatte_libretro.dylib`. OpenEmu `.oecoreplugin`
bundles use a different plugin interface and cannot replace a libretro core.
Official macOS ARM64 libretro binaries are available from the
[libretro buildbot](https://buildbot.libretro.com/nightly/apple/osx/arm64/latest/).
For Linux/ARM use executable/core binaries matching that target's architecture
and runtime libraries; `.dylib` files cannot be used there.

### Manual launch/return test

1. Configure a real GB ROM folder and Gambatte core, with separate test saves.
2. Start the launcher, enter Game Boy, select Tetris and note its position/artwork.
3. Press Enter or controller A. RetroRun should appear; the GUI process is replaced
   by the small session supervisor while the game runs.
4. Play, then exit RetroRun: Escape/window close on SDL, or its controller exit
   combination (normally Select + Start, subject to confirmation settings).
5. Confirm the launcher returns to the same system/game with metadata/artwork
   restored. Each process restart logs a scan of the selected system only;
   other systems are not scanned. Artwork loads lazily into the new renderer.
6. Repeat, then exit the launcher normally. Also try a missing core and a child
   returning a nonzero status: the launcher must remain usable.

No launcher UI, SDL resources or metadata/artwork caches remain resident during
gameplay. On return, the selected system's ROM list and metadata are reloaded,
and the selected ROM is restored by path rather than a possibly changed index.
A removed ROM falls back to the first game; a removed system leaves the system list
usable. The entire ROM collection is never scanned on return. Full process
replacement releases KMSDRM state and also resets UI/driver allocations between
sessions. View resources still shut down before `TTF_Quit()`, idempotently.

### Crash recovery with systemd

For a handheld OS, use the existing system manager to supervise this PID rather
than adding a daemon that searches for missing processes. The example
[`config/retrorun-launcher.service`](config/retrorun-launcher.service) runs the
launcher directly, restarts it on exit/crash and limits repeated startup failures.
It is a deployment template: adapt installation paths and required device
services, disable the existing frontend, then install/enable it in the OS image.
It is **not installed or enabled automatically** on a development console.

The unit uses a small selection checkpoint in RAM under `/run`. To test it:

```sh
./build/retrorun-launcher examples/es_systems.local.cfg --state /tmp/retrorun-selection
```

Selection changes write a private temporary file and atomically rename it;
unchanged selections do not write. The checkpoint is tied to the systems config
path. After a GUI or supervisor crash, systemd starts the same command and the
launcher reads the checkpoint. During a normal game session the supervisor passes
resume arguments directly, preserving the checkpoint option. A service stop
signals the game and does not reopen the UI. A game crash/nonzero exit/exec
failure returns to the launcher. `SIGKILL` of the supervisor requires systemd's
restart policy; `KillMode=control-group` also cleans up remaining game children.
An alive but hung game needs a separate watchdog strategy, which is not
implemented. Runtime checkpoints survive service restarts, not a device reboot.
Do not run this service alongside EmulationStation.

### Automated checks and optional real emulation smoke test

CTest exercises real child processes with literal argument preservation, shell
quoting compatibility, working directories, stable/updated core resolution,
configuration errors, exec/chdir failures, nonzero exit status and signals. It
requires no emulator, core, ROM or GUI. With Python 3 available, CTest also
checks the actual C supervisor's same-PID resume, literal arguments, checkpoint
propagation, game crashes, exec/chdir errors and termination without respawning.
Selection tests check checkpoint round trips and invalid/mismatched files.

For an opt-in three-second real emulation test (requires a graphical session):

    cmake --build build --target real-retrorun-smoke -j 4
    ./build/real-retrorun-smoke examples/es_systems.local.cfg "/absolute/path/Tetris.gb"

This uses the first configured system and adds RetroRun's verified
`--benchmark 3 --benchmark-warmup 0` options to the prepared arguments. RetroRun
benchmark mode avoids persistent SRAM/savestate writes. This checks real core
loading, emulation and process exit; use the manual procedure to verify the UI
cycle and physical controls. The smoke test requires RetroRun benchmark support
and is excluded from ordinary builds/CTest.

## Legacy launch commands

Existing `<command>` configurations remain supported with `%ROM%` (absolute
path), `%SYSTEM%` and `%BASENAME%` (filename without extension). Dynamic values
are POSIX shell-quoted. These trusted configuration templates run through
`/bin/sh -c` and inherit the launcher's working directory, preserving Step 7
behavior. Use structured `<retrorun>` for direct execution.

## Performance design

System rows use locally cached PNG icons from the maintainer-selected
[ES-DE collection](https://gitlab.com/es-de/themes/system-graphics-mini); see
[asset provenance](resources/themes/default/icons/systems/SOURCE.md).

System-list text is cached and static screens wait for input instead of continuously
redrawing. See [rendering policy and hardware measurements](docs/performance.md)
for the benchmark procedure and its limits.

Game metadata and artwork remain separate from launch configuration. Artwork is
cached while browsing. During gameplay the GUI is gone; only the libc session
supervisor remains asleep. The selected system is rebuilt on return rather than
keeping UI caches in RAM. Measure supervisor RSS/PSS, return latency and browsing
CPU on hardware; executable size is not its memory footprint. Controller
reconnects, other cores/devices, hang recovery, audio and save permissions still
need broader testing. Boot time must be measured with the actual OS image.

## License

GPL-3.0
