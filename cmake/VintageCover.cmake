include_guard(GLOBAL)
get_filename_component(VINTAGE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${VINTAGE_ROOT}/cmake/Dependencies.cmake")
launcher_dependency(SDL2 SDL2::SDL2 sdl2)
launcher_dependency(SDL2_image SDL2_image::SDL2_image SDL2_image)
find_package(Threads REQUIRED)
launcher_dependency(Freetype Freetype::Freetype freetype2)
add_library(vintage-cover STATIC "${VINTAGE_ROOT}/src/artwork/VintageCover.cpp")
target_include_directories(vintage-cover PUBLIC "${VINTAGE_ROOT}/src")
target_link_libraries(vintage-cover PUBLIC SDL2::SDL2 SDL2_image::SDL2_image Threads::Threads Freetype::Freetype)

# Verify prepared, bounded runtime derivatives at configuration time. The asset
# preparation tool is host-only and is not a runtime/build dependency on devices.
file(STRINGS "${VINTAGE_ROOT}/resources/themes/default/no-cover/SHA256SUMS" VINTAGE_SUMS)
foreach(entry IN LISTS VINTAGE_SUMS)
    string(REGEX MATCH "^([0-9a-f]+)  ([a-z0-9.-]+)$" valid "${entry}")
    if(NOT valid)
        message(FATAL_ERROR "Invalid no-cover resource checksum entry")
    endif()
    set(expected "${CMAKE_MATCH_1}")
    set(asset "${CMAKE_MATCH_2}")
    file(SHA256 "${VINTAGE_ROOT}/resources/themes/default/no-cover/${asset}" actual)
    if(NOT actual STREQUAL expected)
        message(FATAL_ERROR "No-cover resource checksum mismatch: ${asset}")
    endif()
endforeach()

# Standalone scraper/tests need the same resources even when the GUI target was
# not built. Copy once per asset revision; the full GUI theme copy remains valid.
file(GLOB_RECURSE VINTAGE_RUNTIME_FILES CONFIGURE_DEPENDS
    "${VINTAGE_ROOT}/resources/themes/default/no-cover/*"
    "${VINTAGE_ROOT}/resources/themes/default/icons/systems/*")
set(VINTAGE_RESOURCE_STAMP "${CMAKE_BINARY_DIR}/vintage-cover-resources.stamp")
add_custom_command(OUTPUT "${VINTAGE_RESOURCE_STAMP}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${VINTAGE_ROOT}/resources/themes/default/no-cover"
        "${CMAKE_BINARY_DIR}/resources/themes/default/no-cover"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${VINTAGE_ROOT}/resources/themes/default/icons/systems"
        "${CMAKE_BINARY_DIR}/resources/themes/default/icons/systems"
    COMMAND ${CMAKE_COMMAND} -E touch "${VINTAGE_RESOURCE_STAMP}"
    DEPENDS ${VINTAGE_RUNTIME_FILES} VERBATIM)
add_custom_target(vintage-cover-resources DEPENDS "${VINTAGE_RESOURCE_STAMP}")
add_dependencies(vintage-cover vintage-cover-resources)
