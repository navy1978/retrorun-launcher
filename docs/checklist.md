# RetroRun development checklist

Updated 2026-10-23. This is the current plan, not a chronological session log.
Implemented features and remaining hardware checks are listed separately. Earlier
candidate notes are retained in Git history and are superseded by this summary.
No performance target or automated test constitutes physical-device acceptance.

Previous published baseline: Launcher `0336168`, RetroRun OS `630357f6`, RetroRun FE 3.2.4.
The current factory SD image is alpha12; newer reversible candidates are installed
separately. Publishing source/package recipes does not rebuild that image.

## First tranche: current candidate

- [x] Consolidate launcher/OS checklists; remove superseded pending-feature claims.
- [x] Widen shared menus/dialogs with scaled outer margins and native readable
  fonts; keep short titles still and scroll genuine overflow. Firmware buttons
  and long timezone lists respect the footer at smaller resolutions too.
- [x] About -> Info: RAM total/used/available and storage used/total/available
  with themed occupancy bars, explicit read-only status and partition paths.
  Exclude virtual filesystems and duplicate bind mounts. Linux RAM uses
  MemAvailable; storage used excludes free blocks reserved by the filesystem.
- [x] Info views receive structured snapshots and game-file facts. Static device
  fields are cached; dynamic information is gathered on entry and at most every
  five seconds while visible, with no new resident service or render-loop I/O.
- [x] Move resolved launch arguments, explicit slot/new-game handling and firmware
  preflight to the existing autonomous core backend's `prepare` operation.
  Extract session/activity preparation, shared runtime-config discovery and
  storage-root policy from Application into SDL-free backend modules.
- [x] Move Internet connection under Tools -> Settings. B returns to its settings
  row; existing account/audio return selection and modal ownership are preserved.
- [x] Linux 66/66 tests, ARM GUI/core-backend build, native 640x480 previews,
  real device capacity/mixer reads and synthetic ARM state/launch preparation.
  Combined GUI/backend/Italian catalog installed with rollback backups;
  manifests pass and the shared runtime configuration is unchanged.
- [x] Maintainer accepts initial popup readability, Internet, game launches and
  Advanced options. Capacity presentation follow-up is tracked below.
- [x] Maintainer confirms the audio pop is gone; controller hold-B exit was
  already accepted. Earlier physical jack/channel observations are not grounds
  for applying an unverified channel swap or gain compensation.

See [UI/backend boundaries](component-boundaries.md). This is an incremental
boundary improvement, not a claim that all frontend business logic is gone.

## First-tranche maintainer feedback

- [x] Maintainer accepts popup readability, Internet, normal/slot launches and
  Advanced options; confirms the audio pop is gone.
- [x] Add distinct MEMORY/STORAGE section headings and separators in About/Info.
- [x] Shared overflow-only scrollbar for Info/metadata, lists/options/timezones,
  system/menu lists, screenshot lists, log chunks and automatically scrolling
  descriptions/credits. Keep content clear of its gutter; no new data polling.
- [x] Equal compact confirmation buttons based on the widest translated label
  plus common padding, including custom Configure/Start actions; Cancel default.
- [x] Correct the Quick Menu restart outline to a recognizable circular arrow.
- [x] Full Linux67/67 plus final11 affected GUI checks, ARM build, 640x480
  memory/storage, restart-icon and English/Italian confirmation previews pass.
  GUI/catalog installed with rollback backups and verified unchanged runtime config.
- [x] Maintainer accepted the visual follow-up and requested publication.

## Next tranche: complete image and clean-SD regression

- [ ] Build a fresh complete image containing the accepted GUI, all separate
  backends and runtime 3.2.4; verify source provenance, dependencies and checksums.
- [ ] Preserve games/saves/configuration; identify the actual expendable SD before flashing.
- [ ] Test first boot, progress/version/device match, partition creation and
  recovery after interruption. Recheck old stalls, overlapping boot text/logo
  and unwanted folders. Do not carry developer service overrides into the test.
- [ ] Verify desktop GAMES access separately on macOS, Windows and Linux.
- [ ] Verify Wi-Fi, SSH/SFTP, account/credential handling and persisted settings.
- [ ] Exercise cartridge/disc/subfolder discovery, NES/SNES ZIPs, missing BIOS,
  per-system/per-game core/settings precedence, inherit/reset and reboot persistence.
- [ ] Exercise single/system scrape, missing/overwrite policy, artwork and metadata
  clearing while preserving favorites/statistics/saves.
- [ ] Exercise state chooser/previews/new game, game exit and originating section,
  volume, notifications, standby/wake, repeated restart/shutdown and real captures.
- [ ] Confirm naturally occurring 20/10/5% battery warnings and optional rumble.

Image-specific work: RetroRun OS repository, `docs/retrorun-os/checklist.md`.

## Performance and reliability

- [ ] Measure cold power-on to usable UI/first presented frame, first scan,
  cached data loading, actual launch and return. Keep these timings distinct.
- [ ] Complete CPU/RSS/PSS/FPS matrix: short/scrolling/large libraries, Favorites,
  illustrations, Flat/Case, animations ON/OFF, Credits audio and standby.
- [ ] Measure energy/autonomy separately; idle CPU is not a battery-life result.
- [ ] Compare AmberELEC only with matched hardware, SD, content and configuration.
- [ ] Optimize from measurements toward experimental targets: approximately
  8 s boot, <100 ms cached lists, <50 MB launcher RAM and stable 60 FPS.
- [ ] Review optional log redaction and avoid exposing account secrets in diagnostics.

## Remaining product work

- [ ] Compare native read-only File Manager with on-demand 351Files on RG351MP:
  controls, operations, startup/return, RAM/CPU and dependency/image size.
  Choose the default before adding copy/move/rename/delete/create/multi-select.
- [ ] Date & Time: automatic network-time and manual clock backend controls.
  IANA timezone and date/12-24-hour presentation already exist.
- [ ] Controller/hotkey configuration beyond existing diagnostics.
- [ ] Integrate Saturn using a verified Yaba Sanshiro libretro build; then verify
  core, formats, firmware, folders, scan/scrape, actual launch/return and performance.
  The inherited standalone emulator recipe is not libretro support.
- [ ] Audit further tested RetroRun families: N64, PSP, Naomi, Atomiswave, Jaguar,
  DOS and Virtual Boy. Provision only verified target-compatible profiles.
- [ ] Verify archive handling separately for other core families and large ZIPs.
- [ ] Core downloads/update manager: writable overrides, version/provenance,
  restore-tested-core and rollback; never overwrite the read-only base cores.
- [ ] Resolve manual settings precedence when Flycast's optional performance
  catalog is enabled; it is disabled in the default image.
- [ ] Finish backend extraction incrementally: remaining settings/storage/library
  persistence and activity staging. Legacy/development fallback launch code is
  SDL-free but still linked into the GUI; do not describe it as autonomous IPC.
- [ ] Native theme layout/configuration, then Art Book Water adapter. Full ES
  compatibility and optional efficient effects/static fallback are later work.
- [ ] More languages and translation coverage for remaining backend diagnostics.
- [ ] Independent latest-session resume: separate automatic/manual state identity,
  compatibility checks and non-destructive migration of the existing Slot1 collision.
  Explicit three-slot selection and previews are already implemented.
- [ ] Activity screenshot association when reliable identity exists; review gallery
  with actual RetroRun captures. Never infer game identity from shared folders alone.
- [ ] RetroAchievements historical games with zero unlocks: current Connect progress
  cannot distinguish those from never-played games. Do not claim complete history.
- [ ] Disc-specific alternative release naming and future scraper source/region/
  artwork preferences. Do not merge records merely because titles resemble each other.
- [ ] Generic explicit Backup & Restore, optional save synchronization and
  separately licensed test content. No proprietary BIOS/ROM download catalog.
- [ ] BIOS import/expected-name/hash validation through the user-data backend.
- [ ] Save & Shutdown / Instant Play after state/core compatibility is reliable.
- [ ] Minimal OS boot/service/kernel optimization from measured bottlenecks.
- [ ] Additional devices with separate images; benchmark legacy/mainline rather
  than assuming either is faster.

## Already implemented: do not re-add as missing work

- Real RetroRun launch/return; low-memory supervisor replaces the GUI in gameplay.
- Systems/Favorites/Activity/Tools; Left/Right tabs, Up/Down lists, L1/R1 paging;
  leaving a tab resets its navigation according to the accepted policy.
- Context menus, favorite stars/toasts, global cached Search and full-height lists.
- English default/Italian catalogs, native-size scrolling text, semantic red focus
  and gold persistent state, ON/OFF distinction, themed Quick Info and action menus.
- Console/menu artwork, icon-only translated Activity/Tools rows, missing-cover
  fallback, Flat/Case, optional None/Slide/Fade/Rotate content transitions.
- Optional UI effects/Credits music/rumble, volume overlay, battery alerts,
  display sleep/wake and brightness persistence, controller/audio/rumble diagnostics.
- Logs with bounded tail/paging, RetroRun log settings and confirmed macOS-file cleanup.
- Shipped 13-system/9-core catalog, initial verified firmware preflight and formats page.
- NES/SNES disk-backed ZIP launch, payload-based scrape and conservative identity merging.
- Cartridge plus Dreamcast/PlayStation/Mega CD scraping, artwork aliases and accurate counts.
- Autonomous scraper/core/library/platform packages, single theme-asset source,
  per-system/per-game core and runtime/core-option inheritance with confirmed reset.
- Recent games and measured session duration, lazy screenshot gallery, explicit
  saved-slot chooser and optional runtime previews; Start new game shows no preview.
- RetroAchievements username/password-to-token login, Encore preference, cached
  account progress and trophy badges/title/description, missing/expired-account redirect.
