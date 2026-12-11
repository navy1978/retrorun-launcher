cmake_minimum_required(VERSION 3.16)

# Autonomous scraper: no menu window/renderer. CPU cover composition uses
# SDL_image, private FreeType instances and prepared no-cover resources.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(retrorun-scraper VERSION 0.1.0 LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    include(CTest)
endif()
get_filename_component(SCRAPER_SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
include("${SCRAPER_SOURCE_ROOT}/cmake/Dependencies.cmake")
include(GNUInstallDirs)
include(../system-service/manuals/BuildCredentials.cmake)
launcher_dependency(PugiXML pugixml::pugixml pugixml)
launcher_dependency(CURL CURL::libcurl libcurl)
find_package(OpenSSL REQUIRED)
launcher_dependency(ZLIB ZLIB::ZLIB zlib)

set(CHDR_ROOT "${SCRAPER_SOURCE_ROOT}/third_party/libchdr")
file(GLOB CHDR_SOURCES CONFIGURE_DEPENDS "${CHDR_ROOT}/src/*.c")
add_library(scraper-chdr STATIC ${CHDR_SOURCES}
    "${CHDR_ROOT}/deps/lzma-25.01/src/LzmaDec.c"
    "${CHDR_ROOT}/deps/zstd-1.5.7/zstddeclib.c")
target_include_directories(scraper-chdr PUBLIC "${CHDR_ROOT}/include")
target_compile_definitions(scraper-chdr PRIVATE CHDR_SYSTEM_ZLIB _POSIX_C_SOURCE=200809L)
target_link_libraries(scraper-chdr PUBLIC ZLIB::ZLIB)
add_library(scraper-minizip STATIC
    "${SCRAPER_SOURCE_ROOT}/third_party/minizip/unzip.c"
    "${SCRAPER_SOURCE_ROOT}/third_party/minizip/ioapi.c")
target_compile_definitions(scraper-minizip PRIVATE NOUNCRYPT _POSIX_C_SOURCE=200809L)
target_link_libraries(scraper-minizip PUBLIC ZLIB::ZLIB)
add_library(scraper-core STATIC
    "${SCRAPER_SOURCE_ROOT}/src/scrape/LibretroScraper.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/scrape/RdbReader.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/scrape/MetadataIndex.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/scrape/ArtworkNames.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/scrape/DiscIdentity.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/scrape/ZipIdentity.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/library/RomScanner.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/config/GamelistParser.cpp")
target_include_directories(scraper-core PUBLIC "${SCRAPER_SOURCE_ROOT}/src")
target_link_libraries(scraper-core PUBLIC scraper-minizip scraper-chdr CURL::libcurl OpenSSL::Crypto pugixml::pugixml)
add_executable(retrorun-scraper
    "${SCRAPER_SOURCE_ROOT}/src/scrape/ScraperMain.cpp"
    "${SCRAPER_SOURCE_ROOT}/src/config/ESSystemsParser.cpp")
target_include_directories(retrorun-scraper PRIVATE "${SCRAPER_SOURCE_ROOT}/src/screenscraper"
    "${CMAKE_CURRENT_BINARY_DIR}/manuals-generated")
include("${SCRAPER_SOURCE_ROOT}/cmake/VintageCover.cmake")
if(NOT TARGET launcher-messages)
    add_library(launcher-messages STATIC "${SCRAPER_SOURCE_ROOT}/src/i18n/Messages.cpp")
    target_include_directories(launcher-messages PUBLIC "${SCRAPER_SOURCE_ROOT}/src")
endif()
target_link_libraries(retrorun-scraper PRIVATE scraper-core vintage-cover launcher-messages)
# Preserve the existing sibling-tool development layout in combined builds.
set_target_properties(retrorun-scraper PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
install(TARGETS retrorun-scraper RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT scraper)
install(FILES "${SCRAPER_SOURCE_ROOT}/LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-scraper"
    RENAME COPYING COMPONENT scraper)
foreach(notice IN ITEMS LICENSE.txt DR_FLAC_LICENSE.txt deps/lzma-25.01/LICENSE deps/zstd-1.5.7/LICENSE)
    if(notice STREQUAL "LICENSE.txt")
        set(installed_name libchdr.txt)
    elseif(notice STREQUAL "DR_FLAC_LICENSE.txt")
        set(installed_name dr_flac.txt)
    elseif(notice MATCHES "lzma")
        set(installed_name lzma.txt)
    else()
        set(installed_name zstd.txt)
    endif()
    install(FILES "${CHDR_ROOT}/${notice}" DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-scraper"
        RENAME "${installed_name}" COMPONENT scraper)
endforeach()

install(FILES "${SCRAPER_SOURCE_ROOT}/third_party/minizip/LICENSE"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-scraper" RENAME minizip.txt COMPONENT scraper)

if(BUILD_TESTING)
    foreach(pair IN ITEMS "metadata-actions;MetadataActionsTests.cpp" "disc-identity;DiscIdentityTests.cpp" "scraper;ScraperTests.cpp")
        list(GET pair 0 name)
        list(GET pair 1 file)
        add_executable(${name}-tests "${SCRAPER_SOURCE_ROOT}/tests/${file}")
        target_link_libraries(${name}-tests PRIVATE scraper-core)
        add_test(NAME ${name} COMMAND ${name}-tests)
    endforeach()
    add_executable(scraper-client-tests "${SCRAPER_SOURCE_ROOT}/tests/ScraperClientTests.cpp"
        "${SCRAPER_SOURCE_ROOT}/src/launch/ScrapeJob.cpp")
    target_include_directories(scraper-client-tests PRIVATE "${SCRAPER_SOURCE_ROOT}/src")
    target_link_libraries(scraper-client-tests PRIVATE pugixml::pugixml vintage-cover)
    add_test(NAME scraper-client COMMAND scraper-client-tests $<TARGET_FILE:retrorun-scraper>)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
        add_test(NAME scraper-native-archives COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/NativeArchiveScraperTests.py" "$<TARGET_FILE:retrorun-scraper>" "${CMAKE_CURRENT_SOURCE_DIR}/../..")
        add_test(NAME scraper-zip COMMAND "${Python3_EXECUTABLE}" "${SCRAPER_SOURCE_ROOT}/tests/ScraperZipTests.py"
            $<TARGET_FILE:retrorun-scraper> "${SCRAPER_SOURCE_ROOT}")
        add_test(NAME scraper-cli COMMAND "${Python3_EXECUTABLE}" "${SCRAPER_SOURCE_ROOT}/tests/ScraperCliTests.py"
            $<TARGET_FILE:retrorun-scraper> "${SCRAPER_SOURCE_ROOT}")
    endif()
    add_executable(disc-probe EXCLUDE_FROM_ALL "${SCRAPER_SOURCE_ROOT}/tools/DiscProbe.cpp")
    target_link_libraries(disc-probe PRIVATE scraper-core)
endif()

# Resources are shared with the GUI and included by existing OS theme packaging.
install(DIRECTORY "${SCRAPER_SOURCE_ROOT}/resources/themes/default/no-cover"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/retrorun-launcher/themes/default" COMPONENT scraper)
