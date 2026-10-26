# Roadmap — 1.0.0-rc.1 preparation

1. **Frontend/backend boundary and provenance cleanup.** The RC candidate separates
   portable policy/platform code into an independently packaged SDL-free backend;
   network/admin jobs retain their worker processes. History staging is a library
   operation. Validate the candidate on RG351MP before accepting this extraction.
   See [component boundaries](component-boundaries.md).
2. **Build a complete RC image.** Consolidate the exact tested GUI/backend/worker
   exports, runtime/core/media packages and licenses. No dependency on development
   overrides. Verify checksums, package closure and offline image structure.
3. **Clean-card and upgrade acceptance.** Boot/provisioning, GAMES, network,
   retained configurations, library refresh, core/system/ROM preferences,
   save-state core compatibility, scrape/account/manual/file/backup flows,
   audio/input/power and Media/EPG. Measure startup, RAM and return behavior.
4. **Second SD.** Inspect/reuse the established hardware storage mechanism;
   define migration/absence/removal behavior and test RG351MP explicitly. No
   automatic formatting. This remains OS policy, not GUI code.
5. **Release gates.** Document update/backup/recovery, verify source and license
   provenance and known limits. `1.0.0-rc.1` is not final `1.0.0`. A Git history
   reset is a separate destructive publication, with verified backups and explicit
   scope. It does not remove attribution obligations or existing public copies.

## Independent pending work

- ScreenScraper developer credentials and live service terms/limits validation;
  local manuals continue working independently.
- Spanish, French, Dutch, German and Portuguese translations, with English default.
- Remote rclone backup/restore integration and conflict policy; do not confuse it
  with already implemented local backup.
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
