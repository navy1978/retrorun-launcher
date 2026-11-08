# Demo Scene validation

## Current behavior (2026-11-08)

Tools contains title-case Free Games and Demo Scene, followed by Logs and About. Demo Scene lists ten verified recordings before download; explicit download, checksum verification, cancellation, immediate local discovery and offline playback reuse existing workers and Media. Online viewing was removed after real-device buffering feedback. Legacy catalog `stream_url` values cannot restore the action. Native local DOS folders remain optional; obsolete development downloads should be removed from the test library separately from user content.

Demo Scene, Free Games and Diagnostics have distinct original white vector row icons (wireframe cube, gamepad/download and system pulse). Existing neon illustrations, themes, navigation and animation geometry are unchanged. Vectors and offline PNG exports are retained in source; no runtime asset generation or new dependency.

## Automated checks

- Native Linux: **13/13 targeted tests passed**, 151.11 seconds: navigation-repeat, navigation, application-media-epg-playback, application-media-epg, application-media, application-navigation, application-demoscene, application-demoscene-catalog, application-demoscene-video, application-free-games, demoscene, media-player and free-games.
- Final follow-up: **4/4 passed**, 28.47 seconds (application-demoscene-catalog, application-demoscene-video, media-player, free-games), after removing the remaining streaming model fields.
- Native Linux, macOS launcher and ARM SDK launcher/services/backend builds succeed. Existing development/VM clock-skew warnings do not represent a new compiler failure.
- Catalog tests use original dummy content and local TLS, not third-party servers. They cover no download on browse, exact bytes/checksum, cancellation/stage cleanup, missing storage, generated startup/metadata files, immediate scanner discovery, installed offline access and malformed video/media data. An old catalog containing a streaming field is intentionally used to ensure it cannot expose online playback.
- SDL video tests use a fake mpv executable and verify software/DRM/sw-fast flags, repeated local playback, pause/seek/volume/aspect and return without changing IPTV channels or launching a DOS core. Browser screenshots use 640×480; final Tools icons and download-only actions were captured and visually inspected.
- Existing full-suite baseline failures from before this feature are documented in the preceding Free Games work; no new full-suite pass is claimed here.

## Source media validation

All ten exact download files were fetched and checked for size, SHA-256, actual codecs, dimensions and audio on the development machine. Eight are original Brain Control author links, two are Commons MPEG-4/MP3 derivatives. Broken links were excluded. Author-provided personal video download permission is not described as CC/general redistribution; no recordings are bundled or mirrored.

## Actual RG351MP evidence

- User accepted local Second Reality H.264/AAC playback, 640×480, ~29.97 FPS. Three bounded-test samples showed zero output/decoder drops, near-zero reported A/V offset and active stereo audio; not a full 16-minute viewing.
- Short Timba HTTPS test: at 1.9/16.7 seconds, reported 30 FPS, zero output/decoder drops, A/V offsets 0.000003/0.000091 seconds, 44.1 kHz MP3 stereo. This was not representative of all network conditions.
- Terra Incognita repeatedly buffered: 25 seconds of content took ~56.6 seconds wall time. Torus Minimal's ~10-second recording completed. User subsequently reported long online stalls, leading to removal of Watch online rather than a claim of reliable streaming.
- VP9 MPP was unsupported and H.264 MPP crashed in the inspected runtime. Standalone demos use software decode, DRM, sw-fast scaling and two decoder threads. Ordinary IPTV is unchanged.

## Remaining physical checks

The 2026-11-08 cleanup revision has not yet been transferred because the test handheld is offline. On reconnection: confirm no running game/player, back up current owned deployment, install matching binaries/resources, remove only identified legacy DOS/test artifacts, adopt the verified local H.264 trial as the installed Second Reality recording without redownload, verify all ten catalog entries and local play/return. Do not remove user-added content, unrelated ROMs, saves, or user settings.

Full physical viewing/audio quality of every recording, long-running resource behavior and every failure condition on actual Wi-Fi/storage remain unverified. Missing poster URLs use existing generated artwork. Native DOS playback performance is not claimed.
