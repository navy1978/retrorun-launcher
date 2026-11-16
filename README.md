# RetroRun Launcher

A lightweight C++/SDL2 frontend for RetroRun OS and Linux handhelds. The primary
hardware reference is the RG351MP: RK3326, 640×480, controller-first navigation.

RetroRun OS is derived from [AmberELEC](https://github.com/AmberELEC/AmberELEC).
The launcher is a separate component of that independently maintained distribution.
See the [build and packaging guide](docs/BUILDING.md) for native builds, RG351MP
cross-compilation and matching GUI/backend deployment.

## 1.0.0-rc.1 preparation

This is a release-candidate source version, not a declaration that a fresh OS
image has passed hardware acceptance. Existing native/ARM tests and staged device
updates are distinct from a clean-card image test.

The interface uses Systems, Favorites, Activity, X-TRA and Tools. Up/down moves within
lists, left/right switches tabs, A opens, B returns and L1/R1 pages long lists.
Systems, Activity and Tools use a left list and a right contextual illustration.
Selected labels are white, other items muted, focus red, and persistent/status
indicators gold. START opens Quick Menu; SELECT opens Quick Info.

Game lists use configured extensions and optional EmulationStation-compatible
`es_systems.cfg`/`gamelist.xml` data. Features include core/system/ROM preferences,
save-state selection, favorites/history, scraping, RetroAchievements, manuals,
file management, backup and optional Internet Archive/Media browsing. Media uses
external mpv with IPC, optional cached XMLTV guides and aspect controls. The
launcher does not embed a browser or video decoder.

[Demo Scene](docs/DEMO-SCENE.md), under X-TRA, offers verified video downloads
and offline viewing through the existing Media player. Local user-added recordings
and optional DOSBox Pure productions are also supported.

[Backup & Restore](docs/rclone-backups.md) provides category-based local/cloud
backups, automatic discovery, verification and guided cloud accounts. Existing
backup files and rclone accounts remain compatible.

[Emulator Test Suite](docs/emulator-test-suite.md) downloads checksum-verified,
licensed test programs outside the game library and checks the normal core launch
and return path. Launch success is distinct from emulation accuracy.

See [Settings navigation and theme previews](docs/settings-navigation.md) for
the four settings categories and non-destructive palette preview.

## Component boundary

The executable owns SDL, input, navigation, dialogs, theme/artwork/text caches and
presentation. It calls independently buildable backend components installed by
RetroRun OS. Persistence, library policy, launch preparation, hardware queries and
media process control are built into the SDL-free `retrorun-frontend-backend`
shared component, not the GUI executable. Heavy/network/admin operations use
on-demand system, library, core and scraper workers. No new resident daemon is
required. See [the boundary contract](docs/component-boundaries.md).

Backend source remains in this repository for coordinated development; repository
location is distinct from runtime/build ownership. Shared-component ABI changes
require a matching backend and launcher. A library is not process isolation:
media control remains in-process to preserve display handoff/input responsiveness.

During a game the launcher exits, leaving a small libc supervisor to restore the
selection afterward. The backend library leaves memory with the launcher.
User ROMs, BIOS files and external BIOS/manual scripts are not distributed here.

English is the default language. Settings → Language also offers Italian and
initial Spanish, French, Dutch, German and Portuguese catalogs. Untranslated
technical messages fall back to English; see [translation coverage](docs/translations.md).
Settings, theme choices, notification/sound controls and accepted notices persist
through the backend. Existing configuration file formats remain compatible.
See [localization](docs/localization.md), [media](docs/media-v1.md),
[EPG](docs/media-epg.md), [favorites](docs/favorites.md) and
[RetroRun OS](docs/retrorun-os.md).

## Dependencies

- CMake
- GNU gettext `msgfmt` (build time only)
- SDL2
- SDL2_ttf
- SDL2_image
- pugixml
- libcurl and OpenSSL development libraries for the optional scraper helper
- FreeType development headers for CPU vintage missing-cover composition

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

On a Linux build host with CMake and pkg-config, use an existing compatible RG351MP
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

Missing artwork: [vintage cover states, deterministic schema, cache and worker](docs/vintage-missing-covers.md).
