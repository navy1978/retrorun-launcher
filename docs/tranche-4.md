# Tranche 4 — one combined acceptance pass

Implementation and combined RG351MP acceptance completed on 2026-10-23 after
the corrections below. Automated checks are distinct from maintainer gameplay/visual QA.
Factory alpha14 remains unchanged; a reversible service namespace supplies the
new launcher/backend/runtime/assets together. The clean-SD image consolidation
remains scheduled for tranche 5.

- [x] Native palette manifests, selection, atomic persistence and live colors.
- [x] Theme image/font/sound assets with per-file fallback and existing caches.
- [x] Shared typography/layout tokens, bounded validation and font/cache refresh.
- [x] Native Art Book Water adapter using the existing licensed source assets.
- [x] Independent automatic/manual states, explicit compatibility evidence and
  non-destructive legacy fallback; preserve existing user saves.
- [x] Activity screenshot/game association only with reliable runtime evidence.
- [x] Generic explicit local backup/export and local/HTTPS-manifest restore,
  validated temporary files and confirmation before replacing existing data.
- [x] One consolidated Linux/ARM/device candidate, regression checks and QA list.

Full EmulationStation theme compatibility, remote synchronization/rclone,
Save & Shutdown/Instant Play, commercial ROM/BIOS downloads, additional devices
and broad kernel optimization remain separate product work. The Art Book adapter
imports a documented native subset; it is not an ES theme interpreter.


## Combined acceptance checklist

1. Tools -> Settings -> Theme -> Native theme: try Default, High contrast and
   Art Book Water (Native); check Systems, Activity, Tools, game lists, Quick Info
   and return to Default. The applied gold check is independent of red focus.
2. Open a game with old saved slots: they should be Unverified, never silently
   loaded; Cancel returns to the same chooser. Start new game has no preview.
   With automatic save enabled, exit a session and reopen: Latest session is
   separate from manual slots 1–3 and includes its own preview/identity.
3. Capture a screenshot in RetroRun; Activity -> Screenshots should show its
   actual game filename. Older screenshots remain browsable without invented
   associations. Only one preview loads at a time.
4. Tools -> Backup & Restore: export a small owner-created folder to a different
   destination, inspect its manifest, restore one item or a folder, and verify
   the confirmation before replacing matching files. B cancels the helper.
5. If an owner-controlled HTTPS manifest is available, inspect and restore it;
   otherwise real TLS/error/cancellation paths are already covered by synthetic
   automated fixtures. No preset remote address or background download exists.
6. Check ordinary game launch/return, volume, standby, language, network/account
   settings and footer/navigation still behave normally.

- [x] Maintainer combined visual/gameplay acceptance on the physical console.

## Verification and limits

- Linux launcher: 81/81 tests passed (205.02 s); ARM launcher/core/system backend
  and GO2 runtime build passed. Runtime unit suite passed; OS suite 73/73 passed.
- Real HTTPS fixture, corruption/overwrite/path/symlink/manifest-change rejection,
  actual download cancellation and interrupted-stage cleanup passed.
- 64 MiB export peak RSS 11772 KiB on the Linux development VM; this is not an
  RG351MP battery, throughput or launcher-memory measurement.
- Actual RG351MP ARM backend export/inspect/restore smoke passed using owned
  scratch data. Installed processes/assets were checked; runtime config and
  launcher settings hashes were unchanged. The maintainer subsequently accepted
  the combined candidate and its follow-up corrections.
- 640x480 native screenshots inspected for custom font/palette, Art Book logos
  and backup dialogs. Physical-display acceptance was then supplied by the maintainer.
- See [native themes](native-themes.md), [state identity](state-compatibility.md)
  and [backup semantics/limits](backup-restore.md). Disc descriptors remain
  conservatively Unverified; restoration is atomic per file, not whole-tree.

Manuals and ScreenScraper are recorded for tranche 5, not implemented here.

## Post-acceptance corrections, 2026-10-23

Theme behavior and screenshot association were accepted by the maintainer.
Latest session is now the first row in the state chooser; manual slot order and
launch IDs remain unchanged. The manual SDK runtime overlay had omitted the
existing OS-only native RG351MP viewport patch: candidate builds now use the
prepared OS source, checked against its patched src/ tree before/after building.
This is a build-composition correction, not a forced NES aspect override.
Backup/export can target the same SD/root safely: reserved staging is excluded
at every depth, and the final bundle is absent until publication. Existing
bundles remain protected. Failures now emit sanitized operation/status logging.
The maintainer confirmed the corrected backup flow works. The original error
message was not recorded, so no more specific original-cause claim is made.

The maintainer's replacement sheets supply ten Activity/Tools illustrations,
including Backup & Restore. Common 640x640 RGBA canvases, downsize-only aspect
fit, deterministic crops and black-unmatte reconstruction retain the supplied
artwork without redrawing; source/manifest and importer are retained. Backup
also has a matching native menu-row icon.

Final follow-up checks: 11/11 focused launcher tests, 74/74 OS tests and ARM
GUI/backend/runtime builds passed. All ten supplied replacements were inspected
in native 640x480 previews and accepted on the console by the maintainer.
