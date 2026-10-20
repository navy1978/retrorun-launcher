cmake_minimum_required(VERSION 3.16)

project(retrorun-launcher VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Older Linux distributions provide pkg-config files without the modern CMake
# imported targets. Prefer the package's target, with a pkg-config fallback.
function(launcher_dependency package target module)
    find_package(${package} QUIET)
    if(NOT TARGET ${target} AND TARGET ${module})
        get_target_property(_imported ${module} IMPORTED)
        if(_imported)
            set_property(TARGET ${module} PROPERTY IMPORTED_GLOBAL TRUE)
        endif()
        add_library(${target} ALIAS ${module})
    endif()
    if(NOT TARGET ${target})
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(${package} REQUIRED IMPORTED_TARGET GLOBAL ${module})
        add_library(${target} ALIAS PkgConfig::${package})
    endif()
endfunction()

launcher_dependency(SDL2 SDL2::SDL2 sdl2)
launcher_dependency(SDL2_ttf SDL2_ttf::SDL2_ttf SDL2_ttf)
launcher_dependency(SDL2_image SDL2_image::SDL2_image SDL2_image)
launcher_dependency(PugiXML pugixml::pugixml pugixml)

# GNU gettext is a build tool only; the GUI reads the bounded UTF-8 MO catalog
# without depending on installed Linux locales or changing the numeric locale.
find_program(RETRORUN_MSGFMT msgfmt HINTS /opt/homebrew/opt/gettext/bin "${RETRORUN_SDK}/bin")
if(NOT RETRORUN_MSGFMT)
    message(FATAL_ERROR "GNU gettext msgfmt is required to compile UI catalogs")
endif()
file(GLOB launcher_po CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/po/*.po")
set(launcher_catalogs)
foreach(catalog IN LISTS launcher_po)
    get_filename_component(language "${catalog}" NAME_WE)
    set(compiled "${CMAKE_CURRENT_BINARY_DIR}/resources/locale/${language}/LC_MESSAGES/retrorun-launcher.mo")
    add_custom_command(OUTPUT "${compiled}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/resources/locale/${language}/LC_MESSAGES"
        COMMAND "${RETRORUN_MSGFMT}" --check --no-hash -o "${compiled}" "${catalog}"
        DEPENDS "${catalog}" VERBATIM)
    list(APPEND launcher_catalogs "${compiled}")
endforeach()
add_custom_target(launcher-catalogs ALL DEPENDS ${launcher_catalogs})
add_library(launcher-messages STATIC src/i18n/Messages.cpp)
target_include_directories(launcher-messages PUBLIC src)

add_executable(retrorun-launcher
    src/main.cpp
    src/app/Application.cpp
    src/app/ApplicationTools.cpp
    src/platform/StorageTools.cpp
    src/audio/UiSounds.cpp
    src/audio/CreditsMusic.cpp
    src/app/Navigation.cpp
    src/ui/ShellView.cpp
    src/ui/ControlHints.cpp
    src/config/ESSystemsParser.cpp
    src/config/GamelistParser.cpp
    src/config/LauncherSettings.cpp
    src/launch/FirmwareCheck.cpp
    src/launch/GameLauncher.cpp
    src/launch/PosixProcess.cpp
    src/launch/LauncherSession.cpp
    src/launch/SystemActions.cpp
    src/launch/ScrapeJob.cpp
    src/library/RomScanner.cpp
    src/library/GameLibrary.cpp
    src/library/FavoriteStore.cpp
    src/library/FavoriteCollection.cpp
    src/library/RecentGames.cpp
    src/library/RecentCollection.cpp
    src/library/ScreenshotCatalog.cpp
    src/config/RetroRunMedia.cpp
    src/ui/ScreenshotView.cpp
    src/library/LibraryCache.cpp
    src/ui/SystemListView.cpp
    src/ui/GameListView.cpp
    src/ui/OptionsMenu.cpp
    src/ui/StatusBar.cpp
    src/ui/InfoMenu.cpp
    src/ui/LogMenu.cpp
    src/platform/LogReader.cpp
    src/platform/TimeService.cpp
    src/config/RetroRunDiagnostics.cpp
    src/ui/VolumeOverlay.cpp
    src/platform/VolumeFeedback.cpp
    src/platform/DeviceStatus.cpp
    src/platform/BatteryMonitor.cpp
    src/platform/BrightnessService.cpp
    src/platform/DisplaySleep.cpp
    src/platform/DisplayHandoff.cpp
    src/platform/GameFileInfo.cpp
    src/platform/SystemInfo.cpp
)

add_executable(retrorun-launcher-session src/launch/SessionRunner.c)
set_target_properties(retrorun-launcher-session PROPERTIES
    C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
add_dependencies(retrorun-launcher retrorun-launcher-session)
add_dependencies(retrorun-launcher launcher-catalogs)
# Refresh the bundled assets after incremental artwork-only edits as well.
file(GLOB_RECURSE launcher_resources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/*")
set_property(TARGET retrorun-launcher APPEND PROPERTY LINK_DEPENDS "${launcher_resources}")
add_custom_command(TARGET retrorun-launcher POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/themes"
    "$<TARGET_FILE_DIR:retrorun-launcher>/resources/themes"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/credits.txt"
    "$<TARGET_FILE_DIR:retrorun-launcher>/resources/credits.txt")

target_include_directories(retrorun-launcher PRIVATE src)
set(RETRORUN_LAUNCHER_VERSION "${PROJECT_VERSION}-dev" CACHE STRING "Displayed launcher version")
target_compile_definitions(retrorun-launcher PRIVATE RETRORUN_LAUNCHER_VERSION="${RETRORUN_LAUNCHER_VERSION}")

target_link_libraries(retrorun-launcher PRIVATE
    launcher-messages
    ${CMAKE_DL_LIBS}
    SDL2::SDL2
    SDL2_ttf::SDL2_ttf
    SDL2_image::SDL2_image
    pugixml::pugixml
)

add_executable(system-services-probe EXCLUDE_FROM_ALL tools/SystemServicesProbe.cpp src/platform/LogReader.cpp src/platform/TimeService.cpp)
target_include_directories(system-services-probe PRIVATE src)
target_link_libraries(system-services-probe PRIVATE ${CMAKE_DL_LIBS})

add_executable(library-benchmark EXCLUDE_FROM_ALL tools/LibraryBenchmark.cpp
    src/library/GameLibrary.cpp src/library/LibraryCache.cpp
    src/library/RomScanner.cpp src/config/GamelistParser.cpp)
target_include_directories(library-benchmark PRIVATE src)
target_link_libraries(library-benchmark PRIVATE pugixml::pugixml)

option(RETRORUN_BUILD_SCRAPER "Build the on-demand Libretro scraper helper" ON)
if(RETRORUN_BUILD_SCRAPER)
    launcher_dependency(CURL CURL::libcurl libcurl)
    find_package(OpenSSL REQUIRED)
    launcher_dependency(ZLIB ZLIB::ZLIB zlib)
    file(GLOB CHDR_SOURCES CONFIGURE_DEPENDS third_party/libchdr/src/*.c)
    add_library(scraper-chdr STATIC ${CHDR_SOURCES}
        third_party/libchdr/deps/lzma-25.01/src/LzmaDec.c
        third_party/libchdr/deps/zstd-1.5.7/zstddeclib.c)
    target_include_directories(scraper-chdr PUBLIC third_party/libchdr/include)
    target_compile_definitions(scraper-chdr PRIVATE CHDR_SYSTEM_ZLIB _POSIX_C_SOURCE=200809L)
    target_link_libraries(scraper-chdr PUBLIC ZLIB::ZLIB)
    add_library(scraper-core STATIC src/scrape/LibretroScraper.cpp src/scrape/RdbReader.cpp src/scrape/MetadataIndex.cpp src/scrape/DiscIdentity.cpp
        src/library/RomScanner.cpp src/config/GamelistParser.cpp)
    target_include_directories(scraper-core PUBLIC src)
    target_link_libraries(scraper-core PUBLIC scraper-chdr CURL::libcurl OpenSSL::Crypto pugixml::pugixml)
    add_executable(retrorun-scraper src/scrape/ScraperMain.cpp src/config/ESSystemsParser.cpp)
    target_link_libraries(retrorun-scraper PRIVATE scraper-core)
    add_dependencies(retrorun-launcher retrorun-scraper)
endif()

include(CTest)
option(RETRORUN_BUILD_MODULE_AUDIO "Build the optional libxmp-lite module decoder probe" OFF)
if(RETRORUN_BUILD_MODULE_AUDIO)
    # The 4.7.4 upstream CMake config misspells CMAKE_CURRENT_LIST_DIR.
    # Resolve the installed header/library without modifying the dependency.
    find_path(RETRORUN_XMP_INCLUDE_DIR NAMES xmp.h PATH_SUFFIXES libxmp-lite)
    find_library(RETRORUN_XMP_LIBRARY NAMES xmp-lite)
    if(NOT RETRORUN_XMP_INCLUDE_DIR OR NOT RETRORUN_XMP_LIBRARY)
        message(FATAL_ERROR "RETRORUN_BUILD_MODULE_AUDIO requires libxmp-lite (4.7.4 is the tested OS version)")
    endif()
    add_executable(retrorun-module-probe src/audio/ModuleProbe.cpp)
    target_include_directories(retrorun-module-probe PRIVATE "${RETRORUN_XMP_INCLUDE_DIR}")
    target_link_libraries(retrorun-module-probe PRIVATE "${RETRORUN_XMP_LIBRARY}")
    target_include_directories(retrorun-launcher PRIVATE "${RETRORUN_XMP_INCLUDE_DIR}")
    target_compile_definitions(retrorun-launcher PRIVATE RETRORUN_MODULE_AUDIO=1)
    target_link_libraries(retrorun-launcher PRIVATE ${CMAKE_DL_LIBS})
endif()
if(BUILD_TESTING)
    add_executable(screenshot-catalog-tests tests/ScreenshotCatalogTests.cpp src/library/ScreenshotCatalog.cpp src/config/RetroRunMedia.cpp)
    target_include_directories(screenshot-catalog-tests PRIVATE src)
    add_test(NAME screenshot-catalog COMMAND screenshot-catalog-tests)
    add_executable(screenshot-view-tests tests/ScreenshotViewTests.cpp src/ui/ScreenshotView.cpp src/library/ScreenshotCatalog.cpp)
    target_include_directories(screenshot-view-tests PRIVATE src)
    target_link_libraries(screenshot-view-tests PRIVATE launcher-messages SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    add_test(NAME screenshot-view COMMAND screenshot-view-tests)
    add_executable(recent-games-tests tests/RecentGamesTests.cpp src/library/RecentGames.cpp src/library/RecentCollection.cpp src/library/GameLibrary.cpp src/library/LibraryCache.cpp src/library/RomScanner.cpp src/config/GamelistParser.cpp)
    target_include_directories(recent-games-tests PRIVATE src)
    target_link_libraries(recent-games-tests PRIVATE pugixml::pugixml)
    add_test(NAME recent-games COMMAND recent-games-tests)
    add_executable(brightness-tests tests/BrightnessTests.cpp src/platform/BrightnessService.cpp)
    target_include_directories(brightness-tests PRIVATE src)
    add_test(NAME brightness COMMAND brightness-tests)
    add_executable(event-wait-tests tests/EventWaitTests.cpp)
    target_include_directories(event-wait-tests PRIVATE src)
    target_link_libraries(event-wait-tests PRIVATE SDL2::SDL2)
    add_test(NAME event-wait COMMAND event-wait-tests)
    add_executable(firmware-check-tests tests/FirmwareCheckTests.cpp src/launch/FirmwareCheck.cpp)
    target_include_directories(firmware-check-tests PRIVATE src)
    add_test(NAME firmware-check COMMAND firmware-check-tests)
    if(RETRORUN_BUILD_SCRAPER)
        add_executable(metadata-actions-tests tests/MetadataActionsTests.cpp)
        target_link_libraries(metadata-actions-tests PRIVATE scraper-core)
        add_test(NAME metadata-actions COMMAND metadata-actions-tests)
        add_executable(disc-identity-tests tests/DiscIdentityTests.cpp)
        target_link_libraries(disc-identity-tests PRIVATE scraper-core)
        add_test(NAME disc-identity COMMAND disc-identity-tests)
        add_executable(disc-probe EXCLUDE_FROM_ALL tools/DiscProbe.cpp)
        target_link_libraries(disc-probe PRIVATE scraper-core)
    endif()
    add_executable(battery-monitor-tests tests/BatteryMonitorTests.cpp src/platform/BatteryMonitor.cpp src/platform/DeviceStatus.cpp)
    target_include_directories(battery-monitor-tests PRIVATE src)
    add_test(NAME battery-monitor COMMAND battery-monitor-tests)
    if(RETRORUN_BUILD_MODULE_AUDIO)
        add_executable(credits-music-tests tests/CreditsMusicTests.cpp src/audio/CreditsMusic.cpp)
        target_include_directories(credits-music-tests PRIVATE src "${RETRORUN_XMP_INCLUDE_DIR}")
        target_compile_definitions(credits-music-tests PRIVATE RETRORUN_MODULE_AUDIO=1)
        target_link_libraries(credits-music-tests PRIVATE SDL2::SDL2 ${CMAKE_DL_LIBS})
        get_filename_component(_xmp_directory "${RETRORUN_XMP_LIBRARY}" DIRECTORY)
        add_test(NAME credits-music COMMAND credits-music-tests
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/themes/default/music/menu.mod" "${_xmp_directory}")
    endif()
    add_executable(ui-sounds-tests tests/UiSoundsTests.cpp src/audio/UiSounds.cpp)
    target_include_directories(ui-sounds-tests PRIVATE src)
    target_link_libraries(ui-sounds-tests PRIVATE SDL2::SDL2)
    add_test(NAME ui-sounds COMMAND ui-sounds-tests "${CMAKE_CURRENT_SOURCE_DIR}/resources/themes/default/sounds")
    add_executable(haptic-feedback-tests tests/HapticFeedbackTests.cpp)
    target_include_directories(haptic-feedback-tests PRIVATE src)
    target_link_libraries(haptic-feedback-tests PRIVATE SDL2::SDL2)
    add_test(NAME haptic-feedback COMMAND haptic-feedback-tests)
    add_executable(game-list-transition-tests tests/GameListTransitionTests.cpp)
    target_include_directories(game-list-transition-tests PRIVATE src)
    target_link_libraries(game-list-transition-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)
    add_test(NAME game-list-transition COMMAND game-list-transition-tests)
    add_executable(display-sleep-tests tests/DisplaySleepTests.cpp src/platform/DisplaySleep.cpp)
    target_include_directories(display-sleep-tests PRIVATE src)
    add_test(NAME display-sleep COMMAND display-sleep-tests)
    add_executable(favorites-tests tests/FavoritesTests.cpp
        src/library/FavoriteStore.cpp src/library/FavoriteCollection.cpp
        src/library/GameLibrary.cpp src/library/LibraryCache.cpp
        src/library/RomScanner.cpp src/config/GamelistParser.cpp)
    target_include_directories(favorites-tests PRIVATE src)
    target_link_libraries(favorites-tests PRIVATE pugixml::pugixml)
    add_test(NAME favorites COMMAND favorites-tests)
    add_executable(messages-tests tests/MessagesTests.cpp)
    target_link_libraries(messages-tests PRIVATE launcher-messages)
    add_dependencies(messages-tests launcher-catalogs)
    add_test(NAME messages COMMAND messages-tests "${CMAKE_CURRENT_BINARY_DIR}/resources/locale")
    add_executable(volume-feedback-tests tests/VolumeFeedbackTests.cpp src/platform/VolumeFeedback.cpp)
    target_include_directories(volume-feedback-tests PRIVATE src)
    add_test(NAME volume-feedback COMMAND volume-feedback-tests)
    set_tests_properties(volume-feedback PROPERTIES TIMEOUT 10)
    add_executable(volume-overlay-tests tests/VolumeOverlayTests.cpp src/ui/VolumeOverlay.cpp)
    target_include_directories(volume-overlay-tests PRIVATE src)
    target_link_libraries(volume-overlay-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(volume-overlay-tests PRIVATE launcher-messages)
    add_test(NAME volume-overlay COMMAND volume-overlay-tests)
    add_executable(game-library-tests tests/GameLibraryTests.cpp src/library/GameLibrary.cpp src/library/LibraryCache.cpp
        src/library/RomScanner.cpp src/config/GamelistParser.cpp)
    target_include_directories(game-library-tests PRIVATE src)
    target_link_libraries(game-library-tests PRIVATE pugixml::pugixml)
    add_test(NAME game-library COMMAND game-library-tests)
    add_executable(library-cache-tests tests/LibraryCacheTests.cpp src/library/LibraryCache.cpp)
    target_include_directories(library-cache-tests PRIVATE src)
    add_test(NAME library-cache COMMAND library-cache-tests)
    add_executable(storage-tools-tests tests/StorageToolsTests.cpp src/platform/StorageTools.cpp src/platform/GameFileInfo.cpp)
    target_include_directories(storage-tools-tests PRIVATE src)
    add_test(NAME storage-tools COMMAND storage-tools-tests)
    add_executable(navigation-repeat-tests tests/NavigationRepeatTests.cpp)
    target_include_directories(navigation-repeat-tests PRIVATE src)
    add_test(NAME navigation-repeat COMMAND navigation-repeat-tests)
    add_executable(navigation-tests tests/NavigationTests.cpp src/app/Navigation.cpp src/ui/ShellView.cpp src/ui/ControlHints.cpp src/ui/SystemListView.cpp)
    target_include_directories(navigation-tests PRIVATE src)
    target_link_libraries(navigation-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(navigation-tests PRIVATE launcher-messages pugixml::pugixml)
    add_dependencies(navigation-tests launcher-catalogs)
    target_compile_definitions(navigation-tests PRIVATE RETRORUN_TEST_LOCALE_DIR="${CMAKE_CURRENT_BINARY_DIR}/resources/locale")
    add_test(NAME navigation COMMAND navigation-tests)
    add_executable(launcher-settings-tests tests/LauncherSettingsTests.cpp src/config/LauncherSettings.cpp)
    target_include_directories(launcher-settings-tests PRIVATE src)
    target_link_libraries(launcher-settings-tests PRIVATE pugixml::pugixml launcher-messages)
    add_test(NAME launcher-settings COMMAND launcher-settings-tests)
    add_executable(time-service-tests tests/TimeServiceTests.cpp src/platform/TimeService.cpp)
    target_include_directories(time-service-tests PRIVATE src)
    add_test(NAME time-service COMMAND time-service-tests)
    add_executable(log-reader-tests tests/LogReaderTests.cpp src/platform/LogReader.cpp src/config/RetroRunDiagnostics.cpp)
    target_include_directories(log-reader-tests PRIVATE src)
    target_link_libraries(log-reader-tests PRIVATE ${CMAKE_DL_LIBS})
    add_test(NAME log-reader COMMAND log-reader-tests)
    add_executable(log-menu-tests tests/LogMenuTests.cpp src/ui/LogMenu.cpp src/platform/LogReader.cpp src/config/RetroRunDiagnostics.cpp)
    target_include_directories(log-menu-tests PRIVATE src)
    target_link_libraries(log-menu-tests PRIVATE launcher-messages SDL2::SDL2 SDL2_ttf::SDL2_ttf ${CMAKE_DL_LIBS})
    add_test(NAME log-menu COMMAND log-menu-tests)
    add_executable(info-menu-tests tests/InfoMenuTests.cpp src/ui/InfoMenu.cpp src/platform/GameFileInfo.cpp src/platform/SystemInfo.cpp src/platform/DeviceStatus.cpp)
    target_include_directories(info-menu-tests PRIVATE src)
    target_link_libraries(info-menu-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(info-menu-tests PRIVATE launcher-messages)
    add_test(NAME info-menu COMMAND info-menu-tests)
    add_executable(console-artwork-tests tests/ConsoleArtworkTests.cpp)
    target_include_directories(console-artwork-tests PRIVATE src)
    target_link_libraries(console-artwork-tests PRIVATE SDL2::SDL2 SDL2_image::SDL2_image pugixml::pugixml)
    add_test(NAME console-artwork COMMAND console-artwork-tests)
    add_executable(system-list-view-tests tests/SystemListViewTests.cpp src/ui/SystemListView.cpp src/ui/ShellView.cpp src/ui/ControlHints.cpp)
    target_include_directories(system-list-view-tests PRIVATE src)
    target_link_libraries(system-list-view-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(system-list-view-tests PRIVATE launcher-messages pugixml::pugixml)
    add_test(NAME system-list-view COMMAND system-list-view-tests)
    add_executable(status-bar-tests tests/StatusBarTests.cpp src/ui/StatusBar.cpp src/platform/DeviceStatus.cpp)
    target_include_directories(status-bar-tests PRIVATE src)
    target_link_libraries(status-bar-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    add_test(NAME status-bar COMMAND status-bar-tests)
    add_executable(scrape-job-tests tests/ScrapeJobTests.cpp src/launch/ScrapeJob.cpp)
    target_include_directories(scrape-job-tests PRIVATE src)
    add_test(NAME scrape-job COMMAND scrape-job-tests)
    if(RETRORUN_BUILD_SCRAPER)
        add_executable(scraper-tests tests/ScraperTests.cpp)
        target_link_libraries(scraper-tests PRIVATE scraper-core)
        add_test(NAME scraper COMMAND scraper-tests)
    endif()
    add_executable(game-list-view-tests tests/GameListViewTests.cpp src/ui/GameListView.cpp)
    target_include_directories(game-list-view-tests PRIVATE src)
    target_link_libraries(game-list-view-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(game-list-view-tests PRIVATE launcher-messages)
    add_test(NAME game-list-view COMMAND game-list-view-tests)
    add_executable(options-menu-tests tests/OptionsMenuTests.cpp
        src/ui/OptionsMenu.cpp src/launch/LauncherSession.cpp)
    target_include_directories(options-menu-tests PRIVATE src)
    target_link_libraries(options-menu-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)
    target_link_libraries(options-menu-tests PRIVATE launcher-messages)
    add_test(NAME options-menu COMMAND options-menu-tests)
    add_executable(launcher-selection-tests tests/LauncherSelectionTests.cpp
        src/launch/LauncherSession.cpp)
    target_include_directories(launcher-selection-tests PRIVATE src)
    add_test(NAME launcher-selection COMMAND launcher-selection-tests)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND RETRORUN_BUILD_MODULE_AUDIO)
            add_library(application-event-probe SHARED tests/ApplicationEventProbe.cpp)
            target_link_libraries(application-event-probe PRIVATE SDL2::SDL2 ${CMAKE_DL_LIBS})
            add_test(NAME application-audio-focus COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationAudioTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe> "${_xmp_directory}")
        endif()
        if(TARGET retrorun-module-probe)
            add_test(NAME module-probe COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ModuleProbeTests.py"
                $<TARGET_FILE:retrorun-module-probe>)
        endif()
        add_test(NAME benchmark-accounting COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/BenchmarkLauncherTests.py")
        add_test(NAME launcher-session COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/SessionRunnerTests.py"
            $<TARGET_FILE:retrorun-launcher-session>)
    endif()
    add_executable(game-launcher-tests
        tests/GameLauncherTests.cpp
        src/launch/GameLauncher.cpp
        src/launch/PosixProcess.cpp
        src/config/ESSystemsParser.cpp
    )
    target_include_directories(game-launcher-tests PRIVATE src)
    target_link_libraries(game-launcher-tests PRIVATE pugixml::pugixml)
    add_test(NAME game-launcher COMMAND game-launcher-tests)
    add_executable(real-retrorun-smoke EXCLUDE_FROM_ALL
        tests/RealRetroRunSmoke.cpp
        src/launch/GameLauncher.cpp
        src/launch/PosixProcess.cpp
        src/config/ESSystemsParser.cpp
    )
    target_include_directories(real-retrorun-smoke PRIVATE src)
    target_link_libraries(real-retrorun-smoke PRIVATE pugixml::pugixml)
endif()
