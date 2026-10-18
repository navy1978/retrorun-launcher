# RetroRun Launcher

A lightweight SDL2 game launcher designed for RetroRun and Linux handhelds.

## Current status

The launcher can:

- parse EmulationStation `es_systems.cfg`
- display an animated system carousel
- scan ROM directories using configured extensions
- read optional EmulationStation `gamelist.xml` metadata
- render game artwork with a texture cache
- navigate systems and games with keyboard or controller
- launch real RetroRun with individual process arguments and return to the launcher
- resolve updated cores before stable system cores
- retain legacy EmulationStation shell launch commands

The example ROM files are placeholders used only to test discovery.

## Dependencies

- CMake
- SDL2
- SDL2_ttf
- SDL2_image
- pugixml

### macOS

    brew install cmake sdl2 sdl2_ttf sdl2_image pugixml

## Build

    cmake -S . -B build
    cmake --build build -j 4
    ctest --test-dir build --output-on-failure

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
`Application` handles hiding/restoring its SDL window around that synchronous call.
There is no new dependency, worker thread, background service or per-frame work.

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
3. Press Enter or controller A. RetroRun should appear while the launcher is hidden.
4. Play, then exit RetroRun: Escape/window close on SDL, or its controller exit
   combination (normally Select + Start, subject to confirmation settings).
5. Confirm the launcher returns to the same system/game with metadata/artwork
   intact. Its log must contain one `Found ... games` line for that system entry;
   returning from RetroRun must not add another scan line.
6. Repeat, then exit the launcher normally. Also try a missing core and a child
   returning a nonzero status: the launcher must remain usable.

The renderer and views remain alive, so selected indices, metadata and artwork
textures survive. Buffered keyboard/controller navigation is discarded on return
to prevent accidental relaunch. Shutdown still releases view resources before
`TTF_Quit()` and remains idempotent.

### Automated checks and optional real emulation smoke test

CTest exercises real child processes with literal argument preservation, shell
quoting compatibility, working directories, stable/updated core resolution,
configuration errors, exec/chdir failures, nonzero exit status and signals. It
requires no emulator, core, ROM or GUI.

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

Game metadata and artwork remain separate from launch configuration. Artwork is
cached and the launcher stays alive while the emulator runs, allowing a fast
return to the selected game. Handheld DRM/input resource release and reacquisition still require testing
on RG351MP: hiding an SDL window alone does not establish correct KMS/DRM
ownership transfer. Controller reconnects, display recovery, normal/crash exits,
audio and save permissions must also be verified on hardware. Launcher startup,
launch/return latency and RAM usage remain to be benchmarked on RK3326.

## License

GPL-3.0
