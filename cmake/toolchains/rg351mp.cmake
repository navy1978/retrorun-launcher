# Use an existing AmberELEC RG351MP target SDK without modifying its sysroot.
# Pass -DRETRORUN_SDK=/absolute/path/to/toolchain when configuring.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(RETRORUN_SDK "$ENV{RETRORUN_SDK}" CACHE PATH "AmberELEC RG351MP toolchain directory")
set(RETRORUN_DEPENDENCY_PREFIX "$ENV{RETRORUN_DEPENDENCY_PREFIX}" CACHE PATH
    "Optional separately installed target dependencies")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES RETRORUN_SDK RETRORUN_DEPENDENCY_PREFIX)

set(_triple aarch64-libreelec-linux-gnueabi)
if(NOT EXISTS "${RETRORUN_SDK}/bin/${_triple}-g++")
    message(FATAL_ERROR "Set RETRORUN_SDK to an AmberELEC target toolchain containing bin/${_triple}-g++")
endif()
set(CMAKE_C_COMPILER "${RETRORUN_SDK}/bin/${_triple}-gcc")
set(CMAKE_CXX_COMPILER "${RETRORUN_SDK}/bin/${_triple}-g++")
set(CMAKE_SYSROOT "${RETRORUN_SDK}/${_triple}/sysroot")
set(CMAKE_FIND_ROOT_PATH "${CMAKE_SYSROOT}")
if(RETRORUN_DEPENDENCY_PREFIX)
    list(PREPEND CMAKE_FIND_ROOT_PATH "${RETRORUN_DEPENDENCY_PREFIX}")
    list(PREPEND CMAKE_PREFIX_PATH "${RETRORUN_DEPENDENCY_PREFIX}")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a35")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a35")
set(CMAKE_EXE_LINKER_FLAGS_INIT
    "-Wl,-rpath-link,${CMAKE_SYSROOT}/usr/lib -Wl,-rpath-link,${CMAKE_SYSROOT}/lib")
set(CMAKE_SKIP_RPATH TRUE CACHE BOOL "Do not embed build-machine library paths")

# Keep pkg-config from falling back to Ubuntu host libraries.
set(ENV{PKG_CONFIG_PATH} "")
set(ENV{PKG_CONFIG_LIBDIR} "${CMAKE_SYSROOT}/usr/lib/pkgconfig:${CMAKE_SYSROOT}/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CMAKE_SYSROOT}")
