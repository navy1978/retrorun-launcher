# Default RetroRun theme assets

`icons/systems/` contains the complete ES-DE system-graphics-mini collection,
with pinned upstream revision, file hashes and provenance in SOURCE.md/manifest.json.
`icons/status/` contains pre-rendered Tabler PNGs, with the MIT notice in licenses/.
Only visible system icons are loaded and cached in seven bounded texture slots.

The current default theme layout and colors are implemented in the C++ views.
There is no theme.xml parser yet. Assets live here so a future native theme or
EmulationStation adapter can replace them without coupling icons to the OS UI.
