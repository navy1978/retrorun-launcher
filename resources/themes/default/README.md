# Default RetroRun theme assets

`icons/systems/` contains the complete ES-DE system-graphics-mini collection,
with pinned upstream revision, file hashes and provenance in SOURCE.md/manifest.json.
`icons/status/` contains pre-rendered Tabler PNGs, with the MIT notice in licenses/.
System icons are loaded lazily and cached in two bounded texture slots.

START → Animations: ON/OFF changes floating/switching effects immediately and
saves the choice in `launcher.xml` beside the systems configuration. Saved
preferences take precedence over `RETRORUN_SYSTEM_ANIMATIONS=1`, which remains
an optional first-run default. Without either, rendering is static. Effects use a
280 ms transition and ignore additional direction inputs during that transition.

The current default theme layout and colors are implemented in the C++ views.
There is no theme.xml parser yet. Assets live here so a future native theme or
EmulationStation adapter can replace them without coupling icons to the OS UI.
