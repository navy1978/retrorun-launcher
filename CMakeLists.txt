cmake_minimum_required(VERSION 3.16)

project(retrorun-launcher
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 REQUIRED)

add_executable(retrorun-launcher
    src/main.cpp
    src/app/Application.cpp
)

target_include_directories(retrorun-launcher PRIVATE
    src
)

target_link_libraries(retrorun-launcher PRIVATE
    SDL2::SDL2
)
