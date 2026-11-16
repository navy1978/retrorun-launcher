# Frontend and backend contract — 1.0.0-rc.1

The SDL executable is presentation/input code. Business and platform policy is
built by separately owned CMake targets. Backend source may share the repository;
it is not compiled into the GUI target.

## Ownership

| Component | Responsibility | Execution |
| --- | --- | --- |
| retrorun-launcher | SDL/display lifecycle, controller mappings, navigation, dialogs, themes/text/artwork, scheduling and presenting results | GUI process |
| libretrorun-frontend-backend.so.7 | System/metadata readers, bounded library/cache, favorites/settings persistence, history snapshots, launch coordination, legacy launch compatibility, platform queries, storage rules, mpv lifecycle/IPC/adaptive buffering | Independent SDL-free shared backend in GUI process |
| retrorun-library-service | Search/indexing, profile upgrades, history stage/completion | On-demand process |
| retrorun-core-manager | Core/profile resolution, state compatibility/migration, firmware/launch preparation | On-demand process |
| retrorun-system-service | Network/admin operations, accounts, files/archives, backup, scripts, media import, manual/Archive downloads, XMLTV matching and guide-cache writes | On-demand process |
| retrorun-scraper | Identification/provider lookup, download and metadata merge/persistence | On-demand process |
| retrorun-launcher-session | Game exec, commit history only after successful exec, measured session completion, restart UI | libc supervisor replaces GUI |

The shared backend has a standalone CMake entrypoint and installation component.
It depends on pugixml and libc/C++ facilities, not SDL, fonts, themes, curl or a
resident service. The original portable source/header paths remain stable to
avoid unrelated include churn; their build ownership is the backend target.

## Why not a process for every operation?

Read-only snapshots, small local settings transactions and display-adjacent
player control do not need a new daemon or polling protocol. SDL still owns DRM
handoff and logical input. The player backend owns mpv spawning/IPC/cleanup and
buffer policy. This is a library boundary, **not process isolation**. Heavy jobs
remain asynchronous worker processes. The backend is unloaded when the GUI exits
for gameplay, preserving the existing low-memory design.

## History transaction

Launch preparation asks the library worker to stage activity. The UI never
publishes the pending file. The existing supervisor commits only after successful
game exec, then asks the library worker to complete duration/outcome. Optional
history failures do not prevent a valid game launch. The development no-supervisor
path uses the worker's record-finish operation; no UI filesystem rename remains.

## Persistence and compatibility

Settings and favorites keep their XML schemas and atomic save behavior in the
backend. UI candidates are applied only after save succeeds. Existing metadata,
ROM paths, controller behavior and core policy are unchanged. Legacy trusted ES
command preparation remains supported, but lives in the backend, not GUI source.

EPG provider routing, XMLTV parsing/matching and cache writes remain exclusively
in the system worker. Exact prepared bindings are read by the portable backend;
no fuzzy association runs in SDL. Media playlist imports/downloads are workers;
views consume cached catalogs. UI scheduling is not network/business policy.

## Build/package contract

- Standalone: `cmake -S components/frontend-backend -B build-backend`, then build.
- Development root build builds the shared backend alongside the GUI.
- OS builds use `RETRORUN_USE_SYSTEM_BACKEND=ON` and the separately packaged library.
- Deploy launcher and matching SONAME library together. C++ ABI/toolchain must
  match; increase SONAME when the public ABI is incompatible.
- Keep backend and worker source exports pinned and license files installed.
- Boundary tests reject backend implementation sources in the GUI and inspect
  its symbols and backend dependencies on Linux.

This extraction does not claim a clean-room operating system, a fully isolated
sandbox, or a completed fresh RC image. Full image/SD acceptance follows this
component-level test cycle.
