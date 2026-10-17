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

## Architecture

RetroRun Launcher handles:

- System navigation
- Game navigation
- Metadata
- Artwork
- Themes
- Launching games

RetroRun handles:

- Libretro cores
- Input
- Video
- Audio
- Core options
- Save states
- Runtime configuration

## Planned flow

    Boot
      |
      v
    RetroRun Launcher
      |
      +-- Systems
      |     |
      |     v
      |   Games
      |     |
      |     v
      +--> RetroRun
              |
              v
          libretro core

## Status

Early development.

Initial target platform: Linux / RK3566 handhelds.

Development is also supported on macOS for easier UI development
and testing.

## License

GPL-3.0
