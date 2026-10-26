add_library(retrorun-media-model OBJECT MediaCatalog.cpp Epg.cpp)
target_include_directories(retrorun-media-model PUBLIC .)
target_link_libraries(retrorun-media-model PUBLIC pugixml::pugixml)
add_library(retrorun-media-player OBJECT MediaPlayer.cpp MediaOverlay.cpp MpvEvent.cpp AdaptiveBuffer.cpp)
target_include_directories(retrorun-media-player PUBLIC .)

add_library(retrorun-media-json STATIC ../rcheevos-auth/src/rapi/rc_api_common.c ../rcheevos-auth/src/rc_util.c ../rcheevos-auth/src/rc_compat.c)
target_compile_definitions(retrorun-media-json PRIVATE RC_NO_THREADS=1)
target_include_directories(retrorun-media-json PUBLIC ../rcheevos-auth/include ../rcheevos-auth/src/rapi PRIVATE ../rcheevos-auth/src)
target_link_libraries(retrorun-media-player PRIVATE retrorun-media-json)

include(GNUInstallDirs)
install(FILES ../rcheevos-auth/LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-launcher" RENAME rcheevos-MIT COMPONENT launcher)

# These portable modules are also linked into the independently packaged backend.
set_target_properties(retrorun-media-model retrorun-media-player retrorun-media-json PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Import parsing is worker-only; the frontend backend consumes cached catalogs.
add_library(retrorun-m3u-parser STATIC EXCLUDE_FROM_ALL M3UParser.cpp)
target_include_directories(retrorun-m3u-parser PUBLIC .)
