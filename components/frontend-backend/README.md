# RetroRun frontend backend

Portable C++17 policy/platform component with no SDL dependency. Build with
`cmake -S components/frontend-backend -B build-backend`, then
`cmake --build build-backend`. Installation component: `frontend-backend`.

Requires pugixml; the existing lightweight JSON parser is reused with its MIT
notice. No new third-party library is introduced. The OS ships the shared library
with SONAME 7 (including the media controls and statistics interface). A root development build links it automatically. For separate
packaging use `RETRORUN_USE_SYSTEM_BACKEND=ON` when building the GUI.

Headers under `src/config`, `src/library`, `src/launch`, `src/platform` and media
models remain the C++ interface. Implementation source paths are unchanged for
compatibility with existing worker/test builds, but this target owns their GUI
integration. No source from `src/app`, `src/ui` or SDL is allowed here.

Small persistence/query operations and mpv control remain in-process calls into
this library. This avoids a new daemon, serialization of large cached playlists
and a second input loop. It is not a privilege/security sandbox. Network/download
and administrative jobs continue using existing worker executables.

Deploy this library with a matching launcher. C++ toolchain/ABI compatibility is
required. Change SONAME for incompatible interfaces; do not mix libraries from
arbitrary builds. The library leaves memory when the GUI exits for gameplay.

The media controls and statistics layout requires ABI 7. The GUI must reject ABI 6 and older; deploy the matching shared library together with it.
