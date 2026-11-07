# Free Games

FREE GAMES is a page under Tools using the existing game list, themes, animations, controller navigation, notifications and supervised game launch. It performs no network work at startup and never downloads a game automatically.

## Controls and settings

Use A to open a game, then Download game or Launch game. X opens system filtering, search, manual catalog refresh and settings; Y opens search. Shoulder/page controls change pages (50 games per page). B cancels a running download. License and source opens the full notice and original URLs. Installed games and available updates have distinct status labels. Reinstall/update asks for confirmation.

Settings live in the existing `launcher.xml`: `freeGamesEnabled`, `freeGamesNetwork`, `freeGamesInstalledOnly`, `freeGamesUrl`. Catalog and screenshot files live under the existing writable preferences directory, in `free-games/`. The default feed is:

https://raw.githubusercontent.com/navy1978/retrorun-free-games/main/catalog.json

The public [catalog repository](https://github.com/navy1978/retrorun-free-games) contains metadata and legal notices, not ROMs. Updating it requires no OS update. Refresh is manual; a successful, fully validated response atomically replaces the local catalog. Browsing uses the last valid cache, or the bundled reviewed bootstrap if unavailable. Failed refresh preserves the previous cache. Network permission can be disabled independently of offline browsing. Previews are fetched only for a stable selected item while network access is enabled. Installation also saves the supplied cover (or screenshot fallback) beside the game and records its image and catalog metadata in the managed index; normal Systems browsing uses these without an external scrape. An unavailable image does not discard the game, and removing optional artwork does not make the game uninstalled. Existing custom gamelist images and metadata take priority.

## Architecture and limits

`components/system-service/freegames/` separates catalog parsing, installation and service dispatch. `ApplicationFreeGames.cpp` is presentation and navigation only. Existing ServiceJob runs the system-service process, reports transfer bytes/phases, cancels and manages its lifetime; there is no new permanent daemon or thread pool.

Reused components: HttpsStream (TLS verification, HTTPS-only redirects, streaming, timeouts), ServiceJson with an additional strict JSON grammar check, existing SHA-256 helper, ArchiveExtract and publishNewEntry, StorageWriteLock, ESSystemsParser, RomScanner, GameLibrary, GameLauncher, GameListView, OptionsMenu and TextEntry.

Catalog: 2 MiB maximum, schema 1, up to 4096 entries. UI pages contain at most 50 entries. Packages: 256 MiB download, 512 MiB declared uncompressed limit and 4096 archive entries. Only direct files and ZIP are supported. Network connect timeout is 10 seconds; stalled reads time out and redirects stay HTTPS. Downloads stream to disk, not RAM. Screenshots have a 2 MiB download bound and use the existing bounded image decoder. Screenshot disk cache is trimmed after downloads to 32 MiB/128 files. The lazy catalog GameListView has a 4 MiB artwork budget. No per-frame filesystem work is added for catalog refresh/downloads.

## Catalog schema and adding games

See `resources/freegames/catalog.json` for working entries. Required top-level fields are integer `schema_version: 1`, string `catalog_version`, array `games`. Each entry requires:

- Stable safe `id`, configured EmulationStation `system` identifier, `title`, `version`.
- `license`, HTTPS `license_url`, complete `license_notice`, HTTPS `source_url`.
- HTTPS `download_url`, lowercase SHA-256 `sha256`, exact integer `download_bytes`, bounded integer `max_unpacked_bytes`.
- `archive_type` (`none` or `zip`), `install_mode` (`direct`, `extract` or `keep`), safe relative `launch_file`.

Optional fields are `description`, `genre`, `developer`, HTTPS `cover_url`, HTTPS `screenshot_url`, and `core_launch`: an array of objects with exact core filename stem `core` and relative `launch_file`. An entry with core mappings rejects unlisted native cores rather than guessing compatible formats.

Before adding a game, verify the author's release, binary/assets license coverage, automated-download permission, complete archive contents and launch format. Download the exact release, compute its size and SHA-256, inspect it, preserve notices and record evidence in REVIEW.md. Ambiguous candidates stay excluded. Retain an immutable version/source tag. Change catalog_version for a feed revision; change game version/hash when its package changes. Run local parser/install tests before publishing. System identifiers must match the installed ES configuration; unavailable systems are omitted from browsing.

## Installation and persistence

ROM roots, extensions and launch configuration come from the actual ES systems file, including relative-root resolution. No fixed `/roms` or `/storage` assumption is introduced. A target ROM root must already exist and be writable. An existing nonempty unmanaged `Free Games/` folder is rejected and preserved; it is never silently claimed or hidden from scanning. The launcher installs under its `Free Games/` directory. It does not offer an unrelated download destination: the configured system root determines the location.

Installation takes the existing storage writer lock, checks free space with a safety reserve, downloads into an exclusive hidden staging directory and checks exact size/SHA-256 before publication. ZIP preflight rejects unsafe paths, links, duplicate/encrypted/special entries and excessive sizes/counts. Existing descriptor-confined extraction enforces actual output limits. `keep` retains the ZIP; it never silently extracts a package intended for DOSBox Pure or another compressed-game core.

A successful install publishes a fresh `<id>-<hash-prefix>-<unique-suffix>` directory without overwriting a user file, then atomically switches `Free Games/.retrorun-free-games.xml`. The bounded local XML index records active game/version/hash, launch file, installed files, metadata, timestamp and explicit core mappings. The original attribution is written as `RETROrun-LICENSE.txt`. Interrupted private stages have a marker and are reclaimed on the next install or cancellation cleanup. A failure preserves previous active games; an interrupted publication may leave an inactive version folder, which is retained rather than risking user data.

Reinstall/update publishes a new copy. Old folders, saves and user additions are preserved and consume disk space until manually reviewed. There is no automatic update, uninstall or save migration. Required missing files make a package no longer installed. The index is capped at 1 MiB.

RomScanner imports only active launch entries, excludes package support files and old versions, and preserves existing gamelist metadata. A publication revision invalidates library caches even on filesystems with coarse timestamps. Only the affected system is invalidated after install; a newly populated system becomes visible without a full library rescan. Launch uses the existing GameLauncher and session supervisor, including return to FREE GAMES.

## Reviewed initial entries

- DOS Defender 1.1.0: original author [skeeto](https://github.com/skeeto/dosdefender-ld31/tree/1.1.0), Unlicense covering compiled game; direct COM, 10448 bytes. This package explicitly supports DOSBox Pure. Traditional DOSBox requires a separately reviewed package declaring its CONF/launcher, not an assumed identical format.
- Nova the Squirrel v1.0.6a: original [NovaSquirrel release](https://github.com/NovaSquirrel/NovaTheSquirrel/releases/tag/v1.0.6a), NES ROM, 262160 bytes. Code GPL-3.0-or-later; assets CC-BY-NC-SA-4.0 with the author's stated restrictions. Noncommercial restrictions and original notices remain visible; this is not a blanket commercial redistribution authorization.

Full evidence, hashes and exclusions are in `resources/freegames/REVIEW.md`. No game bytes are bundled in launcher/catalog source. Automated tests use original local fixtures only.

## Verification

`free-games` tests exercise strict schema/cache validation, SHA-256, direct/ZIP/multifile/keep installs, unsafe archives, truncation, cancellation, read-only folders, required files, core-specific DOS formats, managed scanning, metadata preservation, reinstall/update and coarse-timestamp cache invalidation.

`application-free-games` drives the real SDL UI and service against a local HTTPS server: explicit download, installed status, configured launch and supervisor resume, controller cancellation, offline cache/filtering, and simulated insufficient space before network transfer. A test-only preload supplies the fixture CA and disk-space fault; production TLS is unchanged. Tests do not depend on third-party servers.

Build and full-suite results are recorded in the delivery report. Physical RG351MP checks remain necessary: controller usability, network interruptions/cancel, storage permissions, NES/DOSBox Pure gameplay, return to catalog, themes and frame times. Desktop/VM correctness does not establish handheld rendering performance.

## Tools integration and first-game refresh

FREE GAMES is selected in Tools and Back returns to that item; it is not a fifth top-level tab. An installed game invalidates only its system library/count and refreshes visible systems in configured order immediately, including a previously empty system. No launcher restart is needed. The integration test opens the normal system/game list before launching anything, so a supervised restart cannot conceal a refresh failure.

`freegames-artwork` is a maintenance operation to enrich an already installed managed game with its catalog image without downloading the ROM again. It uses the shared storage lock, preserves custom images, records optional artwork and changes the index revision. Old version folders remain untouched. The first two catalog entries have been upgraded using this operation on the test device.

The Tools image is a static RGBA resource, generated with built-in imagegen and stored at `resources/themes/default/tools/free-games/console.png`; its retained source, prompt and hashes are in `assets/free-games-20261107/`. It uses the existing cached red-to-blue/green recoloring.

## Cover proportions

`cover_width` and `cover_height` declare a fallback box ratio (32–2048 each; aspect 1:4 through 4:1). A valid existing original system cover in gamelist.xml takes precedence, with a bounded deterministic search of eight references. A square frame is used only when neither source exists. The downloaded cover/screenshot is retained as `RETROrun-ARTWORK.image`. The service fits it, without cropping or distortion, inside an opaque dark `RETROrun-COVER.png` at up to 512px on the long side. Empty sides receive bars; a wide screenshot inside a tall box receives bars above and below. Existing custom gamelist artwork remains preferred.

Composition uses the SDL2/SDL_image libraries already shipped with the launcher, owned by the service process. Indexed images are converted to RGBA before scaling. No window, renderer, video initialization, UI texture, extra thread or per-frame processing is involved. The shared FileImage decoder bounds input before decode. Publication uses an exclusive temporary PNG and the existing no-clobber helper. Raw and framed artwork are optional package files; missing artwork does not uninstall the ROM. `freegames-artwork` also reframes existing managed raw images without downloading the ROM or image again.
