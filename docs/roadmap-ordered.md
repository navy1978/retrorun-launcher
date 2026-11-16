# Roadmap — 1.0.0-rc.1 preparation

## Current status — 9 November 2026

This status supersedes the historical pending lists below. Accepted on RG351MP:
Power short-press suspend/wake and long-press shutdown in the launcher; normal
two-card browsing and the old-OS SD2 boot fix; Free Games, download-only Demo Scene,
Extra, battery diagnostics, alphabetical systems, arcade/TATE collections,
arcade dependency preflight and corrected Arcade scraping. The latest interface
restores the original SD artwork/TV disturbance, reduces custom animation frequency,
distinguishes TATE and uses a one-shot selection light. The launcher/media backend
must be installed together (ABI 7).

IPTV now has positive physical feedback on the tested VOD/live streams using the
MPP 1.1.0 / FFmpeg Rockchip 6.1 candidate and refined buffer controller. This is
not yet a production OS package integration or a universal stream compatibility
claim. The media runtime on the test device is temporary.

Remaining priorities:

- **Malformed IPTV channel timing (deferred, November 10).** One tested channel
  has non-monotonic video timestamps and becomes slow despite active hardware
  decoding. A current-playback clock workaround restores frame rate but needs
  a large, manually calibrated audio offset. It is not a general solution or a
  saved channel profile. Investigate detection and reliable A/V synchronization;
  keep normal channels on their existing timing path.

1. Package the accepted media stack reproducibly, with its mpv compatibility
   patch, pinned sources and licenses; validate decoder/stream compatibility and
   longer live sessions. Incorporate the exact launcher/backend/worker exports
   into the next image, removing dependence on development overlays.
2. Build and test that complete image: clean card, update/backup/recovery,
   retained settings, offline startup, media, games and return paths. A component
   source export is not a newly built or physically accepted OS image.
3. Finish targeted power/SD2 tests: suspend/resume during software and GL games,
   extended sleep/battery drain, blank-card preparation and additional foreign
   filesystem/layout cases. Identify the test card before destructive tests.
4. Investigate long-session N64 memory growth; the accepted ReARMed/Rice default
   and alternative Next threaded-input fix do not establish that it is solved.
5. Complete Emulator Test Suite download/run-all/delete hardware acceptance and
   quantitative cold/warm UI, boot, launch-return, RAM and power measurements.
6. Complete optional BIOS/manual import and live provider checks, authenticated
   rclone testing, translations and release documentation/recovery gates.

Save & Shutdown / Instant Play, coordinated FE messages, broader device ports
and a guided cross-platform installer remain future work. System ordering is by
visible name; SD card chooser and Activity/Tools/Extra retain intentional order.

1. **Frontend/backend boundary and provenance cleanup.** The RC candidate separates
   portable policy/platform code into an independently packaged SDL-free backend;
   network/admin jobs retain their worker processes. History staging is a library
   operation. The candidate has been exercised on RG351MP; retain the clean-image regression gate.
   See [component boundaries](component-boundaries.md).
2. **Build a complete RC image.** Consolidate the exact tested GUI/backend/worker
   exports, runtime/core/media packages and licenses. No dependency on development
   overrides. Verify checksums, package closure and offline image structure.
3. **Clean-card and upgrade acceptance.** Boot/provisioning, GAMES, network,
   retained configurations, library refresh, core/system/ROM preferences,
   save-state core compatibility, scrape/account/manual/file/backup flows,
   audio/input/power and Media/EPG. Measure startup, RAM and return behavior.
4. **Second SD hardware acceptance.** OS implementation and automated tests are
   present; the physical RG351MP two-card test remains deferred by the maintainer.
   No automatic formatting. Validate before advertising this as hardware-tested.
5. **Release gates.** Document update/backup/recovery, verify source and license
   provenance and known limits. `1.0.0-rc.1` is not final `1.0.0`. A Git history
   reset is a separate destructive publication, with verified backups and explicit
   scope. It does not remove attribution obligations or existing public copies.

## Emulator Test Suite — prioritized addition

The catalog/downloader, native UI and normal core/session launch integration are
implemented. Next: physical RG351MP acceptance of NES, GB, GBC and GBA downloads,
normal exit, failure display, Run All and deletion. See [implementation and verified
licenses](emulator-test-suite.md). Free Games UI and signed remote catalogs remain
optional follow-up work. No commercial ROMs or BIOS downloads are included.

## Independent pending work

- ScreenScraper developer credentials and live service terms/limits validation;
  local manuals continue working independently.
- Complete and review Spanish, French, Dutch, German and Portuguese catalogs;
  initial menu coverage is implemented, with English default/fallback. See `translations.md`.
- Validate the implemented rclone backup/restore flow against an authenticated
  provider on hardware. Local alias/backend and 640×480 controller tests pass;
  see `rclone-backups.md`.
- Imported-script interaction improvements; external BIOS/manual bundles remain
  excluded from every repository, source export and OS image.
- Broader theme compatibility and hardware ports, after RG351MP stability.
- VOD resume/history/favorites, audio/subtitle controls and optional future EPG grid.
  Media playback, adaptive buffering, channel switching, OSD, XMLTV guides and
  source selection already exist; they are no longer future V1 work.
- Review runtime audio-buffer support for true automatic frameskip where required
  by individual cores; no fake core option or success claim.

Do not delete inherited package sources merely because they are not in today's
image: establish dependency closure and test the image first. Public documentation
and original copyright/license notices have different purposes.

## Accepted October 30; release follow-up

- Country EPG, conservative matching, gold programme labels, grey list times,
  right-aligned playback diagnostics and VOD position/duration accepted on MP.
  Always publish the launcher and matching frontend backend together.
- **Historical IPTV investigation (superseded by current status above).** Some videos showed visible macroblocks
  with both `rkmpp` and `rkmpp-copy`. The same video was clean with software
  decoding, but too slow. Investigate affected channels/codecs and the actual decoder path, then evaluate
  compatible MPP/FFmpeg fixes or a measured per-stream fallback for release 1.
  No decoder fix or universal software-playback performance is claimed. Keep a
  reproducible sample and compare hardware/software decoding on the RG351MP.
- Before tagging 1.0: build the complete pinned image (not development overlays),
  test clean install and update/backup recovery, record startup/RAM/input/audio/
  launch-return regressions, and publish checksums plus known limitations.
- Emulator tests report launch survival/normal exit, not accuracy. GBA test 522
  is a known ROM-reported accuracy failure; review user-facing result wording
  and finish batch/delete acceptance.

## Agreed future additions — 8 November 2026

- **RetroRun FE messages:** implement a coordinated, lightweight notification
  system instead of overlapping corner panels. One transient card, separate
  persistent indicators, bounded/coalesced events and cached surfaces. Preserve
  emulation throughput; no decorative motion in the first implementation. See
  [source review and proposal](frontend-notification-proposal.md). Not implemented.
- **Cross-platform installer:** assess a guided macOS/Windows/Linux installer
  with model/display revision selection, stable GitHub image catalog, checksum,
  explicit SD erase confirmation, write verification and first-boot help. Prefer
  adapting a proven imaging engine over implementing raw disk writing. Target
  AmberELEC-supported RK3326 devices, with support claimed per tested board/panel,
  not simply shared SoC. Candidate models and release scope need validation;
  no installer or new device port has been implemented.
