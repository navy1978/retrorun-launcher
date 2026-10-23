# RetroRun development checklist

Current summary: 2026-10-22, alpha12 factory SD plus isolated Tools/Search/Activity candidate.
Checked items describe implemented behavior, not universal hardware validation.
The first sections are the current plan; dated sections below retain earlier
requests and verification history. A newer implementation entry supersedes an
older candidate note; physical checks remain separate.

OS image, partition and boot details are maintained in the distribution
repository at `docs/retrorun-os/checklist.md`. This file is the launcher/project
entry point.

## Implemented

- [x] Real RetroRun launch/exit, selection and originating Favorites section restored.
- [x] Session supervisor replaces the GUI while playing; cached library return.
- [x] Systems/Favorites/Activity/Tools shell, context menus and favorite stars.
- [x] Quick Info, confirmed restart/shutdown actions, English/Italian localization.
- [x] Theme options, missing artwork, transitions, left-aligned rows and setting values.
- [x] Volume/action notifications, optional UI sounds, Credits music and rumble.
- [x] Configurable display sleep, pre-sleep audio fade and battery 20/10/5 warnings.
- [x] On-demand hash/disc scraper and conservative metadata merging for the shipped 13-system subset.
- [x] Activity recent games, lazy screenshots, Continue Playing through the existing launch/autoload pipeline, and measured new-session durations. Save-state browsing and explicit resume compatibility remain future work.
- [x] Tools log viewer, date/time formatting and IANA timezone, brightness, read-only File Manager and macOS-file cleanup.
- [x] Responsive Flat/Case cover style; supplied console/menu previews and aligned logo lists.
- [x] Red navigation focus independent of gold applied-state checks; compact themed Quick Info/battery bar.

## Next, in order

1. [x] Maintainer verified audio fade/cancel/wake and audio handoff (2026-10-20).
   Remaining: naturally occurring battery threshold toast/rumble checks.
   Automated battery fixtures already pass; physical alerts are a separate check.
2. [ ] Complete the performance matrix: Systems animations ON/OFF, short/scrolling
   game lists, Credits music, standby, large library and real game launch/return.
   Keep CPU/RSS/PSS, first scan, cached loading and end-to-end latency distinct.
   Use matched hardware/settings for any AmberELEC comparison. Investigate the
   measured nonzero CPU use during backlight sleep before considering idle power
   optimization complete.
   Alpha10 follow-up: separate on-device library diagnostics completed for 1,000
   and 10,000 synthetic games (exFAT ROMs/ext4 cache), then fixtures removed.
   Large-cache results straddle the approximate 100 ms data-load target; these
   measurements do not cover rendering, interaction or end-to-end game return.
   Exit/first-present journal accounting is prepared in `tools/benchmark-launcher.py`
   with `--game-returns` and failure/crash/process/boot separation. A real launch/exit
   on the fresh SD is now recorded: four normal exits paired with a restored
   game-list first-present marker. This journal proxy excludes the exit-button
   delay and physical-display latency; the broader performance matrix remains open.
3. [ ] Complete the clean-SD alpha12 regression (reviewed launcher source snapshot
   ffa0d9967b07). Full build/offline verification, guarded SD readback, Wi-Fi/SSH
   boot provisioning and ejection passed. SSH now confirms RG351MPalpha12, first
   boot completed, factory launcher active/running with zero restarts and real
   backend NES44 catalog. Detailed game/network/sleep regression remains pending. Earlier alpha10
   boot/return evidence does not establish alpha12 hardware acceptance.
   Preserve games/saves and identify the actual SD before flashing. Check
   desktop-readable exFAT independently on macOS/Windows/Linux.
4. [x] Add the shipped 13-system/core catalog and initial BIOS preflight warnings.
   Confirm actual core requirements; distinguish optional firmware/HLE and avoid
   proprietary downloads. Expand supported system folders alongside compatible cores.
5. [x] Archive-aware ZIP launching: bounded disk-backed temporary extraction,
   ambiguity/CRC checks, stable save identity and payload-based scraping. Actual
   NES/SNES tests pass; other core families still need individual verification.
6. [x] Implement disc identification/scraping for Dreamcast, PlayStation and Mega CD.
   All 13 shipped systems have synthetic end-to-end coverage; official database
   and thumbnail repositories verified. Physical catalog-wide checks still apply.
7. [x] Prepare per-system/per-game core selection with Stable versus user override
   semantics, through an autonomous service. Advanced options adds sparse common
   RetroRun settings, per-key inheritance and confirmed scope reset. Combined
   Independent GUI/backend packages and all9 core catalogs are included in alpha12.
   Native backend22 cases, OS67 tests, ARM build and extracted-image checks pass;
   physical Advanced-options acceptance remains separate.
   Independent core downloads/rollback follow after this selection layer.
8. [x] Initial Tools: on-demand ConnMan Wi-Fi enable/scan/connect/disconnect and
   remembered networks, ALSA volume and controller/audio/rumble diagnostics.
   The new candidate is installed on RG351MP; read-only real backend queries pass.
   Connection mutation passes on a private D-Bus fixture; physical UI/radio/audio
   acceptance remains pending. Automatic/manual clock controls remain open. Brightness,
   timezone/date display, Logs and read-only File Manager already exist. Compare
   the native browser with on-demand 351Files before adding write operations.
   Reuse proven lightweight backends and keep OS calls out of rendering.
9. [x] Cached cross-system Search (Y), controller/keyboard text entry, X refresh,
   capped results and normal validated game launch. Continue Playing opens the
   last available game using existing autoload behavior. Last Played shows date,
   measured session duration, launch count and recorded total; old unknown
   durations stay unavailable. Save-state previews and deeper runtime integration
   remain separate future work. See `platform-services.md` for boundaries/limits.
10. [ ] Build native theme layout/configuration, then the Art Book Water adapter.
    Full ES compatibility and shader effects remain later work with static fallback.

## Remaining product backlog

- [x] Advanced options in system/game X menus: autonomous backend for core and
  common RetroRun settings; per-key game > system > base inheritance, gold saved
  choice independent of focus, confirmed reset and atomic derived runtime config.
- [ ] Maintainer test of the installed profiles candidate: system value inherited
  by two games, one game override, per-value inherit, full reset, normal game
  launch/return and settings persistence across reboot. Factory alpha10 is unchanged.
- [x] Verify core-option declarations on all nine installed cores. Eight expose
  metadata before content load; expose these under Advanced options → Core options
  with core-bound sparse overrides and catalog freshness validation.
- [x] FCEUmm common options: isolated explicit content-probe mode with original
  mapper-0 fixture, no user games/BIOS/frames. Captured44 declarations on RG351MP,
  validated system/game/inherit/reset through the real service and installed the
  catalog without restarting the launcher. All9 installed cores now covered.
  Game-specific DIP switches remain outside the common catalog.
- [x] Independent OS service/catalog packages integrated into alpha11 with
  exact core/catalog hash validation; full image build/offline checks passed.
  Factory SD first boot and physical Advanced-options regression remain pending.
- [ ] Manual override precedence when Flycast's optional performance catalog is
  enabled remains separate runtime work (disabled in the default OS image).

- [x] Prepare empty-Systems help: default English Wi-Fi/SD instructions, GAMES
  guidance and an example ROM folder from the actual configured system path.
  Linux build, three targeted tests, responsive SDL previews and ARM build pass.
  This candidate is not installed or included in the already-built alpha10 image.

- [ ] Independently updateable core overrides,
  restore-tested-core and version/source tracking (never overwrite base cores).
- [ ] Activity Continue Playing/save states and RetroAchievements presentation;
  runtime handling stays in RetroRun, account configuration in Tools -> Settings.
- [ ] Optional Save & Shutdown / Instant Play with core/state compatibility checks.
- [ ] User-selected remote Backup & Restore, optional save synchronization and
  explicit legal test-content/BIOS-import validation; no proprietary downloads.
- [ ] More translations/catalogs; native theme layout followed by Art Book Water
  compatibility and optional efficient effects/static fallback.
- [ ] Additional hardware only after the RG351MP baseline is reliable and measured.

## Clean-SD regression after BIOS/scraper acceptance

- [x] Build and offline-verify alpha8 with accepted launcher c6f9eef and theme assets.
  Physical validation remains below; this does not certify the SD/hardware.
- [ ] Preserve user games/saves before selecting the test SD; identify the destination explicitly.
- [ ] Flash and test first boot, visible progress/version/device matching and recovery after interruption.
- [ ] Verify partition creation, exFAT access from macOS/Windows/Linux and expected supported-system folders.
- [ ] Test network/SSH/SFTP, credentials, ROM detection, artwork/scraping and missing BIOS warnings.
- [ ] Test launch/quit return, selection, volume, standby/wake and repeated reboot/shutdown.
- [ ] Check the old first-boot issues have not returned (stalled setup, boot messages/logo overlap, unwanted folders).

## Requested: Quick Info alignment and date/time preferences

- [x] Align Quick Info labels left after a fixed existing-icon gutter; align values
  right in separate bounded columns, consistent with menus/settings.
- [x] Settings → Date & Time: select IANA timezone through the OS backend, date
  presentation order/style and 12/24-hour time format. Persist launcher display
  preferences separately from the Linux locale; use tzdata rather than custom rules.

## Requested: Tools → Logs

- [x] Show current-boot system journal and the latest recorded RetroRun FE log.
- [x] Expose RetroRun FE Debug/Error and file logging using the verified pinned runtime configuration keys.
- [x] Internal bounded tail viewer: last lines initially, older chunks on demand,
  controller scrolling and truncation/rotation handling. No full-file reads or continuous
  polling while closed; no permanent log-viewing service or external desktop dependency.
- [ ] Keep filtering/redaction in mind for credentials/account data; do not expose unrelated
  configuration files as logs. Do not invent a log-level API.

## Later

- [ ] Core downloads/update manager with tested read-only fallback.
- [ ] Save & Shutdown / Instant Play, with explicit state/core-version compatibility.
- [ ] RetroAchievements configuration/presentation using RetroRun's runtime support.
- [ ] Generic user-selected Backup & Restore, optional save synchronization.
- [ ] Additional devices and measured boot/service/kernel optimization.

Performance numbers are experimental observations, not guarantees.

## Metadata/context-menu candidate

- [x] Game context: inspect all loaded metadata and file facts, enlarge artwork, scrape one game, clear descriptive metadata.
- [x] System context: clear descriptive metadata with confirmation. Favorites/statistics and media files remain untouched; XML backups are retained.
- [x] Discover disc media in subfolders (PSX/Mega CD/Dreamcast, up to four levels), retaining root gamelist/artwork paths. Skip hidden/media folders and directory symlinks.
- [x] Invalidate disc caches when nested directories change; unchanged metadata snapshots remain cached. Directory checks occur when opening a system, never per frame.
- [x] Maintainer accepted nested PlayStation recognition/launch and context actions; single-game scrape confirmation correction is installed for validation.
- [ ] Validate the refreshed OS package in a complete image and fresh-SD regression.

## Requested: gold accent

- [x] Use gold for favorite stars; retain red for selected/focused controls.
- [ ] Evaluate other targeted uses for the gold accent.

## Combined Tools: maintainer acceptance (2026-10-20)

- [x] Check Quick Info labels/icons and right-aligned values, favorite stars in normal/Favorites lists.
- [x] Tools → Logs: journal tail, scroll, older/newer pages, B to menu/Tools and START/SELECT switching.
- [x] Enable game logging and DEBUG, launch/quit a game, then view the new log. Restore ERROR/disable logging when desired; settings apply on the next launch.
- [x] Settings → Date & Time: three date orders, 12/24-hour display, area/city selection; confirm timezone persistence after reboot.
- [ ] Network time/manual clock controls remain future work; current UI exposes verified date/time presentation and timezone support only.

Maintainer reports the combined candidate tested and working. Automated checks:
Linux 32/32 tests and RG351MP SDK build passed; this acceptance is functional,
not a cold-boot, power-consumption or frame-rate benchmark.

## Standby event-wait candidate

- [x] Inspect shipped SDL2 KMSDRM wait behavior and measure the accepted build.
- [x] Avoid its 1 ms pumping fallback while the display is off, using the same
  SDL event queue and a 50 ms yielding interval. Awake handling is unchanged.
- [x] Linux 33/33 and SDK build; actual-device event queue test and timed standby
  sampling pass. CPU observed 0.62–1.26% versus 3.48–3.95% of one core.
- [x] Maintainer accepted standby follow-up: wake consumes the first press, preserves the selected view,
  volume still wakes, audio resumes and game launch/return remains normal.
- [ ] Measure actual energy/autonomy separately; CPU percentages do not establish it.

## Display controls candidate

- [x] Settings → Display groups native brightness and the existing Screensaver.
  Left/right changes brightness by approximately 5%, with a 5% UI minimum.
- [x] Optional backend detects a writable panel; unavailable controls stay hidden.
  Values are read on entry/action, never polled while browsing or sleeping.
- [x] Atomic percentage persistence with rollback on failure. Existing OS hardware
  service restores on service startup and captures physical-key changes at clean stop.
- [x] Maintainer accepted brightness adjustment, game launch/return, sleep/wake and console reboot.
  The hardware-service update was staged for next boot without forcing a volume-service restart.

## Activity first usable phase

- [x] Recent games across systems, newest first, bounded to 32 distinct system/ROM
  identities. Repeated launches move an entry to the front and increment its count.
- [x] Reuse GameLibrary and GameListView for current metadata/artwork; load history
  only when entering Activity or preparing a launch. No separate library scan/index.
- [x] Launch through GameLauncher; supervisor atomically commits prepared history
  after exec succeeds and preserves Activity origin through quit/crash/restart.
  Missing executables/working directories do not update history.
- [x] Reuse game context actions and current favorite state. Removed ROMs/systems
  are omitted from the view; gamelist favorites/statistics remain untouched.
- [x] Maintainer accepted: launch two games, inspect order, relaunch from
  Activity and confirm returning to the same entry/tab. Check X context actions.
- [ ] Continue Playing with an explicit save state/core identity and compatible
  restore path, after auditing the pinned RetroRun format/configuration.
- [x] Lazy screenshot gallery is available under Activity (see the logo-list phase below).
- [ ] Save-state previews and achievement progress remain subsequent Activity
  phases; no duplicate achievements runtime or guessed state API.

Maintainer accepted the combined Display/Activity candidate on 2026-10-20.
Linux 35/35, RG351MP SDK build and OS 59/59 checks passed.

## Art Book Water logo-list / screenshot prototype

- [x] Replace ES-DE mini graphics with 191 Art Book Water logos rendered to PNG
  on the development host; retain source SVGs, pinned hashes and asset notices.
- [x] Static vertical Systems rows use up/down and bounded visible-logo caching;
  no floating/switching animation. Left/right in game lists still changes system.
- [x] Activity collections use the matching Last played / Screenshots artwork.
  A opens a collection; B returns to collections. Game exit restores Recent games.
- [x] Uniform compact row/logo sizing across Systems, Activity and Tools;
  center the visible block vertically after calculating viewport capacity.
- [x] Prepare matching Settings / About / Logs wordmarks with Changa One Italic,
  retained outlined SVGs, font notice and original/derived icon attribution.
- [x] On-request PNG gallery: verified runtime configuration roots, newest first,
  bounded catalog, one lazily decoded/downscaled texture, A enlarge, X refresh.
- [x] Corrupt/oversized PNG fallback, root aliases, non-regular files, selection,
  multiple resolutions and resource shutdown covered by Linux tests.
- [x] Maintainer accepted the compact, vertically centered Systems / Activity /
  Tools lists and matching wordmarks on 2026-10-20.
- [ ] Physical gallery review using actual RetroRun captures. Shared screenshot
  folders do not provide a reliable game/system identity; do not infer one.
- [ ] Measure idle CPU/RAM and actual energy separately; static rendering alone
  is not a battery-life benchmark. Save-state/achievement integration remains later.

## First-scan performance follow-up

- [x] Remove temporary lowercase title allocations from sorting and transfer
  parsed metadata into the discovered list; preserve metadata and ordering.
- [x] SDK build and Linux 37/37 tests; actual RG351MP 10,000-entry isolated
  exFAT fixture confirms identical persistent-cache bytes before/after.
- [x] Add one first-complete-frame journal marker per GUI process and expose it
  through the development sampler, separately from early renderer creation.
- [x] Maintainer accepted normal browsing and real game launch/return with the
  performance candidate. Full-return/cold power-on timings still need separate
  controlled tests; scan duration is not the whole launch/return cycle.

## Maintainer follow-ups: controls, details and Tools

- [x] Maintainer accepted the first-scan performance candidate and normal game return.
- [x] UI Audio controls Credits music too, including immediate stop when disabled.
- [x] Place metadata beneath the actual fitted artwork; keep the full-width description clear of game rows.
- [x] System Info label/value colors consume a replaceable native palette; full theme selection remains separate work.
- [x] Hold Up/Down to repeat list navigation; hold L1/R1 to repeat tab switching.
- [x] Logs: L2/R2 page scrolling, including hold/repeat and older/newer chunk boundaries.
- [x] Show a nested game's folder path and bounded folder size in Show metadata.
- [x] Last Played: show actual last-launch date/time and recorded launch count beneath artwork.
- [ ] Track elapsed play duration through the supervisor before exposing playtime; never invent a value.
- [x] Tools -> Scripts: matching wordmark and confirmed cleanup of macOS metadata files.
- [x] Tools -> File Manager: on-request bounded directory browsing; file operations are a later increment.
- [x] Activity -> RetroAchievements landing page uses the reference-theme graphic; actual progress remains pending a runtime presentation interface.
- [x] Tools -> Settings -> RetroAchievements informational entry is placed correctly. Account setup is implemented below through the OS service; runtime achievements stay in RetroRun.
- [x] Modal focus: START/SELECT must not switch from an open context to a different overlay; B exits first. Same-shortcut root toggling remains available.

## File Manager comparison before final selection

- [ ] Compare the native integrated browser with on-demand 351Files before choosing the default. No claim that either consumes less without measurements.
- [ ] Test both on RG351MP: controller usability, supported operations, startup/return latency, peak/current RAM, idle CPU, image/dependency size and build time.
- [ ] Native candidate currently provides bounded read-only folder browsing and file facts. Copy/move/rename/delete, directory creation, multi-selection and general viewers/editors are not implemented.
- [ ] 351Files remains an evaluation candidate, not installed/enabled by this change. Keep any integration independent of EmulationStation and launch it only on request.

Detailed causes, files, verification and feature limits: [context-and-tools.md](context-and-tools.md).

Maintainer accepted the combined controls/details/Tools candidate on 2026-10-20.
RetroAchievements account setup/progress, play duration and final File Manager
selection remain explicitly pending.

## Cover-case / calmer Systems review candidate (2026-10-20)

- [x] Optional persistent Flat/Case presentation using existing artwork/fallback fit.
- [x] Cached responsive nine-patch, bounded shadow/highlight, metadata below case.
- [x] Muted section tabs/red underline; continuous system rows and left selection accent.
- [x] Generic alpha-bound/target-area logo normalization, no per-system rules.
- [x] Linux tests, SDK build and 640×480 previews; Flat legacy pixels verified.
- [ ] Maintainer physical review: styles, real/missing covers, tabs and launch/return.
- [ ] Measure incremental rendering/cache-entry cost on the target.

Details and test procedure: [visual trial](cover-case-and-systems.md).
This increment is deliberately not committed/pushed before review.

- [x] Left content column shared by Systems, Activity and Tools; retain active-tab
  underline/footer/optical sizing and center the position counter. Games count is
  quiet upper-right information; selected row stays stable with reduced contrast.
- [x] Visible-pixel alignment/padding cache tests, three resolution previews and
  RG351MP SDK build pass. Pending physical review; no commit/push.

## Systems console-artwork trial

- [x] Optional default-theme right preview, configured system ID paths and XML aliases.
- [x] Integrate supplied Mega Drive raster with real alpha/cleaned line work.
- [x] Bound one retained preview texture; cache misses and preserve aspect ratio.
- [x] Single contextual games count, no invented manufacturer/year.
- [x] Linux41/41 tests, SDK build and real640×480 SDL composition preview.
- [ ] Physical RG351MP review of Mega Drive preview and fast system switching.

See [console artwork](console-artwork.md). No automatic commit or push.

- [x] Add supplied GBA blueprint via `systems/gba/console.png` with alpha cleanup.
- [x] Systems selected-logo SDL tint uses the native theme's existing red accent,
  explicitly resetting texture modulation; Activity/Tools stay unchanged.
- [x] Keep two bounded console textures for repeated GBA/Mega Drive switches;
  pixel/theme/cache regression tests and 640×480 previews pass.
- [ ] Physical review: alternate GBA/Mega Drive, verify red selection, white
  inactive logos and unchanged game count/footer. No commit/push.

## Supplied blueprint-sheet import

- [x] Losslessly split/verify 24 supplied drawings, preserve alpha/captions/lines.
- [x] Compare live/source13 configured IDs:11 covered, segacd/sega32x missing.
- [x] Retain13 extra artwork keys without enabling unsupported systems; no new
  aliases needed. Existing renderer/cache/layout/tint unchanged.
- [x] Real640×480 GB/GBA/MegaDrive/PSX/Dreamcast previews and targeted tests/SDK build.
- [ ] Arcade cabinet test awaits the missing drawing (and configured system).

[Mapping and verification](console-artwork-catalog.md). No commit/push.

- [x] Replace incorrect Mega Drive drawing from later supplied correction.
- [x] Add supplied Arcade cabinet; verify tall preview using test-only system data.
- [x] Convert opaque black matte to real alpha without thresholds/redraw; verify
  source reconstruction within one RGB level.
- [x] Latest preference: restore selected left-side logos to white; keep red bar
  and right artwork. Focused tests and 640×480 snapshots pass.
- [ ] Maintainer physical review of corrected Mega Drive / white logos.

- [x] Activity/Tools use the supplied eight illustration crops and the same preview
  layout/cache as Systems, initialized lazily with their existing entry IDs.
- [x] Shared section lists top-aligned; white logos, tabs/footer/navigation retained.
- [x] Systems games count gets a fixed baseline; optical image center computed
  once per texture load without removing faint pixels.
- [x] Linux41/41 tests and 640×480 previews; SDK build verified before deployment.
- [ ] Physical review of all Activity/Tools entries and Systems image/count alignment.

[Menu-artwork details](menu-artwork.md). No commit/push.

## Focus / applied-state semantics and Quick Info

- [x] Reuse exact Favorites gold #FFCD40; independent red focus and gold check.
- [x] Language, transition, screensaver and timezone applied indicators; saved
  toggle/setting summaries; pending requests do not claim successful application.
- [x] Quick Info single panel, themed gold icons, separators and battery bar;
  unchanged open-only sampling and modal controls.
- [x] Linux41/41, expanded state/battery/theme/resize tests, SDK build and
  640x480 SDL screenshot review.
- [ ] Maintainer physical review: Language focus vs applied, another setting,
  SELECT panel and unchanged Favorites/System visuals.

[Implementation and test details](focus-and-quick-info.md). No commit/push.

## UI/backend separation (maintainer requirement, 2026-10-20)

- [x] Audit actual boundary: scraper is a separate on-demand executable; GUI does
  not link scraper-core. File separation of other services is not a complete
  autonomous-backend architecture.
- [x] Remove duplicate OS-owned default-theme assets; package installs the pinned
  launcher source theme and fails if that source theme is missing.
- [x] Independently build/install/package the scraper backend without changing its
  CLI/progress/result/cancel behavior; standalone backend and combined Linux tests pass.
- [ ] Verify the separate packages on RG351MP with existing single/system scrape,
  cancellation/errors and personal-data preservation checks.
- [ ] Supply InfoMenu snapshots from the application/backend rather than invoking
  system/file information providers directly inside the view.
- [ ] Incrementally extract launch/activity transaction, settings and storage
  policies from Application; preserve UI coordination and existing test coverage.
  Core compatibility/preferences and RetroRun profile merging now live in the
  standalone on-demand service; Application coordinates typed IPC/menu responses.

[Current audit and implementation order](component-boundaries.md). No resident
scraper daemon or heavyweight RPC framework is planned.

## Missing system integration: Saturn (2026-10-21)

- [ ] Include Saturn through a verified Yaba Sanshiro libretro core build for
  RG351MP, then add configured ID/ROM formats/BIOS/save paths and generated folder.
  RetroRun documents the tested core family, but alpha9 still ships the reviewed
  13-system/9-core subset without Saturn. The inherited yabasanshiroSA recipe is
  a standalone emulator and is not a substitute for the libretro integration.
- [ ] Verify BIOS preflight, scanner/scraper coverage, launch/normal exit/return,
  artwork and actual hardware compatibility/performance before claiming support.

## Recognized formats / ZIP validation (2026-10-21)

- [x] System X context exposes the actual configured extensions in a read-only
  scrollable page, English/Italian; B restores the context menu. No scan/core
  assumption is made by this presentation feature.
- [x] Inspect installed core ABI: Snes9x2010 expects memory content, FCEUmm full
  paths; neither requests block_extract. These flags alone do not prove ZIP support.
- [x] Actual installed RetroRun/FCEUmm: supplied ZIP fails, identical extracted
  NES ROM runs120frames/exits0 with isolated saves, then launcher restored.
- [x] Genuine Super Mario World ZIP tested on RG351MP: installed Snes9x2010
  fails on ZIP and succeeds on the identical extracted SFC.
- [x] RetroRun now streams ZIP extraction to a disk-backed temporary file, using
  core extensions/block_extract and preserving original save names. NES/FCEUmm
  and SNES/Snes9x2010 ZIP tests pass; corruption/ambiguity/cleanup tests and
  sanitizers pass. NES/SNES ZIP extensions enabled only with the new runtime.
- [ ] Maintainer manual ZIP launch/exit/selection/save smoke test; other core
  families and ZIP-specific achievement/scraper identification remain unverified.
- [ ] Archive-aware launch/scrape integration belongs to runtime/backend, never
  to SDL views. Keep original save identity and reject ambiguous archives.

## ZIP scraper identity and full-height game lists (2026-10-21)

- [x] Backend hashes ROM bytes inside stored/deflated ZIPs, including conservative
  NES header handling; XML retains archive paths and personal data, and unchanged
  completed ZIPs can be skipped. CRC/size/ambiguity/cancellation checks included.
- [x] Streaming memory is bounded; 36 MiB synthetic zipped ROM uses ~12.5 MiB
  process peak on the Linux VM (tiny fixture DB). Actual RG351MP cached DB tests:
  NES ~29.4 MiB, SNES ~16.4 MiB; both owned ZIP samples matched with artwork.
- [x] Game/Favorites/Recent lists use all complete rows that fit, with description
  space retained; 640x480 fits eleven rows without description/eight with it.
  Overflow scrollbar uses the visible window; beginning/middle/end and multiple
  resolutions tested. Only visible row textures are retained.
- [x] Linux44/44 tests, standalone backend6/6, OS63/63 and separate ARM packages.
- [ ] Physical review of updated list/scrollbar and ZIP scrape from launcher UI.

- [x] Separate scrape identity matches from actual retained artwork counts;
  optional backward-compatible ARTWORK result, GUI summary and system-journal log.
- [x] Cartridge thumbnail naming adapter uses pinned No-Intro/TOSEC DAT names
  attested by exact SHA-1 and size; conservative NES payload identity supported.
  Canonical game metadata is preserved; no fuzzy matching or release-tag stripping.
- [x] Actual RG351MP recovery:24 missing NES images obtained (21No-Intro/3TOSEC),
 107/107 artwork entries, previous83 retained, all24newPNG files fully validated;
 favorites/statistics/other metadata and ROM fingerprints unchanged.
- [ ] Disc-specific alternative naming remains a separate release-identity task.

## Navigation grammar / gold accent (2026-10-21)

- [x] Left/Right switches main tabs, including from game lists; removed direct
  horizontal system switching. B retains Systems -> Games hierarchy.
- [x] Latest maintainer decision: reset the tab being left to its first/root
  selection, preserving loaded data/cache rather than per-tab browsing bookmarks.
- [x] L1/R1 page existing Game/Favorites/Recent and long overlay/utility lists;
  visible-row steps, clamped boundaries and existing held-button repeat.
- [x] Update footer hints; preserve modal input ownership and START/SELECT.
- [x] Theme gold separator only in the default Systems console-information area;
  reuse exact Favorites gold and existing red-focus/gold-applied indicators.
- [x] Linux45/45, real SDL 640x480 navigation with1000 synthetic games per system.
- [x] Maintainer accepted the installed RG351MP navigation/UI candidate on2026-10-22,
  including controls, reset policy, paging and visual refinements.
- [x] Reuse the transition setting for optional tab content animations, following
  the explicit request on2026-10-23: None/Slide/Fade/Rotate, gated by Animations.

[Implementation, file map and tests](navigation-model.md).

## UI consistency / Activity and Tools wordmarks (2026-10-22)

- [x] Shared semantic rendering/font roles, compact dialog panel geometry and
  progress styling; reuse exact red/gold theme accents.
- [x] OFF has no enabled check and uses neutral text; ON uses gold/check,
  independently of red focus. Applied language/state behavior retained.
- [x] Uniform illustration fitting from cached alpha/optical bounds; preserve
  original right-hand PNGs and cache destination geometry.
- [x] Regenerate eight Activity/Tools wordmarks from SVG/font sources with common
  lettering/icon metrics; two-line RetroAchievements avoids smaller text.
- [x] Shared selected-row background ends in a right-facing tip in Systems,
  Activity and Tools. Navigation and footer placement unchanged.
- [x] Temporary volume/notifications share panel/animation language; normal bars
  gold, critical red, explicit volume mute. No new runtime dependency/service.
- [x] Linux45/45, 640x480 previews, resized regression coverage, ARM GUI build.
- [x] Installed isolated RG351MP candidate; maintainer reports everything working
  and accepts the visual/control changes on2026-10-22. No full image flash.

[Implementation, asset provenance, file map and limits](ui-consistency.md).
Navigation and UI refinements are accepted together; remaining legacy transition
cleanup stays on the checklist.


- [x] Preserve older writable system configs: backend discovers installed shared
  catalogs when coreOptions is absent, with sibling portable catalogs preferred
  and explicit paths authoritative. Native installed-prefix/path tests pass;
  integrated into alpha12 (alpha11 retained). No user-config migration writes.

## Tools / Search / Activity candidate — 2026-10-22

- [x] Activity/Tools icon-only cached PNGs plus real translated SDL_ttf labels;
  shared 20 px menu text, selected tab 16 px versus 14 px, white/red focus retained.
- [x] Async bounded helper transport; passwords go through stdin, never argv or
  launcher preferences. Search and platform backends are independent executables.
- [x] Linux54/54 tests, actual GUI modal/search integration, private ConnMan fixture,
  explicit diagnostic audio with UI sounds OFF, final icon/rendering checks4/4.
- [x] RG351MP SDK build; isolated installation, payload/dependency checks,
  actual Wi-Fi/volume read-only queries and KMSDRM640x480 startup/NRestarts0.
  Factory alpha12 stays unchanged; changed theme assets are local, other assets
  link to the factory theme. No existing ROM, save or config was replaced.
- [ ] Maintainer test: Activity/Tools labels in English/Italian; Y search and X
  refresh after copying ROMs; B cancels keyboard/results without launching games.
- [ ] Maintainer test: Tools Internet scan/connect/remember/reopen; Diagnostics
  controller and hold B, left/right/stereo audio, explicit rumble test.
- [ ] Maintainer test: launch/exit and verify last-session time plus Continue
  Playing return origin. Session time includes pauses/menus, not active-input time.
- [ ] Explicit compatible save-state resume/gallery and RetroAchievements feed.
- [ ] Automatic/manual clock service controls, controller/hotkey editing and
  File Manager write operations remain outside this increment.

## Maintainer feedback: illustrations and real resume — 2026-10-22

- [x] Restore the eight supplied Activity/Tools technical preview illustrations.
  Keep real translated labels and icon-only assets in the left menu rows. Missing
  new illustrations use existing small-symbol fallback, not replacement artwork.
- [x] Fix actual main() CLI rejection of `--resume-section continue`, which caused
  systemd recovery after leaving a game started from Continue Playing. Native
  actual-main parser checks cover all four origins and reject unknown origins.
- [ ] Dedicated latest-session state and compatibility validation. Manual slot
  selection with timestamps is now implemented below; reliable independent
  automatic resume remains pending until automatic/manual state separation.
- [ ] Runtime state separation: inspected pinned RetroRun56fddba; three manual
  slots exist, but Slot1 currently shares `<game>.rrstate.auto` with autosave/
  autoload; Slots2/3 use appended1/2. Do not claim independent auto/manual states
  or enable autosave blindly. Preserve old files during any migration.
- [x] Add matching technical artwork for Internet connection, Diagnostics and
  Continue Playing through the existing theme/cache mechanism. Preserve the eight
  supplied illustrations and translated left-hand labels. Prompts/provenance in
  `assets/menu-blueprints/generated/`; installed in the isolated MP candidate.
- [x] Quick Menu contains Restart and Quit with lightweight icons; system scraping
  remains in the system contextual menu. Reboot/shutdown use Device terminology
  (Dispositivo in Italian), reserving System for emulated platforms.
- [x] RetroRun writes an optional aspect-fit PNG beside each successfully saved
  slot, maximum 320x240, without screenshot flash or gallery entries. Atomic state
  writes and preview failure handling verified; actual RG351MP software/GLES and
  direct-scanout diagnostic tests passed. Existing states are not retroactively
  given previews; this does not yet implement the launcher slot browser.
- [x] Continue Playing slot chooser: show preview, slot and timestamp; select the
  newest available slot for the resolved core; A resumes, B returns.
  Offer Start new game without deleting states. Preserve slot filenames and
  resolve the existing Slot1/autosave collision before changing automatic saving.


## Continue Playing review and account configuration — 2026-10-22

- [x] Continue Playing -> A on game now opens the state picker. Available slots,
  optional preview and real timestamp come from the independent core service.
  Left/Right or Up/Down selects; A resumes the explicit slot, B returns. Missing
  previews do not hide old states. Empty states are not offered.
- [x] Runtime `--resume-slot 1|2|3` explicitly loads regardless of auto-load;
  unavailable states fail instead of silently starting a fresh session.
  `--start-new` skips loading and disables automatic saving for that session,
  preserving existing slots; manual saving remains a deliberate user action.
- [x] Tests: actual SDL selection/modal/input -> existing supervisor argv; backend
  slot/mtime/empty/preview tests; SDK builds; diagnostic MP slot2 resumed from
  counter7000 to7119. No user game or state used in these diagnostic checks.
- [ ] Maintainer acceptance of revised Internet/Diagnostics/Continue artwork;
  first generated set rejected for line weight and typography. Original eight
  assets unchanged; revised prompts/source/hash manifest retained separately.
- [x] Tools -> Settings -> RetroAchievements: username/password entry via the
  existing masked keyboard; OS service handles authentication/config writes.
  Inspected AmberELEC ES account validation/config-sync and RetroRun's existing
  token/password support. Prefer persisting returned token and removing password;
  runtime achievement handling remains in RetroRun. Account UI/service settings
  now implemented and tested with synthetic credentials; real account acceptance
  remains a maintainer check. No real credentials were requested or used.

- [ ] Maintainer test: sign in with own RetroAchievements account, enable/disable,
  launch a supported game and verify runtime login; Activity progress feed remains
  pending. Failed login must preserve the previous configured account.


## RetroAchievements account-only Activity — 2026-10-22

- [x] Remove the extra Web API Key requirement from Settings and Activity; reuse
  the Connect token obtained by username/password authentication.
- [x] Service-owned, cached read-only progress across console IDs, independent of
  installed ROMs; Load more systems requests the next small console batch.
- [x] Per-game official trophies: obtained and locked, points, description,
  normal/locked badge and known Hardcore status. No invented unlock dates.
- [ ] Full historical games with zero unlocked trophies: Connect allprogress
  cannot distinguish these from never-played titles. Do not label this list as
  the complete account play history.
- [ ] Maintainer acceptance of the account-only Activity screen on RG351MP.


## Readable text and trophy details — 2026-10-22

- [x] Trophy preview separates the selected title, badge, status and full wrapped
  description. Long titles move horizontally; overflowing descriptions scroll
  vertically. Image loading keeps the same text/layout bounds.
- [x] Shared UI text keeps native font pixels: long menu labels, values, tab text,
  dialog titles, keyboard labels and notifications scroll inside their viewport.
  Game-list titles/metadata retain existing native-size scrolling.
- [x] Textures and wrapping are cached; text schedules frames only when visible
  and overflowing, with pauses at endpoints. Hidden screens do not keep text
  animation active. Fitting labels leave the event-driven renderer idle.
- [x] Footer preserves readable key badges and scrolls long action captions;
  smaller displays show fewer hints instead of reducing their font size.
- [x] Linux full suite 60/60 PASS, SDK ARM build PASS, pixel checks at native glyph
  size and 640x480 preview of trophy title/description. Hardware visual acceptance
  remains a maintainer check after installation.


## Account setup redirect / audible diagnostics — 2026-10-22

- [x] Activity's missing-account prompt offers Configure/Cancel, default Cancel.
  Configure opens the existing Tools/Settings account page; successful login
  returns to Activity. Leaving setup without login returns to the Activity menu.
- [x] Expired authentication has a dedicated prompt; cached offline progress and
  empty trophy results do not imply that account configuration is missing.
- [x] Diagnostic signal increased from 1500 to 12000 peak PCM (16-bit), one second
  at 440 Hz with 10 ms fades. Left/right/stereo routing, no clipping and RMS level
  verified; no changes to mixer volume, UI sound level or game audio.
- [x] Linux 61/61 tests, final four targeted checks including missing/expired/cancel
  real SDL flows, plus SDK ARM build pass.
- [x] Maintainer verified the updated audio diagnostics on RG351MP.
- [x] Refresh the committed OS source export as part of publishing this follow-up;
  exact source revision and digest are recorded in the OS package recipes.

### Audio diagnostics, rumble and About information (2026-10-23)

- [x] About -> Info: fixed-height single-line rows, label left/value right;
  cached native-size horizontal text scrolling instead of wrapped values.
- [x] Explicit rumble test: full supported intensity for 1 second; ordinary
  notification pulses remain unchanged and cannot truncate the test.
- [x] UI sound PCM edges and interrupted cues have short ramps; Credits fades in.
  Keep the UI PCM stream running between cues, close on OFF/standby/game handoff.
- [x] Audio diagnostics reuse their device within the test screen, release on Back;
  channel signals retain equal digital gain and standard L/R ordering.
- [ ] Physical speaker verification: reported reversed/quieter channel and startup
  crackle. The MP reports headphones inserted without a connected headset;
  selected SPK temporarily for comparison. Do not compensate channel order/gain
  globally until speaker/headphone detection and physical output are verified.
- Validation: Linux 61/61; SDK ARM build; 640x480 single-line Info screenshot.
  Silent SDL/ALSA PCM probe on MP: about 3% of one core over 5 seconds (512,
  1024 and 2048-frame buffers); kept 512 for latency because larger buffers did
  not reduce measured CPU. This is a short process-level probe, not battery-life
  or acoustic validation. Candidate installed; no commits/pushes for this follow-up.

### About -> Info: storage and memory capacity (requested 2026-10-23)

- [ ] Add storage information for each relevant mounted partition: total, used
  and available capacity, plus an occupancy bar. Clearly identify partitions;
  avoid duplicating bind mounts or presenting virtual filesystems as user disks.
- [ ] Extend the existing RAM information with total, used and available memory
  and an occupancy bar matching storage. Define used against available memory
  so reclaimable caches are not misleadingly presented as unavailable RAM.
- [ ] Reuse the portable system-information/backend abstraction and existing
  theme progress styling; gather on opening Info and refresh at a low frequency
  only while visible, with graceful handling of unavailable/read-only mounts.

### Popup sizing and readable titles (requested 2026-10-23)

- [ ] Widen popup/dialog layouts consistently throughout the launcher, including
  Settings and RetroAchievements. Use the available screen width and consistent
  scaled outer margins; do not only enlarge the achievements popup.
- [ ] Review internal label/value/icon gutters so ordinary and short titles fit
  without scrolling. Keep native readable font sizes; scroll horizontally only
  when text genuinely exceeds the enlarged available area.
- [ ] Verify all popup families at 640x480 and smaller supported layouts, including
  long translations, confirmation buttons and overlay exclusivity/state retention.

### Remaining audio investigation (research 2026-10-23)

- [ ] Separate a first-open codec transient from repeated/cut-off cue noise using
  identical signals with delayed silent lead-in and repeated playback in one PCM
  session; compare direct ALSA versus SDL, 44100 versus 48000, speaker versus
  headphone routing, with underrun checks and listening on the actual device.
- Linux ASoC documents startup/shutdown sequencing for pops/clicks:
  https://docs.kernel.org/sound/soc/pops-clicks.html
- Upstream RK817 explicitly keeps speaker/headphone paths mutually exclusive:
  https://github.com/torvalds/linux/blob/master/sound/soc/codecs/rk817_codec.c
- Related RK817 channel-mixing report (different RK3326 handhelds, not proof of
  the RG351MP fault): https://github.com/christianhaitian/arkos/issues/1350
- The pinned RetroRun OS/compared AmberELEC RK817 driver files are identical;
  do not assume a missing codec patch or apply generic Intel HDA workarounds.
  Console powered off by maintainer; no new hardware tests or kernel changes.

### Audio follow-up from live testing (2026-10-23)

- [x] Rapid diagnostic test presses no longer clear an active PCM queue abruptly:
  fade the existing signal for 10 ms, then start the latest requested test with
  its normal fade-in. Bounded single pending request; no per-callback allocations.
- [x] Test generator verifies exact fade samples across callback boundaries,
  left/right separation, 1000 coalesced requests and real SDL rapid retriggering.
- [x] RetroRun OS hardware service samples the jack before initializing its mixer,
  avoiding the initial speculative SPK -> HP transition; applies initial volume
  after routing because codec power-up can reset DAC gain. Changes stay in OS.
- [ ] Hardware acceptance: rapid Left/Right/Stereo presses and startup pop after
  reboot. UI Audio was OFF during the reported boot pop, so do not attribute it
  to the launcher's startup WAV. Jack detection/physical channel mapping remain
  unconfirmed; no global swap or channel gain compensation applied.

### Accepted audio and current UI follow-up (2026-10-23)

- [x] Maintainer confirms rapid-test and Back-during-tone pops resolved; boot pop
  appears resolved, with longer-term confirmation still useful.
- [x] Diagnostics/Audio Back restores the Audio row; Settings/Audio Back restores
  its settings row, as does the existing account-settings return route.
- [x] Controller test has a Start/Cancel explanation before entering. Hold B for
  one second to exit, show hold percentage, require release before arming, and
  consume the held button until release after returning to Diagnostics.
- [x] System Info measures its widest label once per layout; shares the remaining
  width with values and preserves horizontal scrolling for actual overflow.
- [x] Tab transitions reuse cached GPU snapshots; fixed tabs/footer, 280 ms,
  None/Slide/Fade/Rotate, no navigation or library-index changes.
- Validation: full Linux62/62 plus new real SDL tab-transition test (Slide/Fade/
  Rotate, eight tab changes each, static header/footer) pass; SDK ARM build pass.
  Installed GUI/Italian catalog; physical UI/hold/transition acceptance pending.

### Controller hold exit redraw regression (2026-10-23)

- [x] Fix the missing redraw when the timed B hold opens Diagnostics. The state
  changed, but the event-driven screen could remain on the test until another
  input arrived. Opening Diagnostics now explicitly schedules a frame.
- [x] GUI regression simulates a controller B hold with no subsequent command;
  fails before the fix, passes after it, checks the parent menu is presented.
- [x] Run controller/hold/navigation/tab/audio checks; SDK build and isolated
  console GUI update. Other latest UI changes accepted by maintainer; confirmation
  of the final physical B-exit fix was received before publication.

### Publication checkpoint (2026-10-23)

- [x] Maintainer accepted the timed B-exit redraw fix and requested commit/push.
- [x] Launcher full Linux64/64 checks plus the final signed-PCM edge regression;
  RetroRun OS71/71 checks, ARM builds and installed candidate checks pass.
- [ ] Next UI step: enlarge shared popup layouts, then add RAM/storage occupancy
  to About/Info. A fresh SD image and first-boot regression follow afterwards.
