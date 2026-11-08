# Roadmap — 1.0.0-rc.1 preparation

## Current status — 8 November 2026

This status supersedes historical pending items below. The factory image and
clean first boot were built and accepted; the old full-OS card in SD2 boot
regression was fixed and physically accepted. Short Power suspend/wake and long
clean shutdown are implemented and accepted in the launcher. Free Games, Demo
Scene downloads, Extra navigation, battery diagnostics and the revised artwork
are implemented and accepted. Normal two-card browsing is implemented.

Remaining priorities:

1. Incorporate the latest accepted launcher revision into a future pinned OS
   component export/image, then verify clean-install and upgrade/recovery paths.
   The existing factory image predates this artwork/catalog refinement. Do not
   confuse the installed test overlay with a new factory image.
2. Complete targeted hardware acceptance: suspend/resume during software and GL
   games, extended sleep/battery drain, blank-SD2 preparation and additional foreign
   filesystem/layout cases. No destructive tests without identifying the test card.
3. Investigate long-session N64 memory growth; the accepted ReARMed/Rice default
   and alternative Next threaded-input fix do not establish that it is solved.
4. Finish Emulator Test Suite download/run-all/delete hardware acceptance and
   quantitative cold/warm UI, boot, launch-return, RAM and power measurements.
5. Complete optional external BIOS/manual import workflows, authenticated rclone
   validation, translation review and release documentation/update recovery gates.

Save & Shutdown / Instant Play and richer Media controls remain future work.
RKMPP H.264 corruption remains explicitly deferred until after the first release.
System alphabetical ordering was recommended, but has not been implemented.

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
- **Post-1.0: RKMPP H.264 corruption.** Some videos show visible macroblocks
  with both `rkmpp` and `rkmpp-copy`. The same video was clean with software
  decoding, but too slow. Investigate compatible MPP/FFmpeg updates after the
  first release, as explicitly agreed; no fix is claimed. Keep hardware decoding
  for performance and document this known limitation in release notes.
- Before tagging 1.0: build the complete pinned image (not development overlays),
  test clean install and update/backup recovery, record startup/RAM/input/audio/
  launch-return regressions, and publish checksums plus known limitations.
- Emulator tests report launch survival/normal exit, not accuracy. GBA test 522
  is a known ROM-reported accuracy failure; review user-facing result wording
  and finish batch/delete acceptance.
