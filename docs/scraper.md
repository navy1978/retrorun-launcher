# On-demand Libretro scraper

START → Scrape current system → Choose missing/all updates the currently selected system.
The helper runs only when requested. B hides its progress while navigation stays
usable; reopen the scrape entry to see progress, or press A on progress to cancel.
Game launch/UI termination stops any active scrape. Refresh systems rechecks ROM
presence explicitly, without parsing metadata for every system at startup.

`retrorun-scraper` is a separate executable: HTTPS/OpenSSL dependencies are linked
only into the helper, not the GUI. Build it with the default
`-DRETRORUN_BUILD_SCRAPER=ON`, or disable it for an offline GUI-only build. Deploy
it beside the launcher and session helper, plus the prepared status PNG icons.

```sh
./build/retrorun-scraper --systems /absolute/path/es_systems.cfg --system gb
```

An optional `--cache DIRECTORY` overrides the provider cache, otherwise
`$XDG_CACHE_HOME/retrorun-launcher/scraper` or
`$HOME/.cache/retrorun-launcher/scraper` is used. No network access or database
parsing occurs during normal launcher startup/navigation.

## Identification and scope

The current provider reads the upstream RARCHDB/MessagePack format from
[Libretro Database](https://github.com/libretro/libretro-database), pinned to
commit `12c21cf79f1e20eff6ac68b80875816c717d0a7a`. The system database is downloaded
once and cached. Games requiring identification are hashed incrementally using SHA-1. Only a unique hash
match with compatible recorded size is accepted; conflicting names for the same
hash and unknown hashes are left unmatched. No automatic filename/fuzzy fallback
is used. Region/variant follows the actual matched ROM.

Supported systems are all 13 entries in the shipped profile: GB, GBC, GBA, NES,
SNES, Mega Drive, Master System, Game Gear, 32X, Atari 2600, PlayStation, Mega CD
and Dreamcast. Cartridge systems use ROM content hashes; disc systems use the
format-aware path below. For enabled `.zip` extensions, the backend streams the
single compatible ROM through a 64 KiB buffer and hashes its decompressed bytes,
not the archive. No extracted file or ROM-sized buffer is created. Stored/deflated
ZIPs are supported, including nested ROM names and ignored macOS metadata.
Multiple compatible ROMs, unsafe paths, encrypted/corrupt archives, empty ROMs,
more than 65,536 members and ROMs exceeding 512 MiB are rejected. CRC and length
are verified before a match can update XML. Cancellation is checked while reading.
Original archive paths, compressed size/mtime, favorites and statistics are
preserved; provenance adds `archiveMember`, `contentSize` and `zip-content-v1`.
Missing-only mode skips successfully completed unchanged ZIPs without rehashing.
Only NES/SNES ZIP launching is currently hardware-verified; this does not enable
ZIPs globally or add support for archived multi-file disc sets.
Headered or modified cartridge dumps may remain unmatched. Manual candidate
selection remains future work.

NES first uses the complete file's SHA-1 and size, since the pinned Libretro
database includes headered and headerless variants. If the full hash is absent,
a valid iNES/NES 2.0 file can also match by its PRG/CHR payload after the 16-byte
header. This fallback requires exactly the declared PRG/CHR sizes (including
NES 2.0 extended/exponent sizes), no trainer, no trailing bytes and no declared
miscellaneous ROMs. It never rewrites the ROM. Unknown/malformed layouts and
ambiguous hashes are not guessed. Exact whole-file matches remain usable even
for layouts outside the fallback's scope. The same rules apply to the ROM inside
a ZIP. The matched hash and `headerBytes` (0 or 16) are
recorded in `retrorunScrape` provenance. Use `--system nes` for the helper.

Complementary records sharing an exact hash are merged by field consensus.
Missing developer/genre/year can also be enriched within one system when the
canonical name, explicit region and byte size agree. Conflicting values are
not guessed; exact populated values take priority. Provenance records
`metadataPolicy="libretro-consensus-v1"` and contributing `metadataSha1` hashes.
Older policy entries are reverified once even in missing-only mode.

Only fields present in the source are written: canonical name, developer, genre
and release year. A year-only source stays year-only; no month/day is invented.
The inspected databases do not supply narrative descriptions. Existing user
descriptions are preserved; no narrative is generated. An empty description also
hides the DESCRIPTION section in the default theme.

Box art is requested first from
[Libretro Thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails),
with screenshots as a fallback for missing box art. PNGs are cached by ROM hash
and type in the system's images directory. Downloads require verified HTTPS,
bounded file sizes, PNG signature/dimensions and safe hash-based local filenames.
Cached databases/images allow repeated scraping offline. New artwork may need
network access; no account is required.

## Writes and cancellation

Metadata updates preserve play counts, favorites, descriptions and unknown XML
elements. The original XML is backed up once as `gamelist.xml.before-libretro`.
Updates use a temporary file, fsync and atomic rename; malformed XML and concurrent
metadata modifications cause refusal to overwrite. A per-system lock prevents
two scrapers from writing simultaneously. Cancellation leaves existing metadata
intact; already downloaded assets may remain cached. A scrape finishes by
reloading the currently displayed system and retaining the selected ROM.

Libretro Database data is CC-BY-SA-4.0; its source URL/commit is recorded in the
cache and matched entries. Thumbnail provenance remains Libretro Thumbnails;
artwork is downloaded on request and is not bundled in the launcher source.

## Pending: Dreamcast identification

The maintainer reports that Dreamcast scraping does not work. Dreamcast is not
in the current scraper's system-to-database mapping. Adding that mapping alone
is insufficient: disc/container identification (including CHD and multi-track
GDI where configured) must first be matched to the database's actual identifiers.
The NES extension also required validated header/payload handling; its cartridge
hash fallback cannot simply be reused for Dreamcast. Inspect the disc database
and representative formats, then add deterministic matching and fixtures before
enabling support. Keep unmatched games unchanged; do not guess by filename.


## Missing-only versus overwrite

Both START and X on a system ask before starting: Cancel (default), Only missing
games, or Overwrite found games. The helper accepts `--mode missing|all`, default
`missing`; the C++ provider keeps its existing all-mode default for direct users.
Missing mode fills absent metadata fields, preserves existing fields and valid
PNG artwork, and skips completed unchanged games before hashing or reading the
RDB. Completion requires Libretro SHA-1 provenance, a nonempty title, valid local
PNG artwork, and matching recorded ROM size/mtime. This is cache validation, not
a fresh integrity check: same-size edits preserving timestamps require all mode.
Legacy records receive one hash verification to establish size/mtime. Missing
or invalid artwork remains retryable; unknown games remain unmatched.

The result includes a skipped count. An all-skipped operation does not download
or parse the database, rewrite gamelist.xml, or invalidate/reload GUI library
data. Existing XML paths are indexed once per operation to avoid quadratic
matching. Fingerprint checks occur only during requested scraping. Overwrite mode
reidentifies every game and replaces source-supported fields; existing validated
downloads remain cached. Neither mode invents descriptions or changes personal
play counts/favorites. Atomic XML replacement and cancellation remain unchanged.

## Dreamcast CHD verification (2026-10-19)

The live Dreamcast game is a CHD v5. The pinned upstream
[Redump Dreamcast data](https://github.com/libretro/libretro-database/blob/12c21cf79f1e20eff6ac68b80875816c717d0a7a/metadat/redump/Sega%20-%20Dreamcast.dat)
identifies individual raw BIN tracks, not the compressed container. The CHD
header's digests are not those track hashes. The target currently has neither
chdman nor a standalone libchdr library. Adding a mapping or guessing from the
filename would not identify this game correctly. Dreamcast remains unsupported
by this scraper candidate.

Next: evaluate a pinned small CHD reader linked only to the on-demand scraper,
read validated track boundaries and hash matching data tracks incrementally,
or use a verified disc serial with explicit rejection of ambiguous variants.
Inspect licensing/build footprint, malformed/parented CHDs, cancellation, bounded
memory and real CHD/GDI fixtures before enabling Dreamcast. The GUI must not
link a CHD decoder or perform disc scanning during startup/navigation.


See [the source-field audit](scraper-fields.md) for current importer fields,
extra fields per system and the tested NES variants' missing developer/genre.

## Disc identification

Dreamcast: IP.BIN product number/region from CHD, GDI, CDI or CUE. PlayStation:
ISO9660 SYSTEM.CNF boot executable serial from CUE, CHD or unencrypted PSISOIMG
PBP (raw-deflate blocks included). Mega CD: boot header product number from CUE
or CHD. M3U follows the first listed disc with bounded nesting and cycle checks.
Absolute/traversing/escaping symlink track references are refused. Binary CUE
tracks only; unsupported/encrypted layouts fail explicitly rather than guessing.

Disc decoding uses the pinned libchdr snapshot and reviewed layout references
from RetroRun FE/Flycast/PCSX ReARMed. No achievement runtime is instantiated.
The actual decoding library is linked only into the on-demand scraper, not the GUI.
No full CHD extraction, whole-container hash or external chdman process is needed.
PBP caches one decoded 16-sector block; CHD retains one decoded hunk.

Database serials are indexed once per disc job. Sega MK packaging codes are
normalized; track size and explicit boot region narrow ambiguous candidates.
Different remaining canonical names/regions are rejected. Known unique serials
identify a release, not cryptographic dump integrity; revisions sharing a serial
may remain unmatched. No filename or fuzzy matching is used.

Provenance records identification=disc-serial-v1, serial and a separate assetKey.
It never labels a serial-derived key as a ROM SHA-1. Descriptions and personal
metadata remain untouched. Missing-only mode preserves populated fields and valid
artwork; disc identity/dependencies are reread because descriptor mtime alone
cannot establish that external tracks stayed unchanged. Cached databases and
artwork are reused. Disc scraping does not run during launcher startup.

See [system/firmware catalog](system-catalog.md) for profile coverage and limits.

### Nested disc dumps and per-game operations

PlayStation, Mega CD and Dreamcast discovery includes subfolders up to four levels
below the configured ROM root. Directory symlinks, hidden directories and media
folders are not traversed. Only configured launchable extensions are listed: a
CUE with multiple BIN tracks remains one entry. The system root continues to own
`gamelist.xml` and `images`; game paths retain their relative subfolder.

The game context menu can scrape only the selected ROM. Clearing game/system
metadata requires confirmation and preserves favorites, play counts, last-played
fields, unknown XML fields and all media/ROM files. A backup of the previous XML
is retained in `.retrorun-metadata-backups` before atomic replacement.

### Identity matches are separate from artwork availability

A unique ROM database match can have sparse metadata and no exact thumbnail name.
`Matched` counts identity matches, not complete metadata or covers. The backend
reports a separate optional `ARTWORK available missing` line after `RESULT`;
retained valid images of skipped games are included. The launcher displays both
counts and logs the final summary. Clearing metadata retains its original protocol.

The currently pinned database and live thumbnail repository do not always share
identical canonical names (punctuation, expanded titles, region/revision labels).
When the canonical filename is unavailable, cartridge artwork lookup now reads
cached No-Intro/TOSEC DAT sources from the same pinned Libretro commit. The game
name and original ROM filename stem are considered only when SHA-1 and byte count
attest exactly the identified content. Conflicting game identities in a source
are rejected. NES may also use its verified trainer-free PRG/CHR payload hash;
this does not replace the primary metadata identity. No punctuation, region or
revision stripping and no user-filename/fuzzy matching are used.

DAT files are fetched lazily once per system/source on demand, streamed through
a bounded parser, and cached for later scrapes. Completed games with valid images
are skipped normally. Source failure leaves artwork missing and logs the reason;
it does not guess another game. The image cache remains keyed by the primary ROM
identity, and `gamelist.xml` retains the original archive/ROM path. Downloaded
artwork records its attested `artworkName`, `artworkSource`, `artworkSha1`,
`artworkSize` and `artworkDatabaseCommit`. Existing image provenance is retained
when cached artwork is reused. Disc alias resolution still needs an independently
verified release identifier; this change does not guess disc covers.

Arcade (including Arcade TATE), FBNeo and Neo Geo ZIPs use the reviewed FBNeo metadata database; the dedicated MAME collection uses MAME 2003-Plus. Metadata coverage is independent of the default emulator core: Arcade still launches with MAME 2003-Plus. The MAME RDB snapshot lacks some sets such as `ddp2`; changing the default core must not remove their existing Arcade metadata coverage. Scraping identifies metadata and artwork, not emulator compatibility; the dependency checker evaluates the selected core separately. Native archives remain intact. Exact archive hashes have priority; Arcade/Neo Geo/MAME additionally match the exact provider `rom_name` (ASCII case-insensitive ZIP basename), rejecting conflicting titles and malformed/empty ZIP directories. This identity survives ZIP recompression and split/merged packaging differences; it identifies the declared set, not the completeness or validity of its emulation payload. Provenance records `arcade-rom-name-v1`, the provider filename, actual file SHA-1, and provider source hashes. No fuzzy title matching is used. Neo Geo CD CUE/CHD identification hashes the first raw data track against Redump metadata; audio tracks are excluded. Pocket and Pocket Color use their respective SNK databases.
