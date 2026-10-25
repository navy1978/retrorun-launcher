# Lightweight XMLTV programme guide

In **Media → playlist → EPG settings**, enable EPG, enter an HTTP(S) URL or an
absolute local XMLTV path, and use **Refresh EPG**. Both plain XML and `.xml.gz`
work. The source is user-supplied; there are no provider-specific IDs or URLs.
A path can point to a file copied onto GAMES. The existing virtual keyboard is
used. No separate file-selection browser is added.

Channel rows append the current programme/time when available. **X: EPG** opens
current title, time, description and the next programme. A gold programme-progress
bar updates once per ten seconds. Missing guide data leaves normal playback
unchanged. START/SELECT playback controls retain their existing behavior. The
normal playback OSD now explicitly says **Player volume**: this is mpv's digital
volume, distinct from physical device mixer buttons. D-pad Up/Down changes channels.

## Boundaries and persistence

- `M3UParser` preserves `tvg-id`, `tvg-name`, `tvg-logo`, and `group-title`.
  Logos are metadata only: no logo downloads/textures are introduced.
- `RRMEDIA2` catalogs add the three tvg fields. The reader still accepts v1
  catalogs. Refresh a legacy playlist to obtain its original tvg identifiers;
  name-based matching can work before refresh.
- `EpgMatcher` tries exact ID, normalized tvg-name, then display name. Its last
  fallback ignores spacing/punctuation but preserves digits, plus signs and
  quality/region words. It does not use edit distance or remove HD/SD tags.
  Ambiguous names and duplicate IDs do not match. ASCII case folding is used;
  UTF-8 accents remain intact rather than being guessed/transliterated.
- `EpgXmltv` uses Expat with 64 KiB input blocks and zlib streaming decompression.
  Pugixml is the existing DOM parser and is unsuitable for retaining a full
  third-party guide. Expat is already packaged in the OS; the backend now
  explicitly depends on it and zlib. The SDL GUI depends on neither new API.
  The first pass indexes channel names/IDs, including programme IDs when optional
  channel records are absent. The second retains only matched programmes.
- Retention is current/future programmes starting within 48 hours, configured
  centrally by `epgRetentionSeconds`. Old programmes are discarded. The model
  stores schedules, not only two hard-coded slots, allowing later grid/search
  features without changing the provider/parser boundary.
- Timestamps use numeric XMLTV offsets, UTC/GMT/Z, or UTC when omitted, as defined
  by XMLTV. Minute/second precision is accepted; incomplete programme boundaries
  are skipped. Unknown named timezones are rejected. UTC seconds are stored;
  local display uses system `localtime_r`, including DST. Missing/invalid stops
  are skipped rather than guessed.
- Per-playlist attributes in the existing private `playlists.xml` are
  `epgEnabled`, `epgSource`, `epgRefreshRequired`. No URLs or programme text are
  logged. Source URLs may include credentials and are passed via stdin.
- The prepared guide is `<games>/media/.retrorun-cache/<config-id>/<playlist-id>.epg.xml`.
  A successful refresh uses a private temporary file, fsync and rename in the
  same directory. Failed download/decompression/parsing preserves the last cache,
  including when the user changes source. No full decompressed guide is saved.
- Opening a playlist checks the cache immediately; an enabled configured guide
  older than 24 hours refreshes in a separate on-demand `ServiceJob`. This uses
  the existing nonblocking child-process mechanism, with no resident daemon or
  animation/thread framework. An automatic failed attempt has a one-hour retry
  cooldown per opened-playlist session. A ten-second visible-Media tick also checks for the next daily refresh; there is no per-frame filesystem or network work.
  Manual refresh is always available. Source/enable changes apply through the OS
  service and only then update the UI. No guide is required to play a channel.
- Starting playback cancels any unfinished EPG job so guide parsing/download
  cannot compete with video decoding. A cancelled job leaves a marked download
  folder reclaimed at the next remote download. Successful cached data remains.
  A later playlist open can check/refresh again. The guide is currently shown in
  the browser/details, not in the mpv playback overlay.

## Limits and errors

The existing shared storage writer lock serializes configuration and cache
updates. Compressed/download input is limited to 128 MiB and each decompressed
XMLTV pass to 512 MiB. Channel metadata has an 8 MiB budget; retained programme
text 24 MiB, at most 20,000 matched channels / 100,000 programmes, and the cache
file 32 MiB. Descriptions are capped at 4 KiB on UTF-8 boundaries. The Linux
refresh worker has a 384 MiB address-space ceiling, separate from the launcher.
These are bounds, not claimed steady-state RAM use.

XML entity declarations are rejected, external DTD/entities are never fetched,
and XML nesting is bounded. Standard `DOCTYPE tv SYSTEM "xmltv.dtd"` files are
accepted without loading that DTD. Invalid XML/gzip, HTTP failures, empty or
unmatched guides, duplicate channel IDs and malformed timestamps never become a
new valid cache. GUI errors are generic; count/cache-age logs contain no URLs.

## Tests and deferred features

`EpgTests.cpp` covers ID/name/ambiguous/conservative matching, variant separation,
UTC offsets and DST, current/next/progress, local and gzip XMLTV, optional channel
blocks, malformed XML/gzip/entities, filtering and cache round trip.
`EpgServiceTests.py` covers source/enable persistence, remote gzip, cache reuse,
failed refresh/source change preservation, secret-free output and legacy catalogs.
`ApplicationMediaEpgTests.py` drives the real 640×480 setup/details/disable UI.
Existing media playback/menu/parser tests remain relevant.

Deferred: full grid, programme search, recording/catch-up/reminders, programme
artwork, multiple sources, language selection and broader legacy timezone aliases.
No iptv-org-specific logic is required; its standard XMLTV output follows the
same user-configured source path.

References checked:
- https://github.com/XMLTV/xmltv/blob/master/xmltv.dtd
- https://libexpat.github.io/doc/api/latest/

## Playback navigation

UP switches to the next entry and DOWN to the previous entry within the active
group (or All). Boundaries do not wrap. Switching uses mpv JSON IPC `loadfile`
with replacement, keeping the same process and private socket. Rapid requests
coalesce to the latest entry; buffering starts afresh for each stream. B returns
to the currently tuned entry, including its page. SELECT shows these controls.
The OSD says Player volume to distinguish mpv gain from physical device volume;
use the device volume buttons for the latter.
