# RetroRun scraper backend

This is an autonomous on-demand program, not a resident daemon. It can build,
run and install without the SDL launcher, fonts, gettext catalogs or UI assets.
Its current sources share the project repository and portable models/XML/ROM
helpers; no source duplication or second implementation is introduced.

```sh
cmake -S components/scraper -B build-scraper -DCMAKE_BUILD_TYPE=Release
cmake --build build-scraper -j4
(cd build-scraper && ctest --output-on-failure)
cmake --install build-scraper --prefix /usr/local --component scraper
```

Dependencies: C/C++17 toolchain, pugixml, libcurl, OpenSSL Crypto and zlib.
The CHD decoder is the existing vendored source. Python is optional for tests.
No SDL, gettext or launcher build is needed. The component installs its binary
and project/codec notices under share/licenses/retrorun-scraper.

A launcher-only build uses `-DRETRORUN_BUILD_SCRAPER=OFF`. For convenience, the
root build still includes this component by default, but building the UI target
does not depend on the scraper target. Combined builds keep both binaries beside
each other. Independent builds can set `RETRORUN_SCRAPER=/absolute/path/to/retrorun-scraper`
when running the launcher. Installed OS binaries share /usr/bin; no PATH lookup,
shell concatenation, background process or filesystem search is added.

## Existing interface, preserved

```sh
retrorun-scraper --systems /path/es_systems.cfg --system gb \
  --cache /path/cache --mode missing
retrorun-scraper --systems /path/es_systems.cfg --system gb \
  --cache /path/cache --mode all --rom '/path/First game.gb'
retrorun-scraper --systems /path/es_systems.cfg --system gb \
  --operation clear --rom '/path/First game.gb'
```

`--mode missing|all` retains current overwrite rules. `--rom` limits the operation
to one game; omitting it targets the selected system. `--operation clear` retains
personal flags/statistics and media files and creates a recoverable XML backup.
Unchanged line protocol on standard output:

- `PROGRESS done total`
- `RESULT matched unmatched failed skipped`
- `ARTWORK available missing` (optional follow-up for scrape operations; includes
  retained images of skipped games, independent from ROM identity matches)
- `ERROR message`

Exit 0 indicates successful completion; 2 indicates item failures, and 1 an
operation/argument error. SIGTERM/SIGINT request cooperative cancellation (130
when the cancellation exception is reported). The client still checks both the
result and actual process exit status, and retains its bounded forced-shutdown
fallback. Do not infer completion solely from the last progress message.

Tests use synthetic ROMs/databases and local caches: no accounts, network access,
proprietary games or BIOS files are required. Existing tests cover all shipped
system mappings, merge rules, disc identity, cancellation and file isolation.
The CLI test exercises the actual executable and progress/result/error contract.

ZIP cartridge identification stays in this backend. Pinned MiniZip uses existing
zlib to stream decompressed content and verify CRC/size before metadata updates;
no SDL dependency, extraction subprocess, temporary ROM or whole-ROM allocation.
The GUI neither opens archives nor implements hash/matching rules. Tests include
real CLI ZIP fixtures, conservative NES payload identification and cancellation.

Cartridge thumbnails can use alternative No-Intro/TOSEC names from cached pinned
Libretro DAT files, but only through exact SHA-1/size identity. The bounded streaming
reader and name indexes live in the backend. They do not change ROM identification,
metadata titles, frontend dependencies, or normal startup/navigation costs.
