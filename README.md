# RetroRun Launcher

A lightweight game launcher designed for RetroRun and Linux handhelds.

## Current status

The launcher can:

- parse EmulationStation `es_systems.cfg`
- display an animated system carousel
- scan ROM directories using configured extensions
- display a navigable game list
- read optional EmulationStation `gamelist.xml` metadata
- merge metadata with games discovered from the filesystem
- show game title, description, developer, publisher, genre, players,
  release year and favorite status
- work without `gamelist.xml`

The example ROM files are placeholders used only to test discovery.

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

## Metadata design

The ROM directory remains the source of truth for installed games.

If a `gamelist.xml` exists in that ROM directory, RetroRun Launcher
parses it and enriches matching ROMs with metadata. A missing, invalid,
or incomplete gamelist does not prevent the launcher from showing ROMs.

Supported fields currently include:

- name
- desc
- image
- marquee
- video
- developer
- publisher
- genre
- players
- releasedate
- rating
- playcount
- favorite

Artwork paths are parsed in this step but are not rendered yet.

## Planned next steps

- SDL_image artwork rendering
- richer game detail layout
- RetroRun launch integration
- theme engine
- partial EmulationStation theme compatibility

## License

GPL-3.0
