# Default RetroRun theme assets

`icons/systems/` contains Art Book Water system/collection logos converted from
SVG to bounded transparent PNGs. Source revision, original/output hashes and
attributions are in SOURCE.md/manifest.json and licenses/. SVGs and the importer
are retained in the repository for host-side regeneration; no SVG renderer ships.
`icons/status/` contains pre-rendered Tabler PNGs, with the MIT notice in licenses/.
System/collection logos are loaded lazily into six bounded visible-row slots.
Systems, Activity collections and Tools share static vertical logo rows. Row
height depends on the viewport rather than the number of entries; the visible
block starts below the header/counters and stays above the footer.
Activity/Tools use icon-only assets in `icons/menu/` and real translated menu
text. Supplied technical illustrations remain the preferred right-side previews.
A cached icon preview is used only for new entries lacking an illustration;
no lettering is embedded in the small row icons. Legacy wordmarks remain as source assets, with provenance in
`assets/retrorun-tools/`.

START → Animations: ON/OFF changes floating/switching effects immediately and
saves the choice in `launcher.xml` beside the systems configuration. Saved
preferences take precedence over `RETRORUN_SYSTEM_ANIMATIONS=1`, which remains
an optional first-run default. Without either, rendering is static. Effects use a
280 ms game-page transitions. Static system/collection rows have no floating
or switching animation and never request continuous redraw.

The current default theme layout and colors are implemented in the C++ views.
There is no theme.xml parser yet. Assets live here so a future native theme or
EmulationStation adapter can replace them without coupling icons to the OS UI.
