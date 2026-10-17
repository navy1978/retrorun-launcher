# RetroRun Launcher

A lightweight game launcher designed for RetroRun and Linux handhelds.

## Current status

The launcher can:

- parse EmulationStation `es_systems.cfg`
- display an animated system carousel
- scan each system ROM directory using its configured extensions
- enter a system and display its games
- navigate systems and games with keyboard or controller
- return from the game list to the system carousel

The example ROM files are empty placeholders used only to test discovery.

## Dependencies

- CMake
- SDL2
- SDL2_ttf
- pugixml

### macOS

    brew install cmake sdl2 sdl2_ttf pugixml

## Build

    rm -rf build
    mkdir build
    cd build
    cmake ..
    cmake --build .

## Run

    ./retrorun-launcher ../examples/es_systems.cfg

### System view

- Left / Right: change system
- Enter / Space: open system
- Escape: exit
- Controller D-pad Left / Right: change system
- Controller A: open system
- Controller B: exit

### Game view

- Up / Down: select game
- Enter / Space: select game
- Escape / Backspace: return to systems
- Controller D-pad Up / Down: select game
- Controller A: select game
- Controller B: return to systems

Selecting a game currently prints its path to the terminal. RetroRun launch
integration will be added later.

## Architecture

    es_systems.cfg
          |
          v
    ESSystemsParser
          |
          v
       System
       /    \
      v      v
 Carousel  RomScanner
              |
              v
             Game
              |
              v
          GameListView

## Planned next steps

- gamelist.xml metadata
- artwork
- RetroRun launch integration
- theme engine
- partial EmulationStation theme compatibility

## License

GPL-3.0
