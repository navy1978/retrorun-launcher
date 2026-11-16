# Media V1

A native text-only **X-TRA → Media** browser, backed by the OS media modules and
external mpv. No additional global tab or controller mapping is introduced.

## Using playlists / transferring long addresses from a PC

Open Media once to create **GAMES/media**. Copy either:

- `My TV.m3u` / `.m3u8`: a playlist, with relative local paths resolved against
  its original directory; or
- `My TV.url`: a UTF-8 text file containing the complete HTTP/HTTPS playlist URL
  on one line. Standard `[InternetShortcut]` plus `URL=...` is also accepted.

Use existing Wi-Fi file sharing or insert the SD into a computer. No new server,
account, port or keyboard is required. Then choose **Import from PC**, B to browse
files, and select the file to import. Its filename becomes the playlist label.
Alternatively choose **Add playlist URL / path** with the existing virtual keyboard.
The `.url` import supports longer addresses than the keyboard's 1024-byte limit.

Imported remote playlists are fetched once. Opening Media or a playlist uses the
prepared local catalog without a network request or reparsing the original M3U.
**Refresh playlist** is explicit; a failed refresh preserves the previous cache.
Local sources are also cached: refresh after editing their contents. Removing a
playlist removes its configuration/cache, never the original file or streams.
There are no supplied playlists or content catalogs.

## Browser and controls

Playlists → Open playlist → All / Groups → entries. A opens/plays, B returns.
L1/R1 changes the bounded 25-entry catalog page; Up/Down uses the existing list
navigation/repeat. The currently selected entry, group and page remain intact
when playback exits. Only the current page is materialized as menu rows.

During playback the launcher owns the existing SDL logical controller mapping:

| Button | Action |
| --- | --- |
| A | Pause / resume |
| B | Close an open panel, otherwise stop and return to the same row |
| Left / Right | Seek −10 / +10 seconds |
| L1 / R1 | Seek −30 / +30 seconds |
| L2 / R2 | Seek −5 / +5 minutes |
| Up / Down | Next / previous entry in current list (no wrap) |
| Y | Cycle video aspect: Auto → 16:9 → 4:3 → Auto |
| START | Show channel information for five seconds; playback continues |
| X | Open EPG details for the current channel |
| SELECT | Toggle the controls guide and labelled battery status |
| SELECT + B | Toggle playback statistics |
| R3 + volume | Adjust brightness using the existing system shortcut |

Seeking unavailable live content fails harmlessly. EOF, player failure/crash and B all restore the launcher; failures show a
short native error. No player URLs or raw player output are logged.

## Architecture / storage

`components/system-service/media/` contains SDL-free modules:

- `M3UParser`: tolerant bounded BOM/CRLF/Unicode/EXTINF/group parsing, interned
  groups and shared entry indices. Live/VOD remains Unknown without evidence.
- `MediaStore`: service operations `media-list/add/import/open/refresh/remove`;
  bounded curl fetches, URL/path policy, relative resolution, atomic private
  configuration/catalog writes. The UI never performs HTTP requests.
- `MediaCatalog`: bounded immutable catalog reader shared with the UI. Catalogs
  contain resolved entry URLs; they are loaded once when opening a playlist.
- `MediaPlayer` / `MpvExternalPlayer`: replaceable process/JSON-IPC boundary,
  safe argv spawn with `--` before the source, private `mkdtemp` socket, bounded
  IPC, child status/cleanup, pause/seek/volume commands.

`ApplicationMedia.cpp` handles existing menus/input and the display/audio handoff.
Playlist registration and source configuration remain in `<launcher-config>/media/`,
normally `/storage/.config/retrorun-launcher/media/`. Download work files and
prepared catalogs live on the selected GAMES partition in
`<games>/media/.retrorun-cache/<config-id>/`. Sources/catalogs may contain stream
credentials; no credentials or stream URLs are logged. Files use private modes
where supported by the filesystem. exFAT does not enforce Unix permissions.

Existing catalogs in the configuration partition remain readable offline. A
successful explicit refresh writes the replacement into GAMES before deleting
the legacy catalog; failures preserve it. Work folders have a checked ownership
marker and are reclaimed after cancellation on the next remote import/refresh,
under the common OS writer lock. Unrelated similarly named folders are retained.
Download size and insufficient storage now produce separate errors.

Bounds: 256 playlists, 512 examined import entries, 128 MiB source downloaded to disk, 64 KiB metadata lines, 8 KiB stream URLs, 500,000 parsed entries, 96 MiB prepared catalog. Source files are parsed
line by line and discarded; only entry names/URLs/groups enter the catalog. Remote fetch is asynchronous via
the existing cancellable service job, with a 300-second curl timeout. No per-frame
filesystem access, decoding, parsing, font rasterization or texture creation is
added. No new HTTP/JSON/GUI dependency is introduced.

## Player and OS integration

The inherited OS mpv recipe builds pinned mpv 0.35.0 (commit
`05bc366d18c72e94ee07448e2cfa28102e9c0766`) against existing FFmpeg 4.4.1.
Gamepad input in mpv is disabled: the launcher sends JSON IPC commands instead.
Lua/JavaScript, libarchive, libavdevice, LCMS and several optional outputs are
disabled. This mpv revision requires libass even without subtitle UI. Direct
runtime dependencies include FFmpeg, ALSA, libdrm, SDL2 and libass; existing
transitive dependencies are reused. The virtual OS package now requires mpv.
No webview, libmpv embedding or custom decoder is added.

The GCC 15 build uses `-fzero-init-padding-bits=unions`, preserving this revision's
option-union initialization assumptions; see the official GCC 15 changes page.
The recipe also supplies target rpath-link flags, not embedded developer paths.
The launcher-only CMake build remains independent of the service/network targets.

On KMSDRM, real channel-stop QA exposed black return screens with retained scanout
buffers. Media therefore reuses the existing game-launch video handoff: destroy
renderer/window, release only SDL VIDEO, then recreate them after playback. Browser
models, menu selection/group/page, fonts and controller subsystem remain alive;
renderer textures are rebuilt lazily. Desktop backends still hide/show without
teardown. mpv receives a graceful JSON quit before bounded TERM/KILL escalation.
The launcher does not draw or poll services while playback is active. Background
controller input and UI audio are restored on return. Two real RG351MP B-exit
cycles restored identical pre-present menu pixels at 640x480. Capturing after
SDL_RenderPresent is undefined on KMS triple buffers; QA snapshots now use an
opt-in test-only before-present capture.

The RG351MP candidate now uses `--vo=gpu --gpu-context=drm --hwdec=rkmpp`.
The OS enables FFmpeg RKMPP/libdrm for **RG351MP only** and reuses the existing
Rockchip MPP package, including the vendor 4.4 `/dev/vpu_service` interface.
A small mpv patch treats modern GBM modifier entry points as optional; legacy
Mali uses the existing non-modifier surface path. No kernel, Mali, SDL or emulator
library is replaced. Unsupported codecs retain mpv's software decoder fallback.
An explicit `RETRORUN_MPV_SOFTWARE=1` compatibility switch retains the previous
plain DRM output for recovery; it does not support the new OSD.

`MediaOverlay` is an SDL-free presentation/state helper. The external player
observes `cache-buffering-state`, `paused-for-cache`, `pause`, `width`, `height`
and `hwdec-current` through JSON IPC, parsed using the existing vendored MIT
JSON parser. No new library dependency is introduced. The OSD uses `osd-overlay`
ASS events on mpv's own video output, avoiding concurrent SDL/KMS ownership.
The normal bar shows the channel title and available resolution, FPS, HW/SW,
codec and player volume. It appears automatically at start and for five seconds
after START without pausing playback. SELECT toggles a persistent eight-control
guide; only this guide shows the explicitly labelled battery status and bar.
START also closes the guide. B always exits playback, including from the guide.
Battery sysfs is sampled every ten seconds during playback. Theme colors
are passed from the launcher, including the exact existing Favorites gold.
Only a reported decoder is labelled HW/SW; unavailable battery/dimensions are
omitted. Long titles scroll without shrinking; untrusted title text is escaped
for both ASS and JSON.

Connecting/buffering keeps a compact panel visible. A genuine buffer percentage
is shown only when mpv supplies it; otherwise a small indeterminate bar is used.
The percentage means buffer fill until playback/resume, **not completion of a
live-stream download**. Pause keeps information visible. Unchanged OSD commands
are not resent; the launcher retains the existing 40 ms input pump and performs
no video rendering while mpv owns the display.

The inherited mpv/FFmpeg baseline remains old and needs a maintenance/security
review before production 1.0. Test-SD binaries/libraries are staged privately;
factory source exports, package pins and a full image remain a separate release
step. Retain the previous private player wrapper for rollback.

## Validation

Unit/integration coverage includes malformed/100k M3U input, 10k persisted catalog,
local/remote import, relative URLs, cache reuse, refresh failure preservation,
private source settings, argv fidelity, IPC commands, failed child and socket
cleanup. A 640×480 SDL test checks group/paged navigation and identical menu pixels
after returning from a fake player. These do not establish actual video quality.

The explicit `media-handoff-probe` target was run on RG351MP with a generated local
six-second test video: child exit 0 and successful rendering with the retained SDL
resources after reacquiring DRM. HTTP/HLS decoding of another generated local test
stream was checked separately on the device with null video/audio output. The maintainer accepted the subsequent playback/navigation fixes. Channel-specific performance and synchronization still require real-stream
hardware testing; the generated clip does not prove every codec/profile is supported.
No third-party stream or copyrighted media was downloaded for these tests.

## Explicitly deferred to V2

No timeline/position UI, audio-track/subtitle selection,
channel switching during playback, media favorites/history/resume, EPG/XMLTV,
logos/posters/thumbnails or libmpv embedding. Keep interfaces extensible without
implementing these features in V1. Existing game favorites/activity are unrelated.

## Large-playlist and idle regression fix (2026-10-25)

A user-provided 62,321,493-byte playlist exceeded the original 16 MiB limit. The
file-backed streaming parser imported 232,097 entries on RG351MP; sampled backend
peak RSS was 96,236 KiB (sampling, not a guaranteed upper bound). No source URL or
playlist contents were copied into reports/repositories. Disk/source/cache bounds
and free-space checks remain enforced. A source transfer reports byte progress.

IdleTimer rejects an activity timestamp slightly newer than the frame's captured
time, preventing unsigned subtraction from immediately triggering display sleep
during download updates. Active service jobs also keep the normal timeout reset.

## Hardware acceleration / status validation

On RG351MP kernel 4.4.189, the MPP decoder test decoded 150 generated H.264
1920×1080 frames successfully. The complete GPU/ALSA player then reported
`Using hardware decoding (rkmpp)` and `VO: [gpu] 1920x1080 drm_prime[nv12]`,
exiting normally. These are generated fixtures, not third-party streams.
Overlay unit tests cover real/unknown buffering, START recall/SELECT guide, actual decoder,
unknown/critical/charging battery, ASS/JSON escaping and malformed events.

A generated HTTP fixture delayed its response by five seconds. EGL readback at
640×480 confirmed that the Connecting panel, channel title and moving
indeterminate bar are visible before any video frame arrives. mpv's screenshot
command itself requires a video frame, so this test used a temporary test-only
EGL capture hook; no capture hook is shipped with the player. Two final native
KMS B-exit cycles restored identical before/after/second-after menu images.

## Adaptive network buffering

HTTP(S) entries start with a **2-second** reserve and a 10-second readahead
request. `AdaptiveBuffer` consumes the existing mpv IPC events; no file/network
operations, per-frame image work, extra threads or dependencies are added.

- A genuine cache underrun after playback starts raises the recovery reserve
  from 2 → 4 → 8 → 12 seconds. Duplicate notifications, initial buffering,
  user pause and seeking do not count as network failures.
- Fresh, persistently low cache duration increases prefetch without forcing
  playback to pause. mpv warns that this duration is approximate, so it never
  alone raises the resume threshold or invents a bandwidth measurement.
- After 45 seconds of stable playing time, the recovery target decreases by
  2 seconds toward the minimum. Paused/buffering/seeking time does not count;
  large clock jumps are clamped. Reducing a target does not skip video or
  accelerate playback to erase an already accumulated live delay.
- Readahead follows the recovery target, bounded to 10–30 seconds. Compressed
  packet limits remain **96 MiB forward + 4 MiB backward initially**; these are queue limits,
  not total player/decoder RAM. mpv may resume earlier at EOF or the byte cap.
- Each newly opened stream starts fresh. Local files retain 16 MiB / 4 MiB
  without forced prebuffer or adaptation.

The policy changes only `cache-pause-wait` and `cache-secs` through `set_property`,
when a target changes. Hardware decoding, audio, controls and playlist URLs are
unchanged. `MpvEvent` centralizes bounded JSON scalar parsing for policy and OSD;
unavailable/non-finite/unsupported telemetry is ignored. No authenticated URLs
or raw player events are logged.

This applies the distinction between startup and recovery used by
[Media3/ExoPlayer load control](https://developer.android.com/reference/androidx/media3/exoplayer/DefaultLoadControl),
and the cautious increase / slow recovery principle described in its
[live-stream control](https://developer.android.com/media/media3/exoplayer/live-streaming).
Our thresholds/controller are specific to this constrained mpv frontend; they
are not ExoPlayer code. We do not implement bitrate/rendition selection, playback
speed changes or live-edge seeks. See also
[mpv cache controls](https://mpv.io/manual/stable/#cache).

A buffer absorbs short delivery gaps; it cannot create bandwidth if a provider
sends less data than playback consumes. The previous fixed 8-second policy
improved the generated jitter test (two stalls → zero) but delayed healthy live
sources unnecessarily. It remains available in the prior test-SD candidate for
rollback. The adaptive controller has focused tests for startup/recovery, decay,
stale telemetry, reset, duplicate events, seeks/pauses and bounded output.

The packaged ARM mpv was tested with the production controller through JSON IPC
against generated MPEG-TS on both steady, paced HTTP delivery and burst delivery
with two four-second gaps. Steady source: fixed 8-second reserve started at
9.039 seconds, adaptive at 2.813 seconds; neither rebuffered. Bursty source:
original defaults rebuffered twice, adaptive once and raised recovery from 2 to
4 seconds, fixed 8-second policy zero times but started later. This deliberately
trades an occasional learning interruption for faster normal startup. Actual
mpv property observations confirmed the changed targets, with no IPC errors.
The tests use null outputs and fixture-only reduced probing; they do not prove
performance of external channels. Unit tests additionally exercise gradual
decay and initialization event ordering before actual playback advances.

## Playback information and controls guide

The ordinary information bar contains no battery percentage. Volume is explicitly
labelled; actual cache percentage remains attached to Connecting/Buffering. FPS,
codec, volume/mute are observed from mpv, never guessed. SELECT shows all existing
A/B, D-Pad, shoulder/trigger, START and SELECT actions with a labelled Battery
value (or Unavailable) and charging status. The guide remains visible while
reading and survives pause/buffer events; SELECT closes it, START returns to the
normal bar, and B retains its direct return-to-list behavior. The existing
controller mapping is used; keyboard F1/START and F2-or-Tab/SELECT mirror it.
All labels use existing gettext catalogs and theme colors. Neither information
button sends a pause command or changes the adaptive buffer policy.

### Playlist compatibility audit (2026-10-25)

Compared the upstream VLC M3U importer, Kodi IPTV Simple PlaylistLoader and mpv
playlist demuxer. RetroRun now accepts persistent `#EXTGRP:` grouping (empty value
resets it), per-entry `group-title` overrides, `tvg-name` fallback for an empty
EXTINF title, and case-insensitive directive/attribute names. Apostrophes in
unquoted attributes do not consume the title comma. Metadata lines may be up to
64 KiB; playback URLs remain bounded at 8 KiB. Skipped/malformed lines produce a
count-only warning after import/refresh, without logging stream addresses.
`EXT-X-PLAYLIST-TYPE` alone is not enough to identify a channel list as HLS;
actual HLS-specific directives still hand the manifest to mpv.

Groups and entries use 25-item pages with visible previous/next actions and page
counts; L1/R1 paging remains available. Existing prepared catalogs are preserved:
use **Refresh playlist** to apply parser improvements to an existing import.
No automatic provider requests are made when browsing.

This is not full feature parity: UTF-16/legacy charset conversion, membership in
multiple semicolon-separated groups, Kodi inputstream/DRM properties and VLC
per-channel playback options are not implemented. Unknown comment directives are
ignored; no playlist option is executed. Existing bounds (128 MiB input,
500,000 imported entries, 96 MiB prepared catalog) remain explicit import errors,
not silent truncation. No duplicate-channel filtering is performed.

References inspected:
- https://github.com/videolan/vlc/blob/master/modules/demux/playlist/m3u.c
- https://github.com/kodi-pvr/pvr.iptvsimple/blob/Piers/src/iptvsimple/PlaylistLoader.cpp
- https://github.com/mpv-player/mpv/blob/master/demux/demux_playlist.c

Optional XMLTV/gzip EPG settings, cache/matching behavior and controls are described
in [media-epg.md](media-epg.md). IPTV playback remains independent of the guide.

### Playback aspect ratio

X changes mpv `video-aspect-override` through JSON IPC; Auto is the actual mpv
default `-1`, not `0`/`no` (which would force square pixels). The current value
is displayed only after the observed mpv property changes. SELECT includes X.
The setting applies to the current playback session, survives channel changes,
and returns to Auto on a new player session. No game/core settings are modified.

See [playback controls](media-playback-controls.md) for the current panel and shortcut behavior.
