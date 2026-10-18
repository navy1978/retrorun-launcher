cmake_minimum_required(VERSION 3.16)

project(retrorun-launcher VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 REQUIRED)
find_package(SDL2_ttf REQUIRED)
find_package(SDL2_image REQUIRED)
find_package(PugiXML REQUIRED)

add_executable(retrorun-launcher
    src/main.cpp
    src/app/Application.cpp
    src/config/ESSystemsParser.cpp
    src/config/GamelistParser.cpp
    src/library/RomScanner.cpp
    src/ui/SystemCarousel.cpp
    src/ui/GameListView.cpp
)

target_include_directories(retrorun-launcher PRIVATE src)

target_link_libraries(retrorun-launcher PRIVATE
    SDL2::SDL2
    SDL2_ttf::SDL2_ttf
    SDL2_image::SDL2_image
    pugixml::pugixml
)
