cmake_minimum_required(VERSION 3.16)

project(retrorun-launcher VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/Dependencies.cmake)
include(cmake/VintageCover.cmake)

launcher_dependency(SDL2 SDL2::SDL2 sdl2)
launcher_dependency(SDL2_ttf SDL2_ttf::SDL2_ttf SDL2_ttf)
launcher_dependency(SDL2_image SDL2_image::SDL2_image SDL2_image)
launcher_dependency(PugiXML pugixml::pugixml pugixml)
option(RETRORUN_USE_SYSTEM_BACKEND "Link the independently installed frontend backend" OFF)
if(RETRORUN_USE_SYSTEM_BACKEND)
    find_library(RETRORUN_FRONTEND_BACKEND_ABI7_LIBRARY NAMES libretrorun-frontend-backend.so.7 libretrorun-frontend-backend.7.dylib)
    if(NOT RETRORUN_FRONTEND_BACKEND_ABI7_LIBRARY)
        message(FATAL_ERROR "Install retrorun-frontend-backend ABI 7 before building the GUI")
    endif()
    add_library(retrorun-frontend-backend SHARED IMPORTED)
    set_target_properties(retrorun-frontend-backend PROPERTIES IMPORTED_LOCATION "${RETRORUN_FRONTEND_BACKEND_ABI7_LIBRARY}")
    target_include_directories(retrorun-frontend-backend INTERFACE src components/system-service/media)
    if(BUILD_TESTING)
        add_subdirectory(components/system-service/media)
    endif()
else()
    add_subdirectory(components/system-service/media)
    add_subdirectory(components/frontend-backend)
endif()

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
    src/app/ApplicationCoreUpdates.cpp
    src/app/ApplicationFreeGames.cpp
    src/app/ApplicationPorts.cpp
    src/app/ApplicationDemoScene.cpp
    src/app/ApplicationTheme.cpp
    src/app/ApplicationManuals.cpp
    src/app/ApplicationStorage.cpp
    src/app/ApplicationScripts.cpp
    src/app/ApplicationArchive.cpp
    src/app/ApplicationMedia.cpp
    src/app/ApplicationMediaEpg.cpp
    src/app/ApplicationEmulatorTests.cpp
    src/app/ApplicationBackup.cpp
    src/app/ApplicationActivityActions.cpp
    src/app/ApplicationFiles.cpp
    src/app/ApplicationArcadeCheck.cpp
    src/app/ApplicationTools.cpp
    src/app/ApplicationAchievements.cpp
    src/app/ApplicationSearch.cpp
    src/app/ApplicationPlatform.cpp
    src/app/ApplicationInformation.cpp
    src/ui/TextEntry.cpp
    src/audio/UiSounds.cpp
    src/audio/BackgroundMusic.cpp
    src/app/Navigation.cpp
    src/ui/ShellView.cpp
    src/ui/ControlHints.cpp
    src/launch/ScrapeJob.cpp
    src/ui/ScreenshotView.cpp
    src/ui/SystemListView.cpp
    src/ui/GameListView.cpp
    src/ui/PowerDiagnostics.cpp
    src/ui/OptionsMenu.cpp
    src/ui/StatusBar.cpp
    src/ui/InfoMenu.cpp
    src/ui/LogMenu.cpp
    src/ui/VolumeOverlay.cpp
    src/platform/VolumeFeedback.cpp
    src/platform/DisplayHandoff.cpp
)

# Explicit deployment check, excluded from ordinary builds and installation.
add_executable(mpv-stats-probe EXCLUDE_FROM_ALL tools/MpvStatsProbe.cpp)
add_executable(launcher-session-probe EXCLUDE_FROM_ALL tools/LauncherSessionProbe.cpp)
target_include_directories(launcher-session-probe PRIVATE src)
target_link_libraries(launcher-session-probe PRIVATE retrorun-frontend-backend)
add_executable(retrorun-launcher-session src/launch/SessionRunner.c)
if(APPLE)
    target_compile_definitions(retrorun-launcher-session PRIVATE _DARWIN_C_SOURCE)
endif()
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
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/demoscene"
    "$<TARGET_FILE_DIR:retrorun-launcher>/resources/demoscene"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/freegames"
    "$<TARGET_FILE_DIR:retrorun-launcher>/resources/freegames"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/testsuite"
    "$<TARGET_FILE_DIR:retrorun-launcher>/resources/testsuite"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/credits.txt"
    "$<TARGET_FILE_DIR:retrorun-launcher>/resources/credits.txt")

target_include_directories(retrorun-launcher PRIVATE src)
set(RETRORUN_LAUNCHER_VERSION "${PROJECT_VERSION}-rc.1" CACHE STRING "Displayed launcher version")
target_compile_definitions(retrorun-launcher PRIVATE RETRORUN_LAUNCHER_VERSION="${RETRORUN_LAUNCHER_VERSION}")

target_link_libraries(retrorun-launcher PRIVATE
    launcher-messages
    vintage-cover
    retrorun-frontend-backend
    ${CMAKE_DL_LIBS}
    SDL2::SDL2
    SDL2_ttf::SDL2_ttf
    SDL2_image::SDL2_image
    pugixml::pugixml
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CROSSCOMPILING)
    add_library(media-ui-probe SHARED EXCLUDE_FROM_ALL tests/ScriptedUiProbe.cpp)
    target_link_libraries(media-ui-probe PRIVATE SDL2::SDL2 ${CMAKE_DL_LIBS})
    add_executable(media-handoff-probe EXCLUDE_FROM_ALL tools/MediaHandoffProbe.cpp)
    target_link_libraries(media-handoff-probe PRIVATE SDL2::SDL2)
endif()

add_executable(system-services-probe EXCLUDE_FROM_ALL tools/SystemServicesProbe.cpp src/platform/LogReader.cpp src/platform/TimeService.cpp)
target_include_directories(system-services-probe PRIVATE src)
target_link_libraries(system-services-probe PRIVATE ${CMAKE_DL_LIBS})

add_executable(library-benchmark EXCLUDE_FROM_ALL tools/LibraryBenchmark.cpp
    src/library/GameLibrary.cpp src/library/LibraryCache.cpp
    src/library/RomScanner.cpp src/config/GamelistParser.cpp)
target_include_directories(library-benchmark PRIVATE src)
target_link_libraries(library-benchmark PRIVATE pugixml::pugixml)
add_executable(retrorun-core-options-probe EXCLUDE_FROM_ALL tools/CoreOptionsProbe.cpp)
target_include_directories(retrorun-core-options-probe PRIVATE components/core-manager/libretro)
target_link_libraries(retrorun-core-options-probe PRIVATE pugixml::pugixml ${CMAKE_DL_LIBS})

include(CTest)
if(BUILD_TESTING)
    add_executable(text-renderer-tests tests/TextRendererTests.cpp)
    target_include_directories(text-renderer-tests PRIVATE src)
    target_link_libraries(text-renderer-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)
    add_test(NAME text-renderer COMMAND text-renderer-tests)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_FOUND)
        add_library(core-options-fixture SHARED tests/CoreOptionsFixture.cpp)
        target_include_directories(core-options-fixture PRIVATE components/core-manager/libretro)
        add_test(NAME core-options-probe COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/CoreOptionsProbeTests.py" "$<TARGET_FILE:retrorun-core-options-probe>" "$<TARGET_FILE:core-options-fixture>")
        add_dependencies(core-options-fixture retrorun-core-options-probe)
    endif()
endif()
if(BUILD_TESTING)
    add_executable(text-entry-tests tests/TextEntryTests.cpp src/ui/TextEntry.cpp)
    target_include_directories(text-entry-tests PRIVATE src)
    target_link_libraries(text-entry-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf launcher-messages)
    add_test(NAME text-entry COMMAND text-entry-tests)
    set_tests_properties(text-entry PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
    add_executable(service-job-tests tests/ServiceJobTests.cpp src/launch/ServiceJob.cpp)
    find_package(Threads REQUIRED)
    target_link_libraries(service-job-tests PRIVATE Threads::Threads)
    target_include_directories(service-job-tests PRIVATE src)
    add_test(NAME service-job COMMAND service-job-tests)
endif()
option(RETRORUN_BUILD_CORE_MANAGER "Build the autonomous core-selection backend" ON)
if(RETRORUN_BUILD_CORE_MANAGER)
    add_subdirectory(components/core-manager)
    add_dependencies(retrorun-launcher retrorun-core-manager)
    if(BUILD_TESTING)
        add_executable(core-service-client-tests tests/CoreServiceClientTests.cpp src/launch/CoreServiceClient.cpp src/launch/GameLauncher.cpp)
        target_include_directories(core-service-client-tests PRIVATE src)
        target_link_libraries(core-service-client-tests PRIVATE pugixml::pugixml)
        add_test(NAME core-service-client COMMAND core-service-client-tests "$<TARGET_FILE:retrorun-core-manager>")
    endif()
endif()
option(RETRORUN_BUILD_LIBRARY_SERVICE "Build the autonomous library/search/activity backend" ON)
if(RETRORUN_BUILD_LIBRARY_SERVICE)
    add_subdirectory(components/library-service)
    add_dependencies(retrorun-launcher retrorun-library-service)
endif()
option(RETRORUN_BUILD_SYSTEM_SERVICE "Build the on-demand OS networking/audio backend" ON)
if(RETRORUN_BUILD_SYSTEM_SERVICE)
    add_subdirectory(components/system-service)
    add_dependencies(retrorun-launcher retrorun-system-service)
endif()
option(RETRORUN_BUILD_SCRAPER "Also build the autonomous scraper backend" ON)
if(RETRORUN_BUILD_SCRAPER)
    add_subdirectory(components/scraper)
endif()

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
    add_executable(device-capabilities-tests tests/DeviceCapabilitiesTests.cpp)
    target_include_directories(device-capabilities-tests PRIVATE src)
    add_test(NAME device-capabilities COMMAND device-capabilities-tests)

    add_executable(game-storages-tests tests/GameStoragesTests.cpp src/platform/GameStorages.cpp src/library/RomScanner.cpp src/config/GamelistParser.cpp src/config/ESSystemsParser.cpp)
    target_include_directories(game-storages-tests PRIVATE src)
    target_link_libraries(game-storages-tests PRIVATE pugixml::pugixml)
    add_test(NAME game-storages COMMAND game-storages-tests)
    add_executable(power-diagnostics-tests tests/PowerDiagnosticsTests.cpp src/platform/PowerSupply.cpp src/platform/BatteryMonitor.cpp src/platform/DeviceStatus.cpp src/ui/PowerDiagnostics.cpp)
    target_include_directories(power-diagnostics-tests PRIVATE src)
    target_link_libraries(power-diagnostics-tests PRIVATE launcher-messages)
    add_test(NAME power-diagnostics COMMAND power-diagnostics-tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/power")
    add_executable(power-diagnostics-view-tests tests/PowerDiagnosticsViewTests.cpp src/ui/PowerDiagnostics.cpp src/ui/OptionsMenu.cpp src/launch/LauncherSession.cpp src/platform/PowerSupply.cpp src/platform/BatteryMonitor.cpp src/platform/DeviceStatus.cpp)
    target_include_directories(power-diagnostics-view-tests PRIVATE src)
    target_link_libraries(power-diagnostics-view-tests PRIVATE launcher-messages SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    add_test(NAME power-diagnostics-view COMMAND power-diagnostics-view-tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/power")
    add_executable(battery-monitor-tests tests/BatteryMonitorTests.cpp src/platform/BatteryMonitor.cpp src/platform/DeviceStatus.cpp src/platform/PowerSupply.cpp)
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
    add_executable(file-image-tests tests/FileImageTests.cpp)
    target_include_directories(file-image-tests PRIVATE src)
    target_link_libraries(file-image-tests PRIVATE SDL2::SDL2 SDL2_image::SDL2_image)
    add_test(NAME file-image COMMAND file-image-tests)
    add_executable(storage-tools-tests tests/StorageToolsTests.cpp src/platform/StorageTools.cpp src/platform/GameFileInfo.cpp)
    target_include_directories(storage-tools-tests PRIVATE src)
    add_test(NAME storage-tools COMMAND storage-tools-tests)
    add_executable(hold-to-exit-tests tests/HoldToExitTests.cpp)
    target_include_directories(hold-to-exit-tests PRIVATE src)
    add_test(NAME hold-to-exit COMMAND hold-to-exit-tests)
    add_executable(diagnostic-tone-tests tests/DiagnosticToneTests.cpp)
    target_include_directories(diagnostic-tone-tests PRIVATE src)
    target_link_libraries(diagnostic-tone-tests PRIVATE SDL2::SDL2)
    add_test(NAME diagnostic-tone COMMAND diagnostic-tone-tests)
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
    add_executable(companion-executable-tests tests/CompanionExecutableTests.cpp)
    target_include_directories(companion-executable-tests PRIVATE src)
    add_test(NAME companion-executable COMMAND companion-executable-tests)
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
    add_executable(scroll-bar-tests tests/ScrollBarTests.cpp)
    target_include_directories(scroll-bar-tests PRIVATE src)
    target_link_libraries(scroll-bar-tests PRIVATE SDL2::SDL2)
    add_test(NAME scroll-bar COMMAND scroll-bar-tests)
    add_executable(system-info-tests tests/SystemInfoTests.cpp src/platform/SystemInfo.cpp src/platform/DeviceStatus.cpp src/platform/PowerSupply.cpp)
    target_include_directories(system-info-tests PRIVATE src)
    add_test(NAME system-info COMMAND system-info-tests)
    add_executable(info-menu-tests tests/InfoMenuTests.cpp src/ui/InfoMenu.cpp src/platform/GameFileInfo.cpp src/platform/SystemInfo.cpp src/platform/DeviceStatus.cpp src/platform/PowerSupply.cpp)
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
    add_executable(status-bar-tests tests/StatusBarTests.cpp src/ui/StatusBar.cpp src/platform/DeviceStatus.cpp src/platform/PowerSupply.cpp)
    target_include_directories(status-bar-tests PRIVATE src)
    target_link_libraries(status-bar-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    add_test(NAME status-bar COMMAND status-bar-tests)
    add_executable(scrape-job-tests tests/ScrapeJobTests.cpp src/launch/ScrapeJob.cpp)
    target_include_directories(scrape-job-tests PRIVATE src)
    add_test(NAME scrape-job COMMAND scrape-job-tests)
    add_executable(ui-animation-tests tests/UiAnimationTests.cpp)
    target_include_directories(ui-animation-tests PRIVATE src)
    target_link_libraries(ui-animation-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image launcher-messages vintage-cover pugixml::pugixml)
    add_test(NAME ui-animations COMMAND ui-animation-tests)
    add_executable(ports-library-tests tests/PortsLibraryTests.cpp)
    target_include_directories(ports-library-tests PRIVATE src)
    target_link_libraries(ports-library-tests PRIVATE retrorun-frontend-backend)
    add_test(NAME ports-library COMMAND ports-library-tests)

    add_executable(game-list-view-tests tests/GameListViewTests.cpp src/ui/GameListView.cpp)
    target_include_directories(game-list-view-tests PRIVATE src)
    target_link_libraries(game-list-view-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(game-list-view-tests PRIVATE launcher-messages vintage-cover)
    add_test(NAME game-list-view COMMAND game-list-view-tests)
    add_executable(theme-raster tools/ThemeRaster.cpp)
    target_link_libraries(theme-raster PRIVATE SDL2::SDL2 SDL2_image::SDL2_image pugixml::pugixml)
    add_executable(artwork-style-preview tools/ArtworkStylePreview.cpp
        src/ui/ShellView.cpp src/ui/SystemListView.cpp src/ui/ControlHints.cpp)
    target_include_directories(artwork-style-preview PRIVATE src)
    target_link_libraries(artwork-style-preview PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image launcher-messages pugixml::pugixml)
    add_executable(artwork-animation-preview tools/ArtworkAnimationPreview.cpp
        src/ui/ShellView.cpp src/ui/SystemListView.cpp src/ui/ControlHints.cpp)
    target_include_directories(artwork-animation-preview PRIVATE src)
    target_link_libraries(artwork-animation-preview PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image launcher-messages pugixml::pugixml)
    add_executable(cover-reflection-tests tests/CoverReflectionTests.cpp)
    target_include_directories(cover-reflection-tests PRIVATE src)
    target_link_libraries(cover-reflection-tests PRIVATE SDL2::SDL2)
    add_test(NAME cover-reflection COMMAND cover-reflection-tests)

    add_executable(artwork-animator-tests tests/ArtworkAnimatorTests.cpp)
    target_include_directories(artwork-animator-tests PRIVATE src)
    target_link_libraries(artwork-animator-tests PRIVATE SDL2::SDL2)
    add_test(NAME artwork-animator COMMAND artwork-animator-tests)

    add_executable(state-identity-tests tests/StateIdentityTests.cpp)
    target_include_directories(state-identity-tests PRIVATE src)
    add_test(NAME state-identity COMMAND state-identity-tests)

    add_executable(native-theme-tests tests/NativeThemeTests.cpp)
    target_include_directories(native-theme-tests PRIVATE src)
    target_link_libraries(native-theme-tests PRIVATE SDL2::SDL2 SDL2_image::SDL2_image pugixml::pugixml)
    add_test(NAME native-theme COMMAND native-theme-tests)
    add_executable(options-menu-tests tests/OptionsMenuTests.cpp
        src/ui/OptionsMenu.cpp src/launch/LauncherSession.cpp)
    target_include_directories(options-menu-tests PRIVATE src)
    target_link_libraries(options-menu-tests PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf SDL2_image::SDL2_image)
    target_link_libraries(options-menu-tests PRIVATE launcher-messages)
    add_test(NAME options-menu COMMAND options-menu-tests)
    add_executable(launcher-selection-tests tests/LauncherSelectionTests.cpp
        src/launch/LauncherSession.cpp)
    target_include_directories(launcher-selection-tests PRIVATE src)
    add_test(NAME launcher-selection COMMAND launcher-selection-tests)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND RETRORUN_BUILD_MODULE_AUDIO)
            add_library(controller-exit-probe SHARED tests/ControllerExitProbe.cpp)
            target_link_libraries(controller-exit-probe PRIVATE SDL2::SDL2 ${CMAKE_DL_LIBS})
            add_test(NAME application-controller-exit COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationControllerExitTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:controller-exit-probe>)
            add_library(scripted-ui-probe SHARED tests/ScriptedUiProbe.cpp)
            target_link_libraries(scripted-ui-probe PRIVATE SDL2::SDL2 ${CMAKE_DL_LIBS})
            add_test(NAME application-wifi-failure COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationWifiFailureTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-extra-unavailable COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationExtraUnavailableTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-settings-preview COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationSettingsPreviewTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_library(storage-io-probe SHARED tests/StorageIoProbe.cpp)
            target_link_libraries(storage-io-probe PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf ${CMAKE_DL_LIBS})
            add_executable(storage-service-fixture tests/StorageServiceFixture.cpp components/system-service/Sd2Service.cpp)
            target_include_directories(storage-service-fixture PRIVATE components/system-service)
            target_link_libraries(storage-service-fixture PRIVATE pugixml::pugixml)
            add_test(NAME application-storage COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationStorageTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:storage-io-probe> $<TARGET_FILE:storage-service-fixture>)
            add_test(NAME application-game-error COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationGameErrorTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-artwork-animation COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationArtworkAnimationTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-archive-image COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationArchiveImageTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-network-diagnostics COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationNetworkDiagnosticsTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-internet-archive COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationArchiveTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            if(TARGET retrorun-system-service)
                add_test(NAME application-media-epg-playback COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationMediaEpgPlaybackTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-media-epg COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationMediaEpgTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-media COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationMediaTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-scripts COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationScriptsTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
            endif()
            add_test(NAME application-audio-settings COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationAudioSettingsTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-native-theme COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationNativeThemeTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-ports COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationPortsTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            add_test(NAME application-responsive-typography COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationResponsiveTypographyTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
            if(TARGET retrorun-system-service)
                add_test(NAME application-manuals COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationManualTests.py" $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME backup-manager COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_SOURCE_DIR}/tests/BackupManagerTests.py" $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-emulator-tests COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationEmulatorTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service> $<TARGET_FILE:retrorun-core-manager> $<TARGET_FILE:retrorun-launcher-session>)
                add_test(NAME application-backup COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationBackupTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-rclone-backup COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationRcloneBackupTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-clock-picker COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationClockPickerTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
                add_test(NAME application-tranche-settings COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationTrancheSettingsTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-archive-extract COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationArchiveExtractTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
                add_test(NAME application-activity-deletion COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationActivityDeletionTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>
                    $<TARGET_FILE:retrorun-system-service> $<TARGET_FILE:retrorun-library-service>)
                add_test(NAME activity-deletion COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ActivityDeletionTests.py"
                    $<TARGET_FILE:retrorun-system-service> $<TARGET_FILE:retrorun-library-service>)
                add_test(NAME application-file-manager COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationFileManagerTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-system-service>)
            endif()
            add_library(application-event-probe SHARED tests/ApplicationEventProbe.cpp)
            add_test(NAME application-network-settings COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationNetworkSettingsTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
            add_test(NAME application-navigation COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationNavigationTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
            if(TARGET retrorun-library-service)
                add_test(NAME application-search COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationSearchTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
            endif()
            if(TARGET retrorun-system-service)
                add_test(NAME application-achievement-setup COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationAchievementSetupTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
                add_test(NAME application-achievements COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationAchievementsTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
                add_test(NAME application-account COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationAccountTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
            endif()
            if(TARGET retrorun-core-manager)
                add_test(NAME system-artwork-coverage COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/SystemArtworkCoverageTests.py" "${CMAKE_CURRENT_SOURCE_DIR}")
                if(TARGET retrorun-system-service AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
                    add_library(free-games-tls-probe SHARED tests/FreeGamesTlsProbe.cpp)
                    target_link_libraries(free-games-tls-probe PRIVATE retrorun-https-stream ${CMAKE_DL_LIBS})
                    if(TARGET retrorun-library-service)
                        add_test(NAME application-demoscene COMMAND "${Python3_EXECUTABLE}"
                            "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationDemoSceneTests.py"
                            $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:retrorun-library-service> $<TARGET_FILE:scripted-ui-probe>)
                        set_tests_properties(application-demoscene PROPERTIES RUN_SERIAL TRUE)
                        add_test(NAME application-demoscene-catalog COMMAND "${Python3_EXECUTABLE}"
                            "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationDemoSceneCatalogTests.py"
                            $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:retrorun-library-service> $<TARGET_FILE:retrorun-system-service>
                            $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:free-games-tls-probe>)
                        set_tests_properties(application-demoscene-catalog PROPERTIES RUN_SERIAL TRUE)
                        add_test(NAME application-demoscene-storage COMMAND "${Python3_EXECUTABLE}"
                            "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationDemoSceneStorageTests.py"
                            $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:retrorun-library-service> $<TARGET_FILE:retrorun-system-service>
                            $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:storage-io-probe>)
                        set_tests_properties(application-demoscene-storage PROPERTIES RUN_SERIAL TRUE)
                        add_test(NAME application-demoscene-video COMMAND "${Python3_EXECUTABLE}"
                            "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationDemoSceneVideoTests.py"
                            $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:retrorun-library-service> $<TARGET_FILE:retrorun-system-service> $<TARGET_FILE:scripted-ui-probe>)
                        set_tests_properties(application-demoscene-video PROPERTIES RUN_SERIAL TRUE)
                    endif()
                    add_test(NAME application-free-games COMMAND "${Python3_EXECUTABLE}"
                        "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationFreeGamesTests.py"
                        $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:retrorun-system-service>
                        $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:free-games-tls-probe>)
                    set_tests_properties(application-free-games PROPERTIES RUN_SERIAL TRUE)
                endif()
                add_test(NAME application-animations COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationAnimationTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe>)
                add_test(NAME application-core-options COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationCoreOptionsTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-core-manager>)
                add_test(NAME application-input-options COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationInputOptionsTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:scripted-ui-probe> $<TARGET_FILE:retrorun-core-manager>)
                add_test(NAME application-state-picker COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationStatePickerTests.py"
                    $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
            endif()
            target_link_libraries(application-event-probe PRIVATE SDL2::SDL2 ${CMAKE_DL_LIBS})
            add_test(NAME application-tab-transitions COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationTabTransitionTests.py"
                $<TARGET_FILE:retrorun-launcher> $<TARGET_FILE:application-event-probe>)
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
        if(TARGET retrorun-system-service AND TARGET retrorun-core-manager)
            add_test(NAME emulator-test-service COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/EmulatorTestServiceTests.py"
                $<TARGET_FILE:retrorun-system-service> $<TARGET_FILE:retrorun-core-manager>)
        endif()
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

if(BUILD_TESTING AND Python3_FOUND)
    add_test(NAME frontend-backend-abi COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/FrontendBackendAbiTests.py"
        "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_COMMAND}")
    add_test(NAME frontend-boundaries COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/FrontendBoundaryTests.py"
        "${CMAKE_CURRENT_SOURCE_DIR}" "$<TARGET_FILE:retrorun-launcher>" "$<TARGET_FILE:retrorun-frontend-backend>")
endif()

if(BUILD_TESTING)
    add_executable(vintage-cover-tests tests/VintageCoverTests.cpp src/ui/GameListView.cpp src/config/GamelistParser.cpp)
    target_include_directories(vintage-cover-tests PRIVATE src)
    target_link_libraries(vintage-cover-tests PRIVATE vintage-cover launcher-messages pugixml::pugixml SDL2_ttf::SDL2_ttf)
    add_test(NAME vintage-cover COMMAND vintage-cover-tests "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/vintage-cover-qa")
endif()
if(BUILD_TESTING AND Python3_FOUND AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME vintage-cover-processes COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/VintageCoverProcesses.py"
        "$<TARGET_FILE:vintage-cover-tests>" "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
add_executable(vintage-cover-benchmark EXCLUDE_FROM_ALL tools/VintageCoverBenchmark.cpp src/ui/GameListView.cpp)
target_include_directories(vintage-cover-benchmark PRIVATE src)
target_link_libraries(vintage-cover-benchmark PRIVATE vintage-cover launcher-messages SDL2_ttf::SDL2_ttf)

option(RETRORUN_BUILD_ARCADE_CHECK "Build the on-demand DAT dependency checker" ON)
if(RETRORUN_BUILD_ARCADE_CHECK)
    add_subdirectory(components/arcade-check)
    add_dependencies(retrorun-launcher retrorun-arcade-check)
endif()
if(BUILD_TESTING AND Python3_FOUND AND TARGET scripted-ui-probe AND TARGET retrorun-core-manager AND UNIX AND NOT APPLE)
    add_test(NAME application-arcade-check COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ApplicationArcadeCheckTests.py"
        "$<TARGET_FILE:retrorun-launcher>" "$<TARGET_FILE:scripted-ui-probe>" "$<TARGET_FILE:retrorun-core-manager>")
endif()
