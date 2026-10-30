# Playlist country guides and matching

The existing OS media worker owns provider selection, network, XMLTV parsing,
matching and cache publication. The SDL launcher only requests operations and
presents the prepared guide. There are no new dependencies, daemons or startup
network requests. Expat and zlib stream plain XML/gzip in two bounded passes;
pugixml reads/writes the small retained cache. Existing M3U metadata and binary
catalog formats are unchanged.

## Configuration and UI

Media → playlist → EPG settings exposes Country, Source, Refresh, Last Update,
Channels Matched and Daily update. Country is selected independently for each
playlist. Supported countries: Belgium, Italy, France, Germany, Spain, United
Kingdom, Netherlands, Switzerland, Austria and Portugal.

The existing `config/media/playlists.xml` playlist attributes store
`epgCountry`, `epgProvider` (default `auto`), `epgSource` (custom), `epgEnabled`
and refresh invalidation. Existing custom/local files, playlist-declared guides
and curated source IDs remain compatible. Selecting a country explicitly
switches to Auto; selecting a custom source overrides Auto without losing the
country used for name matching.

## Providers and policy

All URL routing is centralized in `media/EpgSources.h`. Auto tries
IPTV-EPG.org, EPGShare01 where a verified country endpoint is known, then
FreeEPG. Each candidate must pass the complete parser and contain relevant,
current programmes before it can replace the previous guide. Network attempts
are bounded to 60 seconds per candidate; failure leaves playback available.

Sources reviewed October 29–30, 2026:

* https://iptv-epg.org/guides explicitly offers country XMLTV URLs for IPTV
  players; https://iptv-epg.org/help describes integration by channel ID.
* https://epgshare01.online/ and its `/epgshare01/` index advertise free guides
  for legal use. Preserve the actually listed BE2/IT1/FR1/DE1 mappings rather
  than guessing suffixes for other countries. The Italian endpoint returned
  HTTP 403 from the development network; Auto continues to another provider.
* https://free-epg.de/docs and https://free-epg.de/countries document player
  integration and `/api/epg/<country>.xml.gz`. A downloaded Italian feed parsed
  successfully but contained historical entries: HTTP success is deliberately
  not treated as freshness proof.

These sites advertise direct player use; this is not a claim of a blanket
copyright license for their listings or guaranteed availability. No guide data
is redistributed in the repository/image. Before a public release, recheck
provider terms/endpoints and confirm any automated-client restrictions with
maintainers if their policy changes. Removing a provider requires changing only
the centralized routing. Custom XMLTV remains available independently.

## Cache and validation

Reuse GAMES/media/.retrorun-cache/<configuration identity>/, never the small
system partition. Country/provider caches are keyed by playlist ID, validated
country and hashed provider ID; returning to a country reuses its fresh cache.
Legacy/custom cache filenames remain compatible. Different playlists currently
have separate reduced caches, even for the same country (no shared raw feed).
Refresh is daily with the existing bounded retry policy; failures retain the
previous file. Network staging is private and cleaned up. The prepared XML is
written to a temporary file, synced and atomically renamed only after parsing.

Require `<tv>`, channel declarations, programmes, valid timestamps and at least
one relevant programme in the current/next 48 hours. Expired entries are
excluded; programme durations exceeding seven days are rejected. Empty,
malformed, entity-bearing and corrupt gzip data cannot replace a cache.
External entities/resources are disabled. Existing limits include 512 MiB
streamed input, 8 MiB channel metadata, 24 MiB retained programme text, bounded
record counts, depth and field lengths. A provider with no relevant programmes
falls through to the next Auto candidate.

## Matcher

`ChannelNameNormalizer` and `EpgMatcher` live in the backend, separate from XML
callbacks. Indexes are built once, never during rendering. Priority:

1. Exact `tvg-id` (duplicate XMLTV IDs fail closed).
2. `tvg-name`, then display name: exact case/space-normalized name,
   canonical name, country-specific alias.
3. Conservative indexed fuzzy matching, only with a shared word of at least
   three characters. Maximum 256 candidates, names at most 160 bytes.

Normalization folds common Latin accents, punctuation and letter/digit spacing;
retains `+` and identity numbers; strips obvious quality suffixes; and removes
only explicitly delimited prefixes/suffixes of the configured country.
Bare 720/1080 are preserved when they are the only identity number.
Italian aliases are deliberately limited to Rai Uno/Due/Tre.

Confidence: ID/exact 1.0, normalized .98, alias .95. Fuzzy uses normalized edit
distance with a .90 minimum and .06 best/runner-up margin. Numeric sequences
and plus variants must agree. Duplicate canonical/alias names are ambiguous;
never pick an arbitrary station. `resolve(entry, manualId)` prepares a manual
mapping hook; persistence/editor for overrides are intentionally not exposed.

The prepared cache stores bindings and original/matched channel counts. An
opt-in `RETRORUN_EPG_MATCH_DEBUG` worker environment variable logs method,
confidence and ambiguity (never stream URLs/credentials). Existing rendering
uses cheap binding lookups. Logos/group metadata remain available but are not
used as unreliable identity evidence.

## Verification and limitations

Tests cover required Italian variants, numeric negatives, duplicate IDs/names,
quality ambiguity, strict fuzzy ambiguity, Latin accents, country qualifiers,
manual override hook, a 10,000-channel index, provider fallback, XML/gzip,
malformed/stale/entity input, timezone/DST, cache preservation, per-playlist
settings, custom-source compatibility and the actual 640×480 UI flow.

No machine-learning dependency or substring matching. Fuzzy intentionally misses
some abbreviations; no guide is preferable to the wrong one. Full Unicode
normalization, shared raw country caches, manual mapping UI and a full TV grid
remain outside this change. Hardware acceptance must be performed separately;
desktop/VM tests do not establish RK3326 frame-time or memory measurements.

## Files touched

Inspected and extended: `components/system-service/media/Epg.h`, `Epg.cpp`,
`EpgBackend.h/.cpp`, `EpgSources.h`, `EpgXmltv.cpp`, `M3UParser.h`,
`MediaStore.cpp`; `src/app/Application.h`, `ApplicationMedia.cpp`,
`ApplicationMediaEpg.cpp`; `tests/EpgTests.cpp`, `EpgServiceTests.py`.
Also inspected unchanged `M3UParser.cpp`, `ApplicationMediaEpgTests.py`,
`MediaStoreTests.py`, media CMake dependencies and service job integration.
This document is new. No runtime/core or OS package dependency changes.

Endpoint checks: all ten configured IPTV-EPG.org and FreeEPG country URLs
returned HTTP 200 to HEAD requests. Full Italian downloads were parsed
separately; this does not prove all country feeds contain current programmes.
The runtime validator remains authoritative on every refresh.

Validation result (2026-10-30): native and RG351MP ARM launcher/service builds
completed; five focused CTest suites passed (EPG unit, service, media store, M3U
and actual 640×480 UI), 24.39 seconds total. Existing compact-style indentation
and VM clock-skew warnings remain. The candidate was subsequently installed on RG351MP and its EPG/media UI
accepted by the maintainer. No formal hardware performance benchmark was run.
Deployment must always include the matching frontend backend library; reusing
an older library after model layout changes caused a crash that was corrected.

Playback refinements accepted on RG351MP: programme title uses the theme gold
accent, list times use secondary grey, technical OSD information is right-aligned,
and seekable VOD displays position/duration and a progress bar. Player volume
is omitted. See the roadmap for the separately deferred RKMPP artifact issue.
