# RetroRun development checklist

Updated 2026-10-23. This is the current plan, not a chronological session log.
Implemented features and remaining hardware checks are listed separately. Earlier
candidate notes are retained in Git history and are superseded by this summary.
No performance target or automated test constitutes physical-device acceptance.

Previous published baseline: Launcher `e71715f`, RetroRun OS `9a69e449`, RetroRun FE 3.2.4.
The current test SD is alpha14. Accepted post-flash clock, scraper and SDL fixes
run through reversible service overlays; the published package export includes
these fixes, but the original alpha14 image file predates them.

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

- [x] Build and verify alpha13 with the accepted GUI, separate backends and
  runtime 3.2.4; source provenance, dependencies and checksums pass.
- [x] Preserve games/saves/configuration and identify the actual SD; guarded
  flash/readback, boot provisioning and ejection succeeded.
- [x] Maintainer accepts alpha13 first boot. Device/version, exFAT GAMES creation,
  all13 folders/catalogs, image-owned binaries and absence of failed units or
  developer overrides verified. No Drastic folder.
- [ ] Physical interruption/recovery and detailed boot-display edge cases remain
  separate from the accepted normal first boot.
- [ ] Verify desktop GAMES access separately on macOS, Windows and Linux.
- [x] Wi-Fi connected; SSH and actual SFTP protocol verified on the fresh image.
- [ ] Account/credential setup and preferences persistence after a user reboot.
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

## Tranche 4: next incremental work

- [ ] Native theme XML: reuse semantic colors and the current asset/rendering
  components; preserve the default appearance and portable SDL UI.
- [ ] Theme selection, asset fallback and cache invalidation without ROM rescans.
- [ ] Shared layout/font configuration in small steps, then Art Book Water adapter.
- [ ] Continue Activity/state compatibility and explicit Backup & Restore as
  separate increments; do not combine them into one rewrite.

## Remaining product work

- [x] Tranche3 implementation: full-screen native File Manager, automatic/manual
  time, global/system/game controls and hotkey,21 configured systems/15 audited
  ARM64 cores, bounded/native ZIP handling, explicit core updates/rollback/stable
  fallback, Flycast manual precedence and preserving profile migration.
  See [combined candidate scope and QA](tranche-3.md) for boundaries and evidence.
- [x] Alpha14 image assembled/offline verified and booted on RG351MP; account
  login, File Manager and manual-clock refinements accepted by the maintainer.
- [x] Fix manual-clock Apply request routing, ConnMan automatic/manual policy,
  and OS SDL monotonic timers. Actual ±6h process-local probe passes; no clock
  change should power off or immediately blank the device.
- [x] Dreamcast/Saturn real-disc scraper acceptance: serial formatting and
  region-before-track-size matching; Soulcalibur and Daytona matched with covers.
- [ ] Fold all accepted post-flash overlays into the next complete image and
  verify it before the next clean-SD test. Original alpha14 remains unchanged.
- [ ] Actual game/BIOS/performance validation for newly added systems.
- [ ] Curated public core-update feed; current operations require explicit manifest.
- [ ] Quantitative 351Files comparison; native manager selected by maintainer.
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
- Configured 21-system/15-core catalog, verified firmware preflight and formats page.
- NES/SNES disk-backed ZIP launch, payload-based scrape and conservative identity merging.
- Cartridge plus Dreamcast/PlayStation/Mega CD scraping, artwork aliases and accurate counts.
- Autonomous scraper/core/library/platform packages, single theme-asset source,
  per-system/per-game core and runtime/core-option inheritance with confirmed reset.
- Recent games and measured session duration, lazy screenshot gallery, explicit
  saved-slot chooser and optional runtime previews; Start new game shows no preview.
- RetroAchievements username/password-to-token login, Encore preference, cached
  account progress and trophy badges/title/description, missing/expired-account redirect.
