# Building RetroRun Launcher

RetroRun OS is derived from [AmberELEC](https://github.com/AmberELEC/AmberELEC).
This repository builds the launcher and its backend/workers; it does not build
an OS image. Use the OS repository's `docs/manual-build.md` for image builds.

## Native development build

Use CMake 3.16 or newer, a C++17 compiler, pkg-config and gettext (`msgfmt`).
Install development headers/libraries for SDL2, SDL2_image, SDL2_ttf, pugixml,
FreeType, curl, OpenSSL, zlib and Expat. Full Linux worker builds also need
D-Bus, ALSA and libarchive. The system-service target requires **libarchive
3.8.9 or newer**; distribution packages may be older. CMake's dependency checks
are authoritative. Keep build dependencies separate from target SDK libraries.

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/native --parallel 4
cmake -E chdir build/native ctest --output-on-failure
```

Platform-dependent tests need their corresponding services/modules and fixtures.
A host GUI development build can omit workers with:

```sh
cmake -S . -B build/gui -DCMAKE_BUILD_TYPE=Release \
  -DRETRORUN_BUILD_SYSTEM_SERVICE=OFF \
  -DRETRORUN_BUILD_ARCADE_CHECK=OFF \
  -DRETRORUN_BUILD_SCRAPER=OFF \
  -DRETRORUN_BUILD_CORE_MANAGER=OFF \
  -DRETRORUN_BUILD_LIBRARY_SERVICE=OFF
cmake --build build/gui --parallel 4
```

This reduced build does not provide the full installed OS functionality.

## RG351MP cross-compilation

Use a compatible complete RG351MP/AmberELEC-derived SDK with its target sysroot,
headers, libraries and usable compiler wrappers. A standalone cross-compiler is
insufficient. Supply a separate pugixml source checkout:

```sh
./tools/build-rg351mp.sh /path/to/compatible/toolchain /path/to/pugixml build/rg351mp
```

The helper builds target pugixml under the output directory, then the launcher
and enabled components. Output GUI: `build/rg351mp/launcher-build/retrorun-launcher`.
Cross-compiled tests must run on a compatible target, not directly on the host.

## Shared backend and release packaging

A normal root development build links the backend automatically. To build it
separately, with the same target toolchain when cross-compiling:

```sh
cmake -S components/frontend-backend -B build/backend \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/path/to/staging
cmake --build build/backend --parallel 4
cmake --install build/backend --component frontend-backend
```

The current shared backend uses **ABI/SONAME 7**. A GUI built with
`RETRORUN_USE_SYSTEM_BACKEND=ON` must resolve that matching library and headers.
Deploy the GUI and backend together; replacing only one can crash the player.
Use the OS component export and package recipes for an image, preserving source
manifests, archive hashes and matching component pins. Never substitute a host
binary for an ARM package or include credentials in source archives.

A successful component build is separate from full-image validation and physical
RG351MP acceptance. Publication requires the maintainer's explicit approval.

A standalone GUI preview prefers worker executables beside the launcher and
falls back to the installed `/usr/bin` core, library and system workers. It does
not search PATH. Keep GUI/backend paired; test X-TRA catalog listing as well as
basic navigation when staging a preview outside the installed binary directory.
