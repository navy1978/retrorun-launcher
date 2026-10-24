# Optional MuPDF manual renderer

Standalone AGPL-3.0-or-later helper, linked with MuPDF; not linked into the GPL SDL
launcher. Keep the upstream MuPDF license and corresponding source with binaries.
`--info PDF` returns page count. `--render PDF PAGE MAX_EDGE OUTPUT.bmp` writes one
bounded RGB24 bitmap with top-down rows, without PNG encoding. No GUI, JavaScript,
networking or resident process. Caller owns cancellation/resource limits/cache.

Build against an explicitly configured MuPDF static library and its third-party
library. No MuPDF dependency is imposed on ordinary launcher builds.

Tested source: MuPDF 1.28.5, official source archive SHA-256
`98a5c10cda20c3992cdf76ff6b2a1149c32bd79cc796d3f703230b1185b7e934`.
Source: https://mupdf.com/downloads/archive/mupdf-1.28.5-source.tar.gz

Build MuPDF libraries separately using its supported make configuration:
```
make build=release OUT=build/retrorun HAVE_X11=no HAVE_GLUT=no \
  HAVE_CURL=no HAVE_LIBCRYPTO=no HAVE_OBJCOPY=no USE_SYSTEM_LIBS=no \
  USE_SYSTEM_CURL=no mujs=no html=no extract=no xps=no svg=no \
  tofu=yes tofu_cjk=yes XCFLAGS="-DFZ_ENABLE_CBZ=0 -DFZ_ENABLE_IMG=0" libs
cmake -S components/manual-viewer -B build-manual-viewer \
  -DMUPDF_SOURCE=/path/to/mupdf-source \
  -DMUPDF_LIBRARY_DIR=/path/to/mupdf-source/build/retrorun
cmake --build build-manual-viewer
```
For cross compilation pass the SDK CC/CXX/AR/RANLIB to make and its compiler or
toolchain file to CMake. The tested stripped AArch64 helper is about 5.9 MiB.
Install the executable plus upstream COPYING and provide corresponding source,
including bundled third-party notices, under the applicable licenses.
The experimental deployment does not yet add a factory-image package recipe.

The adapter refuses to overwrite an existing destination. The backend supplies
unique staging paths and publishes only validated complete bitmaps. SDL handles
display, zoom, pan and controller input; this helper is not a second UI.
