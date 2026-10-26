# UI and backend boundaries

The product direction is a presentation frontend that invokes autonomous backend
components installed by RetroRun OS. The OS packages/integrates components; it
must not become the only place their portable rules can run. Development on
macOS can invoke the same backend tools or use an explicit development backend.

The launcher owns SDL lifecycle, input/navigation, focus, dialogs, presentation,
artwork/text caches and display of operation progress/errors. ROM identification,
provider matching, metadata merge/write rules, core resolution, firmware checks,
process execution and OS administration belong to backend components. Screen
coordinates, labels, texture handles and modal navigation do not belong there.

## Current audit (2026-10-23)

This boundary is partially implemented, not complete:

- `retrorun-scraper` is already a separate on-demand executable, with no SDL UI.
  Its `scraper-core` performs hashing/disc identification, provider matching,
  downloads and metadata persistence. `ScrapeJob` starts/cancels the process,
  reads bounded progress/results and handles its lifetime; Application supplies
  selected system/game and the confirmed operation. The GUI does not link
  scraper-core. The sources still share this repository. A new standalone CMake entrypoint and
  separate OS package now isolate its build/install; no SDL or catalogs are
  required by the backend. GUI-only builds disable this optional component.
- The core backend now owns `prepare`: effective core/profile, state-choice
  discovery, explicit resume/new-game arguments, save-directory preparation and
  firmware preflight. The bounded IPC reply supplies a validated argument vector,
  working directory and optional firmware warning; SDL only presents the result.
  The matching backend must accompany this GUI candidate. A missing helper with
  no profiles retains the existing SDL-free legacy/development fallback; this
  fallback is still linked into the GUI and is not an autonomous service.
- `LaunchPreparation` coordinates this IPC and the existing supervisor/activity
  transaction without SDL. Activity staging remains an in-process backend module;
  completion/search already use the separate library executable. Remaining
  settings/library persistence must still be extracted incrementally.
- Shared account/log configuration-path policy and storage-root normalization
  live in reusable SDL-free modules, rather than Application menu handlers.
- InfoMenu consumes structured system/capacity snapshots and game-file facts.
  Application schedules the portable information service only on opening and at
  five-second intervals while visible. Device/version fields are cached. The
  view performs no /proc, /sys, mount or game-file-size queries. Cheap read-only
  information remains an in-process backend abstraction, without a new daemon.
- The generic theme assets belong to the launcher/theme source. The OS package
  installs them from its pinned launcher source archive; no mirrored OS-owned
  default-theme tree is needed.

Do not describe the current launcher as completely free of business logic.

## Incremental implementation order

1. Keep one source of truth for theme assets and test the real package install.
2. Scraper now has a standalone build/install and separate OS recipe, preserving
   its actual CLI/progress/cancel contract. Validate target packaging and physical
   operations before accepting the candidate; other backend extractions remain.
3. InfoMenu now receives structured backend data. Preserve this boundary in
   subsequent views, keeping text/icons/layout in SDL and open-only sampling.
4. Launch preparation now delegates to the core backend. Next extract remaining
   activity staging/persistence while preserving supervisor ownership, BIOS
   confirmation and the existing low-memory handoff.
5. Move remaining settings/storage operations behind explicit backend operations,
   one feature at a time. Cover existing failure/cancellation behavior before
   removing the old path.

An autonomous component need not be a resident daemon or network service.
The scraper should start only for an explicit job and release resources when it
ends. Avoid an always-running broker, new polling loops or generic RPC framework.
Use direct structured data for cheap read-only in-process services and the
existing argument-vector/process protocol for operations that already have a
separate executable. Further process boundaries must be justified by ownership,
isolation and measured cost, not by moving every trivial calculation to IPC.

Whether backend source ultimately lives in this repository or another package
repository is a packaging/ownership decision. It is distinct from keeping its
business rules out of SDL views and out of the frontend executable.

## Media / EPG extraction (2026-10-26)

Country presets and playlist-declared XMLTV URLs are resolved and persisted by
`retrorun-system-service`. `EpgBackend.cpp` now owns channel matching, XMLTV time
parsing and atomic guide-cache writes. These symbols are no longer linked into
the GUI. The backend prepares exact channel bindings in cache v2 and upgrades
legacy caches offline; the frontend consumes the prepared snapshot.

Still to extract in later bounded steps: activity staging/persistence in launch
coordination, remaining settings persistence, and the legacy launch fallback.
Media process supervision/buffering remains an SDL-free in-process player
adapter; the SDL input loop owns display handoff. Moving that across a process
boundary requires preserving DRM ownership and avoiding new polling or latency.
Do not describe the entire launcher as free of business logic yet.
