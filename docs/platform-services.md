# On-demand launcher services

The SDL UI owns presentation/input. Network authentication, ALSA mixer access,
search indexing and session completion live in independent executables, built
with standalone CMake entry points under `components/`. No new daemon is added.
GUI-only builds can disable `RETRORUN_BUILD_LIBRARY_SERVICE` and
`RETRORUN_BUILD_SYSTEM_SERVICE`; deploy the matching helper executables beside
`retrorun-launcher`. Existing scraper/core-profile services remain independent.

## Platform backend

`retrorun-system-service` links pugixml, libdbus and ALSA on Linux. It calls the
existing ConnMan service, reusing its persistence and authentication. It does
not implement a Wi-Fi stack, modify network files or scan while closed. On
macOS the same executable returns a structured unavailable response, allowing
portable GUI development without linking Linux libraries into SDL code.

Operations are `wifi-status`, `wifi-scan`, `wifi-power --enabled true|false`,
`wifi-connect --service OBJECT_PATH`, `wifi-disconnect --service OBJECT_PATH`,
`volume-status` and `volume-set --percent 0..100`, each preceded by `--operation`.
The result is bounded XML (`systemResult`); failure includes an `error` attribute
and a nonzero exit status. Service object paths must belong to current ConnMan
Wi-Fi services. A transient D-Bus agent receives a password through stdin only;
ConnMan owns remembered credentials. The launcher does not store a plaintext
password. Initial support is open/personal Wi-Fi; enterprise/captive browser
flows and hidden-SSID entry are not implemented. Radio changes may interrupt an
SSH connection, so integration tests use a private D-Bus ConnMan fixture.

Audio diagnostics explicitly requested by the user work independently of UI
sound preferences. A short low-amplitude faded 440 Hz SDL tone tests left,
right or stereo. Its device exists only during playback, and normal UI audio
ownership is restored afterward. Hardware without the requested control reports
unavailability rather than a made-up state. Controller diagnostics borrow the
existing SDL controller. Hold B to leave; keyboard Escape exits immediately.

## Library backend

`retrorun-library-service --operation search --systems FILE --cache DIRECTORY
--query TEXT --refresh true|false` reuses GameLibrary/RomScanner and their metadata
and persistent caches. The first requested search prepares a compact index;
startup does not build it. Further queries read that index without rescanning
ROM directories. Configuration identity changes invalidate the index. After
copying/removing games or scraping, refresh explicitly with X in results; normal
launcher refresh also marks the index dirty. No filesystem work occurs per frame.

The disposable index is bounded to 50,000 games / 16 MiB and atomically replaced.
Results include title, system and original path; at most 100 rows are returned,
with the full match count shown. Text tokens match across a title. Initial
case-insensitive matching covers ASCII; other Unicode text matches literally.
The UI validates the selected result against the normal current library and
reuses the existing BIOS/profile/game launch path. Removed games cannot be
launched merely because an old search result remains cached.

`ServiceJob` owns the child, nonblocking stdout pipe, reply size bound and
cancellation/deadline. It creates no worker thread. Text entry is a shared SDL
modal for search/passwords; its controller buttons cannot reach the underlying
screen. Opening/closing it preserves the existing navigation context.

## Activity

Continue Playing presents the last available game through the normal launch
pipeline; configured RetroRun autoload behavior remains authoritative. This is
not forced suspend/state restoration. Screenshots retain the existing lazy
loading strategy. RetroAchievements progress is not invented: an actual runtime
feed and compatible save-state browsing remain pending.

Recent activity keeps its backward-compatible bounded XML. New session records
track an optional last duration, recorded total duration and outcome. The libc
supervisor measures monotonic elapsed time after successful exec and calls the
library helper once on exit. No duration worker runs during gameplay. Completion
requires the exact system/ROM/start timestamp and a pending marker, making retries
idempotent. Failed exec never counts as a launch. Session time includes pauses
and emulator menus; it is not active-input/playtime measurement. Old records
without timing stay unknown. Termination/power loss may leave a pending session
without a duration; no fictional time is added. Completion is bounded so metadata
recording cannot hold launcher return indefinitely.

## Verification

Linux dummy SDL tests exercise the actual GUI, controller text entry, modal
ownership and cross-system search with synthetic ROM names. A private ConnMan
D-Bus fixture tests real libdbus calls without affecting the host network.
Diagnostic audio tests check temporary device ownership even when UI audio is
OFF. RG351MP build and actual read-only backend queries are separate from physical
controller/audio/Wi-Fi mutation acceptance. See `checklist.md` for the pending
maintainer checks.

## Resume audit follow-up

The pinned RetroRun56fddba has three manual slots. Slot1 shares the autosave/
autoload file, while Slots2/3 use distinct suffixes. Autoload does not choose the
newest timestamp among slots. A future true latest-session resume needs a separate
state identity and a migration/compatibility policy, preserving existing slots.
The current Continue Playing entry remains a last-game launch shortcut. The
actual launcher CLI now accepts its `continue` return origin as well.


## RetroAchievements account settings

Tools -> Settings -> RetroAchievements uses the existing masked SDL keyboard and
on-demand `retrorun-system-service`; the UI never edits RetroRun configuration.
`achievements-status`, `achievements-login`, `achievements-enable` and
`achievements-logout` operate on the shared configured RetroRun file. Credentials
travel in bounded XML over stdin, never argv, temporary files or launcher XML.
Authentication uses the existing rcheevos account API request/parser subset and
libcurl HTTPS POST with normal certificate verification and bounded time/response.
No achievements runtime is added to the launcher or account helper.

The same screen exposes **Encore mode** (ON/OFF). The
`achievements-encore --enabled true|false` operation atomically updates only
`retrorun_achievements_encore` in the shared RetroRun configuration. Missing
values default to OFF. The UI uses the returned persisted value, with gold for
ON and a neutral OFF value independent of focus. RetroRun already reads this
setting when initializing its achievements client; changes apply to the next
game launch and allow earned achievements to trigger again.

Only successful authentication atomically writes `retrorun_achievements_username`,
`retrorun_achievements_token`, empty `retrorun_achievements_password` and enabled=true.
The file is private0600. Failed login leaves the prior account unchanged; unrelated
settings/comments survive and a concurrent configuration change rejects the save.
Status returns only enabled/configured/encore/username; token/password never return to
SDL. Toggle preserves the account; confirmed sign-out clears credentials. No
background login or credential polling occurs.

Inspected AmberELEC's ES account validation and retrorun-config-sync token mapping,
and RetroRun's token-first login/password-to-token persistence. Tests use synthetic
credentials, injected authentication and a fake IPC service. Real account credentials are entered on the console, never stored in project
fixtures or source. Read-only RG351MP verification of account progress, trophy
status and a badge download passed using the configured personal token.


## RetroAchievements Activity without another API key

Activity reuses the user's existing Connect token via the on-demand OS service.
Settings need only username/password sign-in, Enabled, Encore mode and Sign out;
there is no Web API Key entry or shared integration credential. Passwords are
exchanged for the same private token used by RetroRun.

The service reads `allprogress` in batches of four console protocol IDs, then
fetches titles only for games with recorded unlocks. **Load more systems** advances
through the console list (IDs/names from the same vendored rcheevos version).
This list is independent of ROMs on the SD card. The Connect response does not
identify played games with zero unlocks; those are intentionally not claimed as
part of a complete played-history feed. It does not expose last-play timestamps.

Selecting a game performs read-only `patch` and normal/Hardcore `unlocks` queries.
Only official achievement descriptions, points and badge names enter the cache;
trigger definitions are discarded. Both earned and still-locked achievements
are shown, with gold earned values, explicit Locked/Unlocked captions and the
corresponding normal/locked badge. No session is started, no ping is sent and no
achievement is awarded by the launcher/service. Runtime handling remains in
RetroRun.

Requests use HTTPS POST with the user's token in the body, a descriptive
User-Agent, certificate verification and bounded responses/timeouts. Credentials
never enter UI replies, argv, URLs or progress caches. Per-account XML metadata
has a five-minute freshness window and offline fallback. Badges are fetched only
for the focused trophy after a short debounce and cached as PNGs. No queries run
during normal launcher startup. The UI only consumes structured service replies.


Achievement previews use the shared cached text components: title at native menu
size, a stable aspect-fit badge area, a separate state caption and a wrapped
secondary-font description. The description scrolls vertically only when it
exceeds its viewport. Global single-line labels crop/scroll native glyphs rather
than scaling long strings. Deadline-based text repainting pauses with static
content and ignores covered screens; no new OS queries or asset loads are added.


When Activity has no configured account it offers Configure/Cancel (Cancel by
default). Configure opens the existing Tools/Settings account interface, with
sign-in focused; successful login returns to Activity. Abandoning setup returns
to the Activity collection. A typed auth-required service result distinguishes
expired tokens from network failure. Expired authentication is not disguised as
offline cached success; ordinary offline progress still uses its cache. No
account reset or logout is performed by these prompts.

Diagnostics queues a 440 Hz, 16-bit tone for one second, with a peak of 12000
and 10 ms fades, eight times the earlier peak of 1500. This affects only the explicitly requested
diagnostic tone; current system mixer values and other audio are preserved.
