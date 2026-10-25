# Internet Archive Browser — implementation and requirements

Requested 2026-10-25. Implemented and accepted on the test handheld, with native UI and an
independent OS service client.
The generic browser is separate from the optional external manual downloader
bundle, which must remain outside every project repository.

## Current implementation

`components/system-service/archive/InternetArchiveClient.{h,cpp}` owns HTTPS,
JSON, item/file models, safe storage and transfers. It reuses libcurl and the
existing MIT rcheevos JSON parser; no dependency was added. `ApplicationArchive.cpp`
implements presentation using existing Tools, OptionsMenu, TextEntry, themes and
ServiceJob. The latter optionally consumes bounded progress records followed by
the normal XML result. Existing callers keep their one-shot protocol unchanged.

Tools -> Internet Archive opens the browser without making a network request.
A opens rows, B returns/cancels, X searches; L1/R1 change results/file pages.
Each page contains at most 25 entries. The actual user query is URL-encoded, not
rewritten. The official [advanced search form](https://archive.org/advancedsearch.php)
and [metadata API documentation](https://archive.org/developers/md-read.html)
were inspected on 2026-10-25. A real search returned 25 results and metadata/files
were read for a returned item; no content file was downloaded in that live check.

Downloaded files go to **GAMES/download/<id>/<filename>**, using the launcher's
existing discovery of game-storage roots. On the current RetroRun OS SD this is
`/storage/roms/download/`. The UI reports that location and refuses downloading
when no game-storage root is available. There is no content detection, automatic
relocation into system directories, archive extraction or installation.
Downloads use bounded streaming buffers, available-space checks and a private
`.ia-staging` directory under this root. Completed files publish atomically without
replacing existing files. A later transfer, under the shared writer lock, cleans
interrupted staging data. Path traversal, symbolic links and reserved staging
names are rejected. Filesystem support is required for no-replace rename or hard
links; no unsafe overwrite fallback is used.

`archiveNoticeVersion` in `launcher.xml` is independent of the manuals notice.
Version 1 is saved only after I Understand; a separate Download/Cancel question
still follows. Cancel is the default. Values and labels use native fonts and
horizontal overflow scrolling, with no new UI framework or webview. Preview
strings are bounded to protect GPU texture limits; A on an item/file information
row opens the full stored value in the existing paragraph reader. Long keyboard
input shows its editing tail without changing the submitted query. The long
notice uses the existing question component with a larger bounded text area.

V1 bounds/limits: JSON 4 MiB/depth 32, 10,000 accessible search results (400 pages),
10,000 files per item, 8 GiB per selected download and available disk space.
Available space on GAMES limits practical download size.
Metadata is requested on explicit item/file-page actions and revalidated before
transfer; it is not retained in a new permanent cache. Private/authenticated
items, resumable transfers, overwrite UI and automatic opening are not supported.
The maintainer accepted browsing/downloads and the later image/idle fixes on the
RG351MP test SD; a clean factory-image acceptance pass remains. Debug/event logging
records operation/page/count rather than user queries, full JSON or URLs.

Synthetic client and 640x480 UI tests cover query fidelity, optional metadata,
pagination, URL encoding, traversal/symlinks, existing/concurrent files,
interrupted download cleanup, notices/default Cancel and explicit download.
The remaining original requirements below are retained for release acceptance.

## Scope and placement

Add Tools -> Internet Archive, screen title **Internet Archive Browser**.
Provide a native controller-driven browser of Internet Archive search results,
item metadata and files. No webview, content catalog, curated identifiers,
predefined queries, ROM/BIOS/game/emulator/console detection or content-specific
search logic. Never append extra search terms. Users supply the query and
explicitly select both the item and the file. No automatic downloads, extraction,
installation or relocation into system/content directories.

## Inspection and implementation plan required before coding

- Inspect current Tools routing, virtual keyboard/text entry, reusable lists,
  modal ownership, theme/font/scaling APIs and persistent configuration.
- Inspect reusable HTTP, JSON, asynchronous jobs, progress, cancellation, cache,
  logging and filesystem publication facilities. Prefer no new dependencies.
- Keep HTTP/API, JSON parsing and download/filesystem logic in an SDL-free OS
  client/service, with an InternetArchiveClient-style boundary. The launcher
  presents results and sends explicit actions; no network business logic in UI.
- Report concrete reused components, proposed files/classes and any necessary
  dependency before implementation. Verify current official API documentation
  rather than guessing request parameters, fields or pagination semantics.

## Search and navigation

- Reuse controller-operated text input; preserve arbitrary user-entered query.
  Escape it for transport without adding semantic filters or terms.
- Use the official Advanced Search API with JSON responses; request only needed
  fields and paginate at 20 or 25 results. Keep query and page state, show page
  position and provide previous/next actions. Never fetch all result pages.
- Show title, creator, date/year, media type and identifier when supplied.
- A opens, B returns, X opens search, Up/Down navigates. Reconcile L1/R1 page
  actions with existing list conventions; preserve global tab mappings outside
  this browser's modal/context. All actions must work without keyboard/mouse.
- Use existing overflow scrolling at native font size and visible-row rendering.
  Show loading states and friendly empty/network/HTTP/timeout/JSON-error states.
  Requests must not block input or rendering; bound response sizes and memory.

## Item and file details

- Retrieve `https://archive.org/metadata/<identifier>` for the chosen item.
- Display only supplied title, creator, date, description, mediatype, identifier,
  license and rights. Missing rights/license fields imply no copyright conclusion.
- Read the metadata `files` array into a scrollable browser with filename, size
  and format when available. Handle large arrays without repeated parsing/copies.
- Do not download thumbnails in V1. Treat all fields as untrusted, including
  long strings, malformed sizes, HTML descriptions and path-like filenames.

## Download and notice

- Derive HTTPS downloads from
  `https://archive.org/download/<identifier>/<filename>` with correct encoding
  of identifier and filename/path components. Validate redirects and paths.
- Show filename/size and explicit Download/Cancel confirmation before starting.
  On first download, also require acknowledgement of the notice below; Cancel
  does not acknowledge or start a download. Persist a versioned acknowledgement
  using existing launcher configuration, with its actual key chosen at integration.
- Notice: "Internet Archive contains content uploaded by many different sources.
  Availability of a file does not necessarily mean that it is free of copyright
  restrictions. You are responsible for ensuring that your download and use of
  the content complies with applicable laws and licenses."
  Buttons: I Understand / Cancel. Localizable, with no per-file legal claims.
- Resolve a generic persistent downloads directory from OS storage conventions;
  `/storage/roms/download/` is illustrative, not a fixed mount policy.
  Show the resolved destination. Never place downloads automatically in ROM,
  BIOS, emulator or system folders.
- Stream bounded buffers to a temporary file. Reject traversal, absolute paths
  and symlink escapes; define collision/overwrite confirmation and insufficient
  space handling. Publish only completed downloads, atomically where supported.
  Never execute downloaded content or extract archives.
- Show progress, bytes/total and percentage when known; unknown totals remain
  indeterminate. Support cancellation and friendly errors without corrupting an
  existing file. No new permanent/background download daemon is required.

## Appearance, logging and acceptance

Reuse native black/dark, primary/secondary text, red focus and gold persistent
status. The browser does not introduce a new color or navigation system.
Debug logs may record query/page/result count, identifier, metadata/download
start/completion/error; never dump whole JSON or authenticated URLs/secrets.

Acceptance: query fidelity, pagination, controller text input, absent fields,
large/invalid responses, offline/HTTP/timeout errors, cancellation at every
confirmation, notice persistence, unknown sizes, encoded filenames, traversal
and symlink rejection, collisions/space failures, interrupted downloads and
responsive 640x480 navigation. Document endpoints, actual download location,
configuration keys, dependencies, controls and remaining limits after delivery.

## GAMES downloads and image viewing

The UI passes the discovered game-storage root to the service. Files are stored
in **GAMES/download/<identifier>/<filename>**, normally
`/storage/roms/download/`. Missing artwork/storage is not silently relocated to a
system directory. Existing old-location downloads are not moved automatically.

Selecting a JPG/JPEG/PNG/BMP opens file actions with **View image** and **Download**.
View probes an existing permanent download first; otherwise, after the first-use
notice if needed, it streams at most 16 MiB to a launcher-owned file in `/tmp`.
The preview is removed on B/cancel or replaced by the next preview; it never writes
GAMES/download. A toggles fit/original, D-pad pans, B returns to the files.
Download separately uses the normal confirmation and permanent GAMES/download path.
Visible progress remains on screen and active jobs prevent idle sleep. Decoder
pixel/texture limits still apply; no per-frame image processing is introduced.
