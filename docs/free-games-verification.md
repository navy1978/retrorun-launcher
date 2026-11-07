# Free Games verification — 7 November 2026

Launcher branch: feature/free-games, based on aa61ac7. FREE GAMES is a nested Tools page; the four existing top-level tabs remain. Unrelated storage/standby work and experimental FE platform/video changes were excluded. No OS image, package pin update or branch merge was performed.

## Builds and tests

- Existing Linux native launcher, workers and frontend backend: PASS.
- RG351MP AArch64 Release launcher/workers/backend and GO2/SDL2 FE: PASS with the existing SDK; no dependency installation.
- macOS Release GUI/backend: PASS. System-service was disabled because this host lacks the project's existing libarchive requirement. Worker/download tests ran on Linux.
- gettext and git diff whitespace checks: PASS.
- Native complete suite: 135 tests in 555 seconds, 132 initially passed. Network diagnostics still used the old Tools wrap count; its navigation fixture was corrected and rerun separately. The remaining two failures are pre-existing on aa61ac7, described below. A new all-green complete run is not claimed.
- Final catalog/UI/install targeted tests: PASS, including indexed PNGs, proportional framing, metadata, optional artwork, first-game visibility before any supervised restart, cancellation and offline browsing. The last focused pair passed in 20.75 seconds.
- Portable native viewport and OpenAL prebuffer tests: PASS; the latter is included in FE make test.

Known baseline failures retained rather than masked:

- system-list-view expects enabling animations never to request redraw, but the accepted arrow accent can animate for 300ms. An independently compiled aa61ac7 test reproduces the same failure.
- system-artwork-coverage expects MAME runtime hash a27c2cb148014e22cc8c3d7849bd9997d64a4201c001ecd1e700d8dfc45d068a. Base and working PNG are both 9a030f011121c5ed88fa461c4f086668cfcba71443bd414a8f60addcbf068280. Neither that image nor its manifest was changed here.

## Catalog and installation evidence

The actual service refreshed the public GitHub feed over verified HTTPS, validated it and wrote its offline cache. Refresh did not download a game. Catalog revision 2026.11.07.2 declares fallback cover formats; metadata is maintained independently in navy1978/retrorun-free-games (adacd01).

The SDL integration test uses a local TLS server with original fixture bytes, not third-party game downloads. It explicitly downloads and verifies a game, checks installed metadata/image/source, opens its newly visible normal system before launch, invokes the configured fixture, verifies supervisor return, cancels a slow download and browses/filters offline. Test-only CA and disk-space injection do not change production TLS/statvfs.

Unit coverage includes malformed schema/JSON, checksums, direct/extract/keep modes, DOS core launch formats, archive traversal/links/bounds, missing required files, optional artwork, interrupted stages, no-clobber installation, reinstall/update preservation, unmanaged user folders and coarse-timestamp library invalidation.

Indexed artwork is converted to RGBA before scaling. Existing real system cover proportions take precedence over catalog fallback dimensions. Raw images are retained; framed opaque PNGs preserve the image ratio with bars rather than cropping/stretching. On the test RG351MP the installed NES cover is 355×512 (from a real NES reference), DOS is 384×512. Both were upgraded without downloading ROMs again; the NES PNG was visually inspected.

640×480 VM screenshots were inspected for catalog/details/license screens, offline fallback and Neon Blue/Green. The static Tools illustration, prompt and hashes are in assets/free-games-20261107; its runtime resource is resources/themes/default/tools/free-games/console.png. Existing cached theme recoloring is reused.

## DOS frontend fixes and physical check

RetroRun commit 3df7cbe on fix/n64-threaded-input includes three scoped fixes:

1. GET_VARIABLE rejects null data/key and clears unavailable values; DOSBox Pure queries internal options without exported keys. A core fixture reproduces the previous basic_string exception and passes with the guard.
2. Native Pixel Perfect falls back to contained scaling if a source cannot fit at 1×. The 768×528 DOS menu previously produced (-64,-24,768,528) on 640×480 and RGA rejected every frame. It now fits 640×440 at (0,20); ordinary integer scales and SDL behavior are preserved.
3. OpenAL starts when its prebuffer target is reached or every available buffer is queued. Four DOS batches of 629 frames held only 2516 frames against a 2646-frame target, so playback never started and the next submit waited two seconds. Pause/minimum-buffer behavior is preserved.

A physical RG351MP test with the user's Pixel Perfect runtime settings completed 300 core frames and 300 presented frames, exit 0, zero RGA failures, average audio callback 0.062ms. Benchmark mode skipped SRAM/save-state writes and used an isolated save directory. The initial shorter probe had produced only five frames and did not validate the changing menu; it was insufficient for that issue.

The user subsequently reached DOS Defender's joystick-required message. Automatic emulated joystick selection was explicitly deferred at the user's request; tentative override work was removed before build/commit. This remains a known limitation. The game's manual FE option is Control → Device type → First 2 Button Joystick, followed by Reset; this interaction was not confirmed in this phase. No automatic ROM-specific profile was introduced.

## Delivery limits

Source changes and matching binaries were deployed to the existing isolated test overlays with backups and the user's theme/configuration preserved. Interactive sustained gameplay, physical controller mapping for DOS, longer hardware memory/frame-time tests and future OS consolidation remain separate checks. Old installed game versions are deliberately retained for manual review; no automatic game updates or save migration occur.

See [free-games.md](free-games.md) for controls, schema, cache/state, limits, curated legal sources and adding games.
