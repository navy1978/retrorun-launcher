# Media V1

A native text-only **Tools → Media** browser, backed by the OS media modules and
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
| B | Stop and return to the same row |
| Left / Right | Seek −10 / +10 seconds |
| L1 / R1 | Seek −30 / +30 seconds |
| L2 / R2 | Seek −5 / +5 minutes |
| Up / Down | mpv volume + / − |

Seeking unavailable live content fails harmlessly. There is no playback overlay
in V1. EOF, player failure/crash and B all restore the launcher; failures show a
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
Sources/config/catalogs live in `<launcher-config>/media/`, normally
`/storage/.config/retrorun-launcher/media/`. Sources may contain credentials:
files are mode 0600 in private directories, but are not encrypted. A `.url`
placed on GAMES is user-readable like other files there; remove it manually after
import if desired. Neither logs nor visible playlist labels expose source URLs.

Bounds: 256 playlists, 512 examined import entries, 128 MiB source downloaded to disk, 8 KiB
line, 500,000 parsed entries, 96 MiB prepared catalog. Source files are parsed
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

The current RG351MP backend deliberately uses `--vo=drm` software output. The
available FFmpeg build has RKMPP/V4L2-M2M disabled: **hardware decoding is not
claimed**, and HD/HEVC performance is not guaranteed. A later decoder/output audit
is needed for high-resolution streams and before a production 1.0 release. This
inherited mpv/FFmpeg baseline is old and also needs a maintenance/security review.

For the current test SD, missing mpv/FFmpeg libraries are staged privately under
`/storage/.local/retrorun-media-20261025/mpv` (about 36 MiB), with a fixed loader
wrapper configured using `RETRORUN_MPV`. No system SDL/audio/emulator library is
replaced. A factory image uses `/usr/bin/mpv`; source export/pins/full-image
consolidation remains a separate release task.

## Validation

Unit/integration coverage includes malformed/100k M3U input, 10k persisted catalog,
local/remote import, relative URLs, cache reuse, refresh failure preservation,
private source settings, argv fidelity, IPC commands, failed child and socket
cleanup. A 640×480 SDL test checks group/paged navigation and identical menu pixels
after returning from a fake player. These do not establish actual video quality.

The explicit `media-handoff-probe` target was run on RG351MP with a generated local
six-second test video: child exit 0 and successful rendering with the retained SDL
resources after reacquiring DRM. HTTP/HLS decoding of another generated local test
stream was checked separately on the device with null video/audio output. The maintainer accepted the subsequent playback/navigation fixes. Full-HD
performance and channel-specific synchronization remain open; see the software
decoding limitation above.
No third-party stream or copyrighted media was downloaded for these tests.

## Explicitly deferred to V2

No playback overlay, position/property UI, audio-track/subtitle selection,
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
