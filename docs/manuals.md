# Game manuals

The game context menu has a **Manual** action. Tools → Settings → Manuals contains
online enable/disable, preferred/fallback languages, legal-notice viewing and an
optional personal ScreenScraper account. The normal workflow does not require an
account. Builds without developer credentials still support local PDFs.

## Ownership and files

`src/app/ApplicationManuals.cpp` owns menus, input, consent and viewer state.
It calls the existing asynchronous `ServiceJob`; no HTTP, ROM hashing, PDF parsing
or provider-specific matching is linked into the SDL UI.

`components/system-service/manuals/` implements the separately built OS backend:

- ManualProvider.h: structured requests/preferences/results and provider boundary.
- ManualProvider.cpp: LocalManualProvider, ScreenScraperManualProvider, bounded
  streamed ROM identification, deterministic selection and cache identity.
- ManualService.cpp: local/cache-first orchestration, HTTP, atomic publication,
  optional account storage and the isolated PDF page-rendering adapters.
- BuildCredentials.cmake: private generated credentials header for the backend.

The existing retrorun-system-service package owns `manual-find`, `manual-page`,
`manual-status` and `manual-account`. No daemon or new UI framework is introduced.

## Local PDFs and cache

For `/roms/gba/Game.gba`, supported locations include the adjacent `Game.pdf` and
`/roms/gba/manuals/Game.pdf`. Subfolders are preserved: `disc/Game.cue` can use
`manuals/disc/Game.pdf`. Existing gamelist.xml manual metadata for the exact ROM
has priority. A bounded normalized-title search is a fallback; ambiguous matches
are rejected rather than guessed. Local/cache lookup precedes online enablement,
account access, credentials and legal consent.

Downloaded PDFs live beside launcher.xml under `manuals/` (normally
`/storage/.config/retrorun-launcher/manuals`). SHA-256 cache filenames derive from
system ID, relative ROM path, size and modification identity. Downloads stream
to private same-directory temporary files, with a 64 MiB maximum. Header/EOF/size
checks precede atomic publication under a cooperating-writer lock. A valid cached
PDF is reused. Actual document parsing happens in the viewer; envelope validation
alone is not a full PDF conformance check.

Failures do not publish a valid-looking cache entry or overwrite an existing
valid PDF. Abrupt cancellation can leave hidden staging files; a bounded cleanup
removes stages belonging to dead helper processes when another stage is opened.
No provider URL or credential is saved as cache provenance.

## ScreenScraper

An optional externally imported Archive.org downloader was approved on
2026-10-24 and remains queued separately from the generic Scripts runner candidate. It should let users
choose a system/game and a matching publicly downloadable PDF, showing language
and size before confirmation. It will publish to existing local-manual paths;
the current viewer and offline lookup remain independent of this script.
Ambiguous matches require user selection. No complete collections are fetched.
This is a pending integration, not an available provider or installed utility.
The downloader bundle itself must stay outside all project repositories and
must never be committed, pushed, included in source exports or factory images;
it will be delivered separately for manual import into GAMES/scripts.

API details were checked against the [official Web API v2 documentation](https://www.screenscraper.fr/webapi2.php).
Requests use jeuInfos.php, developer/application parameters, optional user
parameters, ROM filename/size and streamed MD5. The parser implements the
explicitly documented XML `media_manuel` regional structure. Download URLs and
redirects must use HTTPS on ScreenScraper hosts. A small map of the current 21
configured systems was checked against ScreenScraper's public system catalog;
the renderer has no system-specific logic.

Manual selection is deterministic: preferred language, preferred region, fallback
language, Europe/English, then any available candidate. When the documented
response supplies only a region, a small region/language preference mapping is
used; it cannot establish the actual language of a multilingual PDF.

No live authenticated request has been tested. Before release, confirm current
XML payloads, anonymous access policy, rate/hosting restrictions and application
approval with ScreenScraper. Raw file hashes are conservative: disc descriptors,
repacked archives and container formats can be unmatched without an appropriate
provider record. No title-only approximate match is silently substituted.

HTTP timeout/DNS/unavailability/restriction/rate-limit errors map to bounded friendly
messages. Raw response bodies, curl diagnostics and authenticated URLs are never
logged. Transport and download boundaries are injectable for synthetic tests.

## Credentials and account

Official private builds may inject `RETRORUN_SS_DEVID`,
`RETRORUN_SS_DEVPASSWORD` and `RETRORUN_SS_SOFTNAME` through CMake. Defaults contain
no developer credentials; the online provider reports unavailable. The one
central buildCredentials() boundary decodes generated byte arrays. Rotation
changes private build configuration, not provider/UI source. Build directories,
CMake caches and generated headers containing build inputs must stay private.
No real credentials belong in Git.

ScreenScraper developer credentials embedded in a client application cannot be
considered cryptographically secret. Build-time injection and optional
obfuscation are intended to avoid accidental disclosure and trivial extraction,
not to provide strong secret protection.

Enter or remove the optional personal account under Settings → Manuals & ScreenScraper.
The same account is used for online manual lookups and missing covers on supported
systems. Choose the cover provider in the system or game context menu.
The preference applies to both menus and defaults to Libretro. The scraper keeps existing covers and falls back to Libretro artwork
when ScreenScraper has no cover or is unavailable. The scraper and system service
both accept the ScreenScraper developer build settings above.

The personal account uses the existing password entry and reveal controls.
It travels through bounded stdin IPC, never argv. The backend atomically stores
`screenscraper-account.xml` beside launcher.xml with mode 0600, verifies owner and
permissions on read, and supports removal. This is protected plaintext storage,
not encryption. Configuring an account stores credentials; it does not claim
successful authentication without an authorized API response. It does not replace
required application credentials. Local manuals remain independent of it.

## Consent

`manualsLegalNoticeVersion` starts at 0. Only a found online manual that would be
downloaded prompts for notice version 1. Cancel is the default; Continue saves
the version atomically before retrying. Viewing the notice from Settings does not
accept it. Local/cache hits do not prompt. Notice strings remain localizable and
future versions can require renewed consent. The first consent retry may repeat
lookup; no authenticated URL is persisted between helper processes.

## Viewer and limits

The UI displays one rendered page using the existing image modal and texture
cache. A page change invalidates the old bitmap texture even when its filesystem
path is reused. L1/R1 change pages; A increases zoom (fit → 1x → 2x),
X decreases it (2x → 1x → fit), without wrapping. D-pad pans; B asks for exit
confirmation with Cancel focused. Cancelling retains page, zoom and pan.
The footer displays both zoom controls. Keyboard/controller use the existing
image-action handler.

The preferred optional renderer is `retrorun-manual-viewer`, a small standalone
AGPL-3.0-or-later MuPDF adapter. It is never linked into the SDL launcher or the
system-service. `RETRORUN_MANUAL_VIEWER` may override its absolute executable
path; the default is `/usr/bin/retrorun-manual-viewer`. When absent, the existing
Poppler pdfinfo/pdftoppm adapter remains usable. `RETRORUN_PDF_RENDERER=poppler`
explicitly selects that fallback. No PDF library is needed by ordinary launcher
builds. See `components/manual-viewer/README.md` for the separate optional build.

A page is rendered once at up to 2048 pixels on its longest edge. MuPDF writes
uncompressed RGB24 BMP, avoiding costly PNG compression. A/X only change SDL
texture geometry: no PDF parsing, worker process or image reload when zooming.
The decoded image remains within the existing four-megapixel SDL guard.

The backend caches three rendered page bitmaps under the manual cache's `pages/`
directory (at most about 36 MiB), plus sixteen tiny page-count records. Identity
includes canonical PDF path, size and modification time, page, resolution and
renderer. Cache hits avoid renderer startup. Pruning and header validation happen
on explicit page requests, never per frame. The UI keeps one page texture.
Changing pages retains zoom. Worker limits remain 2000 pages, 15 CPU seconds,
256 MiB address space and 16 MiB output; these are ceilings, not typical usage.
B/timeout kills the manual job's process group, including the renderer.

Poppler tools default to `/usr/bin`. Test installations may set
`RETRORUN_PDF_TOOLS`, `RETRORUN_PDF_LIBRARY_PATH` (renderer child only), and
`FONTCONFIG_FILE`. No shell command is constructed from document names.
Missing renderers produce the existing friendly viewer-unavailable message.
The retained Poppler 26.08.0 test profile omits JPX/JPEG2000; the MuPDF candidate
includes its bundled JPX decoder. The MuPDF build omits unrelated document
formats/JavaScript/networking and built-in CJK fallback fonts; embedded PDF fonts
remain supported. Broader real-manual/font coverage still needs testing.
Neither candidate represents a newly consolidated SD image.

## Validation

- Native suite: 86/86 passed (240.30 seconds) before the final cancellation/tool
  path refinement; final affected service-job/manual UI/provider/service tests
  passed 4/4 after those changes. ARM GUI/backend builds passed.
- Synthetic tests cover local/missing/ambiguous paths, offline disablement,
  credentials absent, cache reuse, failed/interrupted download publication,
  language fallback, malformed provider replies and optional account mode/removal.
- Real 640×480 UI checks cover game action, different PDF pages (including texture
  refresh), fit/native/pan/back, settings, notice Cancel/Continue and persistence.
- Process-group tests verify cancelled render descendants stop.
- On RG351MP, the SDK-built Poppler tools opened and rendered the official
  publisher-hosted example manual, and the ARM backend found the correctly named
  local PDF and rendered another page. Maintainer interaction testing is separate.

No live ScreenScraper download or real credential acceptance is claimed. No
copyrighted manuals, ROMs or account data are included in this source repository.

Controller follow-up: the initial manual zoom test exercised keyboard input only.
The controller now shares the existing image-action path, and the 640×480 test
injects actual controller A/D-pad/B events. It checks zoom, pan, exact fit
restoration, default-Cancel exit confirmation and retained zoom after Cancel.
Three affected regressions passed (39.76 seconds), with native and ARM builds.

Zoom-cycle follow-up: native/ARM GUI/backend builds and five focused regressions
passed (42.29 seconds). Tests check the full controller zoom-in/out cycle, high
resolution output rather than bitmap stretching, preserved reading position,
Cancel at 2x and File Manager compatibility. The actual RG351MP backend rendered
the publisher example at 2x successfully. Physical interaction acceptance remains
a maintainer check.

## Direct zoom / MuPDF device comparison

On the RG351MP, three uncached renders of the same publisher manual page gave
median times of 3.15 s for Poppler PNG, 0.63 s for MuPDF BMP, and 0.40 s for
Poppler uncompressed PPM at 2048 pixels (render/write command only, not UI latency).
At 1024 pixels: 1.03 s, 0.22 s and 0.22 s respectively. This identifies PNG
encoding as the main bottleneck; it does **not** establish that MuPDF's rasterizer
is intrinsically faster than Poppler. The installed trial uses MuPDF BMP, bounded
page caching and direct GPU zoom. More PDFs and hardware interaction remain to
be evaluated before choosing the final OS renderer.

The direct-control revision built successfully for native Linux and the ARM SDK.
Five affected tests passed (43.30 s); the final four-test pass (20.74 s) adds
explicit checks that A at 2x and X at fit do not wrap. The real 640×480 SDL preview
shows separate zoom controls without clipping. On RG351MP, actual backend/MuPDF
checks verified 17-page counting, rendering pages 1–4, repeated cache hits,
three-bitmap eviction, and refusal to overwrite/delete an existing output.
Device command round-trips including SSH were roughly 0.99–1.25 s uncached and
0.33 s cached; these are not measured controller-to-screen latencies. The updated
launcher is installed and running; physical interaction acceptance is pending.
