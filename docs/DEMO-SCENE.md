# Demo Scene

**Extra → Demo Scene** lists a small verified video catalog and user-added local productions. Entries appear before downloading. No video, DOS binary or network download is bundled or started automatically.

## Download and watch

Select a recording, press A and choose **Download video**. Description, license/source, catalog refresh and library-path settings are available in the same menu. Progress is shown; B cancels. Downloads use the existing Free Games worker: streaming to temporary storage, exact size/SHA-256 verification, atomic publication and installed-state tracking. The new local entry appears immediately without restarting the launcher.

A plays an installed video. During playback: A pauses, B returns, left/right seeks, shoulders seek farther, up/down adjusts volume, X changes aspect, START shows information and SELECT shows controls. X/Y on a library entry opens options. Files are reused for offline viewing; unavailable images use existing generated artwork.

**Online viewing is deliberately unavailable.** Real RG351MP Wi-Fi tests and user feedback showed long buffering stalls. Even an older cached/custom catalog containing `stream_url` cannot expose that action. This does not change ordinary Media/IPTV playback. Network permission under Free Games controls explicit catalog refresh/download, not local viewing.

## Catalog and permissions

`resources/demoscene/catalog.json` contains ten recordings:

- Brain Control: Timba in OldskoolLand, Terra Incognita, Icemachine Revolution, Vanity Fair, Underground, The Icemachine, Good Evening and Shockwave. Author-provided video downloads at https://www.braincontrol.org/ . These entries describe personal downloads offered by the author, not a Creative Commons or general redistribution grant. RetroRun does not mirror or bundle the recordings.
- Second Reality — Future Crew (1993): the Wikimedia Commons recording page identifies it as PD-author: https://commons.wikimedia.org/wiki/File:Future_Crew_-_Second_Reality_(1993)_(60fps)_(iw17c70uJes).webm . The catalog downloads Commons' MPEG-4/MP3 MOV derivative.
- Torus Minimal — Dr.KBAHT (2007): a short FreeBASIC graphics/music recording under CC BY-SA 4.0: https://commons.wikimedia.org/wiki/File:Torus_Minimal.webm . Attribution and license accompany downloads. This is a recording, not a DOS binary.

All ten exact files were fetched, size/hash checked and codecs/dimensions inspected on the development machine. That does not establish full playback quality for every recording on every target. Source/license information is visible in the UI and saved with installation.

Managed packages occupy `Free Games` within the demo root, indexed by `.retrorun-free-games.xml`. Existing user folders, metadata, saves and original content are not overwritten. There are no automatic updates or deletions.

Optional `demoSceneCatalogUrl` in `launcher.xml` accepts an HTTPS catalog, including GitHub raw content. Refresh validates/caches it atomically; failed refresh preserves the last valid catalog. Without a URL the bundled catalog remains available. Ordinary Free Games has its own independent feed/cache.

## Add a local recording

Default location: `demoscene` alongside the configured DOS ROM directory, normally `/roms/demoscene/`. Without a DOS configuration it defaults to that path. **X → Demo library path** changes `demoScenePath` in existing launcher settings. Relative paths resolve against the systems configuration directory. Select **Refresh library** after adding files.

```
/roms/demoscene/
└── My recording/
    ├── recording.mp4
    ├── metadata.xml     # optional standard ES gameList/game metadata
    ├── cover.png        # optional
    └── demo.xml         # only necessary to choose among several content files
```

A folder with one MP4/WebM/MKV/MOV/AVI/MPG/MPEG file is discovered automatically. Actual decoder compatibility matters; an extension alone is not a guarantee. For several files, specify `<demo><content>recording.mp4</content></demo>`. Standard ES `gamelist.xml` at the root or `metadata.xml` within the folder supplies name, developer, release date, description, image and existing video-preview metadata. Favorites and played history remain scoped to Demo Scene.

The standalone demo player reuses Media with software decoding, DRM output and mpv `sw-fast`, two decoder threads. On the inspected MP, VP9 MPP was unsupported and H.264 MPP crashed, so demos do not use that hardware path. No runtime transcoding, YouTube extractor or new dependency is introduced. Ordinary IPTV retains its existing player configuration.

## Extend the download catalog

Use schema version 1 and existing Free Games fields: unique ID, title, description, developer, verified source/license/notice, exact HTTPS download URL, lowercase SHA-256, download size, version, `system: "demoscene"`, `media_type: "video"`, `archive_type: "none"`, `install_mode: "direct"`, safe relative `launch_file`, `max_unpacked_bytes` and 14-digit ES `release_date`. See the bundled catalog for real examples. `stream_url` is ignored. Reverify permission, exact file/hash and target compatibility before adding entries; do not infer redistribution rights from a third-party collection.

## Optional local DOS content

User-supplied native DOS folders remain supported through installed DOSBox Pure and existing RetroRun launch/session handling; they are labelled `(DOS)` to distinguish them from recordings. Never execute DOS binaries directly on Linux. Missing cores produce a notification. Existing examples under `docs/examples/demoscene/Second-Reality/` demonstrate startup choice and isolated per-demo settings, not verified RK3326 performance or redistributed content.

Native Second Reality/Unreal test packages were removed from the shipped download catalog after slow playback and setup issues. Old development content is not needed for the video feature. Do not delete a user's unrelated DOS content while cleaning a test installation. The local H.264 Second Reality playback proof can be adopted as the installed catalog recording instead of keeping a duplicate “Video test” entry.

## Performance and verification

Discovery/preparation/downloads run in existing worker subprocesses; cancellation, bounded metadata and existing caches are reused. Rendering does not scan directories or perform downloads. SDL textures remain on the UI thread. No account, daemon, tracking or new runtime dependency.

A bounded physical H.264 test showed zero drops in three samples, and the user accepted local playback. A short Timba online sample also had zero observed drops, but heavier recordings repeatedly buffered and the user reported unacceptable stalls; online playback was consequently removed. Full viewing of every video and long-running playback/resource behavior remain hardware checks. See `DEMO-SCENE-VALIDATION.md` for actual checks and limits.

## Download destination and previews

Download asks for SD1, SD2, or the configured custom folder. Each detected card
shows free space and read-only status. Foreign cards stay read-only; choose a
writable card instead. A successful download switches the demo library path to
that destination and refreshes it immediately. No game-catalog card selection is changed.
All ten bundled catalog entries have source-attributed preview URLs, fetched
only after stable selection and cached using the existing preview cache. Merely
browsing never downloads a video. Source verification is recorded separately
in `demoscene-preview-sources.json`; author preview bytes are not bundled.
