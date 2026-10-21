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

## Current audit (2026-10-20)

This boundary is partially implemented, not complete:

- `retrorun-scraper` is already a separate on-demand executable, with no SDL UI.
  Its `scraper-core` performs hashing/disc identification, provider matching,
  downloads and metadata persistence. `ScrapeJob` starts/cancels the process,
  reads bounded progress/results and handles its lifetime; Application supplies
  selected system/game and the confirmed operation. The GUI does not link
  scraper-core. The sources still share this repository. A new standalone CMake entrypoint and
  separate OS package now isolate its build/install; no SDL or catalogs are
  required by the backend. GUI-only builds disable this optional component.
- GameLauncher/FirmwareCheck, library/cache/favorites and platform services are
  separated into files with useful test coverage, but several are still linked
  into the GUI executable. Separate files alone do not satisfy an autonomous
  backend boundary.
- Application still combines UI coordination with preparation of settings saves,
  launch/activity transactions and storage-root discovery. Some coordination
  belongs here, but backend policy/preparation must be extracted incrementally.
- InfoMenu directly requests system snapshots and game filesystem facts. Native
  /proc and file-size traversal live in platform modules, but the view should
  receive structured snapshots rather than choose/invoke those providers itself.
- The generic theme assets belong to the launcher/theme source. The OS package
  installs them from its pinned launcher source archive; no mirrored OS-owned
  default-theme tree is needed.

Do not describe the current launcher as completely free of business logic.

## Incremental implementation order

1. Keep one source of truth for theme assets and test the real package install.
2. Scraper now has a standalone build/install and separate OS recipe, preserving
   its actual CLI/progress/cancel contract. Validate target packaging and physical
   operations before accepting the candidate; other backend extractions remain.
3. Supply views with structured backend data (first InfoMenu), keeping text,
   icons and layout in the UI. Retain cached/open-only sampling.
4. Extract launch preparation and related activity persistence as a tested backend
   operation; preserve session ownership, BIOS confirmation, fallback core rules
   and the existing low-memory handoff.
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
