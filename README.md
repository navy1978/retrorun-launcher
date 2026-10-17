# RetroRun Launcher

A lightweight game launcher designed for RetroRun and Linux handhelds.

## Current status

RetroRun Launcher can currently:

- parse EmulationStation `es_systems.cfg`
- display systems in an SDL2 carousel
- navigate with keyboard left/right
- navigate with a supported SDL2 game controller D-pad
- animate transitions between systems
- scale the UI to the current window size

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

From the build directory:

    ./retrorun-launcher ../examples/es_systems.cfg

Controls:

- Left / Right: change system
- Enter / Space: select system (placeholder for now)
- Escape: exit
- Controller D-pad Left / Right: change system
- Controller A: select system
- Controller B: exit

## Architecture

    es_systems.cfg
          |
          v
    ESSystemsParser
          |
          v
      System model
          |
          v
    SystemCarousel
          |
          v
        SDL2

The UI layer does not depend on EmulationStation. EmulationStation
configuration is translated into RetroRun Launcher's internal models.

## Planned next steps

- ROM discovery
- game list
- gamelist.xml metadata
- artwork
- RetroRun launch integration
- theme engine
- partial EmulationStation theme compatibility

## License

GPL-3.0
