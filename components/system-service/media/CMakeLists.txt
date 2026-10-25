add_library(retrorun-media-model STATIC M3UParser.cpp MediaCatalog.cpp Epg.cpp)
target_include_directories(retrorun-media-model PUBLIC .)
target_link_libraries(retrorun-media-model PUBLIC pugixml::pugixml)
add_library(retrorun-media-player STATIC MediaPlayer.cpp MediaOverlay.cpp MpvEvent.cpp AdaptiveBuffer.cpp)
target_include_directories(retrorun-media-player PUBLIC .)

add_library(retrorun-media-json STATIC ../rcheevos-auth/src/rapi/rc_api_common.c ../rcheevos-auth/src/rc_util.c ../rcheevos-auth/src/rc_compat.c)
target_compile_definitions(retrorun-media-json PRIVATE RC_NO_THREADS=1)
target_include_directories(retrorun-media-json PUBLIC ../rcheevos-auth/include ../rcheevos-auth/src/rapi PRIVATE ../rcheevos-auth/src)
target_link_libraries(retrorun-media-player PRIVATE retrorun-media-json)

include(GNUInstallDirs)
install(FILES ../rcheevos-auth/LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/retrorun-launcher" RENAME rcheevos-MIT COMPONENT launcher)
