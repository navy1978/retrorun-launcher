# RetroRun development checklist

Updated 2026-10-25. This is the current plan, not a chronological session log.
Implemented features and remaining hardware checks are listed separately. Earlier
candidate notes are retained in Git history and are superseded by this summary.
No performance target or automated test constitutes physical-device acceptance.

See the [ordered remaining-work roadmap](roadmap-ordered.md) for the recommended
implementation sequence, including the Internet Archive Browser and Media V1 candidates.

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

## Tranche 4: completed and accepted

- [x] First native theme XML increment: semantic palettes, bounded manifest
  loading, chooser and atomic persistence; preserve current default appearance.
  See [native theme format and current limits](native-themes.md).
- [x] Palette selection, atomic persistence and cache invalidation without ROM rescans;
  Linux78/78 and ARM build pass, candidate installed for maintainer acceptance.
- [x] Theme asset overrides/fallback through the existing artwork cache.
- [x] Shared layout/font configuration in small steps, then Art Book Water adapter.
- [x] Independent latest/manual states, compatibility evidence, screenshot
  associations and explicit local/HTTPS Backup & Restore through OS backends.
- [x] Combined maintainer QA: see [tranche 4 checks and limits](tranche-4.md).
  Linux 81/81, final focused 11/11, OS 74/74, runtime tests and ARM builds pass;
  final corrected candidate accepted on the console.

## Technical artwork animations: completed and accepted

- [x] Shared selected-art acquisition, breathing, probabilistic scan and rare TV
  disturbance across Systems, Activity and Tools; cached textures and bounded SDL
  primitives only. Per-artwork profiles and independent persistent UI Animations
  switch, ON by default. Existing transition preference remains independent.
- [x] Native/ARM builds, timing/cache/clip/OFF/persistence regressions and physical
  RG351MP visual acceptance. See [implementation and checks](artwork-animation.md).
- [ ] Include these accepted animations in the next consolidated OS source export
  and complete image; the currently flashed base predates them.

## Tranche 5: manuals, image consolidation and measurements

- [x] Manual provider boundary, local/cache-first lookup, optional ScreenScraper
  adapter/build-credential boundary, preferences/account, notice, asynchronous
  service integration and bounded MuPDF/Poppler page-viewer adapters. See [implementation](manuals.md).
- [ ] Complete release acceptance of game manuals with local priority and an optional
  ScreenScraper online backend; normal users must not need a ScreenScraper account.
  See [full manuals requirements](tranche-5-game-manuals.md): providers, permanent
  cache, languages, build-time developer credentials, versioned notice, asynchronous
  UI/cancellation, sanitized errors/logs, viewer boundary, tests and documentation.
- [x] Official ScreenScraper API v2 documentation inspected for the implemented
  adapter; live access policy, response compatibility and limits still require
  release verification with developer credentials, never committed to Git.
- [ ] Consolidate accepted changes into a verified complete image, clean-SD QA,
  then measure boot/launch/return, CPU/RAM/FPS and optimize measured bottlenecks.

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
- [x] Native theme layout/configuration and native Art Book Water adapter.
- [ ] Full EmulationStation theme compatibility (separate, deferred work).
- [ ] More languages and translation coverage for remaining backend diagnostics.
- [x] Independent latest-session resume, compatibility/integrity evidence and
  non-destructive legacy handling; old manual slots remain untouched.
- [x] Runtime-evidenced screenshot/game association, without filename guessing.
  Physical capture/gallery acceptance remains in the combined tranche 4 QA.
- [ ] RetroAchievements historical games with zero unlocks: current Connect progress
  cannot distinguish those from never-played games. Do not claim complete history.
- [ ] Disc-specific alternative release naming and future scraper source/region/
  artwork preferences. Do not merge records merely because titles resemble each other.
- [x] Generic explicit Backup & Restore: implemented and accepted in tranche 4.
- [x] User-added POSIX-shell Scripts bundle runner candidate: validated manifest with required name/version
  and a confined shell entry point; discover valid entries in Scripts,
  execution and errors owned by the OS backend. Useful for user-provided BIOS
  import and other utilities; do not ship copyrighted BIOS files. See
  [format, limits and confirmation](script-bundles.md); runner accepted on handheld.
  The BIOS and Archive.org manual bundles must be developed and delivered
  outside all project repositories: never commit or push them, and exclude them
  from source exports and OS images. Only generic import/execution support belongs
  in the project repositories.
- [ ] Optional separately imported BIOS installer in `GAMES/scripts`: choose
  supported systems through the controller UI, preview required files/bytes,
  then download only missing firmware from Abdess/retrobios. Resolve actual
  configured core requirements and BIOS destinations through the OS backend;
  preserve valid files, verify hashes and publish downloads atomically. Keep
  the bundle and BIOS payloads out of the factory image. See
  [integration requirements](optional-bios-script.md); implementation pending.
- [ ] Optional Archive.org manual downloader bundle in `GAMES/scripts`: select
  system/game, present matching public PDFs with language and size, confirm
  ambiguous matches and download only the chosen file. Reuse local manual
  paths and the existing viewer; preserve valid PDFs and use bounded, validated
  atomic downloads. No full-collection downloads or restricted-access bypass.
  Requires the generic Scripts runner; accepted design, not implemented.
- [x] Console backup UX candidate (see `rclone-backups.md`): category selection,
  automatic local/cloud catalogs, friendly accounts, verify/delete, confirmed
  restore/upload and transactional recovery. Existing v1 backups/configs retained.
  Google Drive/Dropbox/OneDrive browser authorization uses supported SSH tunneling;
  WebDAV/SFTP setup is guided. Real authenticated-provider/hardware acceptance remains pending.
- [ ] Optional save synchronization and separately licensed test content.
  No proprietary BIOS/ROM payloads bundled with the launcher or OS image.
- [x] Generic Tools -> Internet Archive Browser candidate: manual unchanged query, paged
  JSON search, metadata/files and explicit confirmed downloads to generic storage.
  No content-specific queries/catalogs/detection, extraction or installation.
  Core browsing/Scripts accepted on handheld; GAMES/download and explicit temporary image preview accepted on handheld.
  See [implementation and acceptance](internet-archive-browser.md).
- [x] Media V1 candidate installed: local/HTTP(S) playlist persistence/cache, explicit refresh,
  `.url` import from GAMES/media, groups/paged text lists, external mpv JSON IPC,
  controller-owned playback and exact list restoration. Native 97/97 plus final UI checks;
  actual RG351MP DRM handoff and generated HTTP/HLS decode pass. Maintainer accepted playback/navigation; Full-HD performance and synchronization
  remain limited by software decoding in the current FFmpeg stack.
  No V2 features or factory-image consolidation. See [implementation](media-v1.md).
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

## Core Saturn aggiuntivo — integrazione completata, QA estesa separata

- [x] Yabadabadoo esaminato, compilato e aggiunto come alternativa; Yaba Sanshiro rimane predefinito.
- [x] Opzioni libretro reali, catalogo e configurazione verificati; candidato provato e accettato dal manutentore.
- [ ] Completare QA gameplay/prestazioni e vero frameskip Auto legato al supporto audio-buffer del frontend; non confondere i controlli esposti con supporto runtime completo.

## Correzioni accettate sulla console — 24 ottobre 2026

- [x] PDF ingrandito: ripetizione continua tenendo premuti sinistra/destra, come su/giù.
- [x] Quick Info: batteria immediatamente a sinistra della percentuale; Quick Menu: nuova freccia restart.
- [x] Screenshot aperto con A: R1 ingrandisce, R2 riduce; D-pad sposta l'immagine ingrandita.
- [x] System Info: RAM distinta e soltanto capacità della partizione GAMES.
- [x] File Manager: apertura diretta della radice GAMES e navigazione confinata al suo interno.
- [x] Test audio: eliminare Volume/Volume up/Volume down.
- [x] Settings → Audio: audio dispositivo ON/OFF e volume tramite servizio OS; test speaker soltanto in Diagnostic. Ripristino del livello mixer esatto dopo mute, distinto dai suoni UI.
- [x] Tema: scelta nomi dei sistemi al posto dei loghi, font coerente con Activity/Tools.
- [x] Systems/Activity/Tools: scrollbar sul margine sinistro, non tra lista e illustrazione.
- [x] Booleani: ON oro/OFF neutro senza visto centrale; mantenere indicatori delle opzioni applicate nei selettori.

## Lingue aggiuntive

- [x] Aggiungere spagnolo, francese, olandese, tedesco e portoghese al selettore e ai cataloghi iniziali; copertura completa e revisione ancora da terminare.
- [ ] Mantenere inglese come default e fallback delle traduzioni mancanti; verificare font, testi scorrevoli e popup a 640×480 per tutte le nuove lingue.

## Rifiniture UI — accettate sulla console

- [x] Systems/Activity/Tools: voce selezionata chiara, altre attenuate; scrollbar sinistra più sottile (2 px a 640×480) e grigia.
- [x] Cover Case: bordo plastico più visibile, nove sezioni e riflessi leggeri; Flat invariato e metadati sotto la custodia.
- [x] Volume/mute, Case e nuova scrollbar accettati sulla console dal manutentore.


## Emulator Test Suite

- [x] Catalogo JSON verificato, download HTTPS/SHA256, ZIP con membro esplicito e licenze conservate; nessuna ROM inclusa nell’immagine.
- [x] Tools → Emulator Test Suite, percorso core manager/sessione normale, risultati di avvio e batch interattivo; log in Tools → Logs.
- [x] Fonti originali verificate per NES, GB, GBC e GBA. Freedoom predisposto ma non avviabile senza motore DOOM compatibile.
- [ ] Prova fisica RG351MP: download, ispezione dei quattro test, uscita normale, Run All e cancellazione.
- [ ] Binari ufficiali AV-test-roms per ulteriori sistemi; nessun mirror o URL inventato.
- [ ] Menu Free Games separato e cataloghi remoti firmati: infrastruttura predisposta, funzionalità rinviate.

## Media / EPG — 30 ottobre 2026

- [x] Paese/provider per playlist, Auto con fallback, cache validata, matcher conservativo.
- [x] EPG oro, orari lista grigi, dettagli tecnici OSD a destra, avanzamento VOD: accettati sulla MP.
- [ ] Dopo 1.0: correggere macroblocchi H.264 nel percorso RKMPP; software pulito ma lento, `rkmpp-copy` non risolve.
