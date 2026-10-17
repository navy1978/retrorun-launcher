# RetroRun Launcher

A lightweight game launcher designed for RetroRun and Linux handhelds.

RetroRun Launcher aims to provide a fast, simple and visually rich
interface for browsing systems and games while keeping RetroRun focused
on what it does best: running libretro cores.

## Goals

- Lightweight and fast
- Designed for handheld gaming devices
- Controller-first interface
- SDL2 based
- EmulationStation configuration compatibility
- EmulationStation gamelist compatibility
- Partial EmulationStation theme compatibility
- Direct RetroRun integration
- No dependency on RetroArch
- No dependency on EmulationStation at runtime

## Current status

The launcher can currently:

- initialize SDL2
- open the launcher window
- parse an EmulationStation `es_systems.cfg`
- load system name, full name, ROM path, extensions, platform and theme
- print the loaded systems for development/debugging

## Build dependencies

- CMake
- SDL2
- pugixml

### macOS with Homebrew

    brew install cmake sdl2 pugixml

## Build

    mkdir build
    cd build
    cmake ..
    cmake --build .

## Test with the included configuration

From the `build` directory:

    ./retrorun-launcher ../examples/es_systems.cfg

The terminal should report the three example systems and the SDL2 launcher
window should open.

Press Escape to exit.

## Architecture

RetroRun Launcher is kept separate from RetroRun itself.

    EmulationStation configuration
                |
                v
        RetroRun Launcher
                |
                v
            RetroRun
                |
                v
          libretro core

This allows RetroRun to remain a lightweight standalone libretro frontend
that can continue to be integrated into other distributions.

## Planned next steps

- system carousel
- ROM discovery
- game list
- gamelist.xml metadata
- artwork
- RetroRun launch integration
- theme engine
- partial EmulationStation theme compatibility

## License

GPL-3.0
