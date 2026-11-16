cmake_minimum_required(VERSION 3.16)
# Independently buildable, SDL-free backend. Do not add UI sources here.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(retrorun-frontend-backend VERSION 7.0.0 LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    include(../../cmake/Dependencies.cmake)
    launcher_dependency(PugiXML pugixml::pugixml pugixml)
    add_subdirectory(../system-service/media media)
endif()
include(GNUInstallDirs)
add_library(retrorun-frontend-backend SHARED
    ../../src/config/ESSystemsParser.cpp
    ../../src/config/GamelistParser.cpp
    ../../src/config/LauncherSettings.cpp
    ../../src/config/RetroRunMedia.cpp
    ../../src/config/RetroRunDiagnostics.cpp
    ../../src/launch/ServiceJob.cpp
    ../../src/launch/FirmwareCheck.cpp
    ../../src/launch/GameLauncher.cpp
    ../../src/launch/LaunchPreparation.cpp
    ../../src/launch/CoreServiceClient.cpp
    ../../src/launch/PosixProcess.cpp
    ../../src/launch/LauncherSession.cpp
    ../../src/launch/SystemActions.cpp
    ../../src/library/RomScanner.cpp
    ../../src/library/GameLibrary.cpp
    ../../src/library/FavoriteStore.cpp
    ../../src/library/RecentGames.cpp
    ../../src/library/ScreenshotCatalog.cpp
    ../../src/library/LibraryCache.cpp
    ../../src/platform/StorageTools.cpp
    ../../src/platform/LogReader.cpp
    ../../src/platform/TimeService.cpp
    ../../src/platform/PowerSupply.cpp
    ../../src/platform/GameStorages.cpp
    ../../src/platform/DeviceStatus.cpp
    ../../src/platform/GameFileInfo.cpp
    ../../src/platform/SystemInfo.cpp
    ../../src/platform/BrightnessService.cpp
    ../../src/platform/DisplaySleep.cpp
    ../../src/platform/BatteryMonitor.cpp
    ../../src/library/FavoriteCollection.cpp
    ../../src/library/RecentCollection.cpp
)
target_include_directories(retrorun-frontend-backend PUBLIC ../../src ../system-service/media)
find_package(Threads REQUIRED)
target_link_libraries(retrorun-frontend-backend PRIVATE Threads::Threads retrorun-media-model retrorun-media-player pugixml::pugixml ${CMAKE_DL_LIBS})
set_target_properties(retrorun-frontend-backend PROPERTIES VERSION 7.0.0 SOVERSION 7
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
install(TARGETS retrorun-frontend-backend LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT frontend-backend)
install(FILES ../../LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-frontend-backend" RENAME COPYING COMPONENT frontend-backend)
install(FILES ../system-service/rcheevos-auth/LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-frontend-backend" RENAME rcheevos-MIT COMPONENT frontend-backend)
