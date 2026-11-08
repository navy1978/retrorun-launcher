# Menu icons

Icon-only exports of the groups in `assets/retrorun-tools/*.svg`, prepared by
`tools/prepare-menu-icons.py` with host CairoSVG. Original source files and
licenses are retained; see `licenses/retrorun-tools.md` and
`licenses/art-book-water.md`. PNGs contain no baked-in menu lettering.

Original RetroRun symbols: About, Logs, Scripts, File Manager, Last Played,
Screenshots, RetroAchievements, Internet, Diagnostics and Continue Playing.
Settings derives from Art Book Water / Art Book Next, CC BY-NC-SA 2.0.
All supplied menu symbols retain CC BY-NC-SA 2.0 attribution.

Backup & Restore uses the original vector `assets/retrorun-tools/backup-icon.svg`,
with the existing menu icon canvas/stroke scale and real translated menu text.
Its PNG export is generated offline using the existing `theme-raster` utility.

Internet Archive and Media have original icon-only vectors in
`assets/retrorun-tools/internet-archive-icon.svg` and `media-icon.svg`. They use
the same 256 px canvas, white 1.8-unit stroke and rounded caps as the existing
menu symbols. Export offline with the existing utility:
`theme-raster INPUT.svg OUTPUT.png 256 256`. No lettering is baked into these
row icons; the labels remain real translated text.

Demo Scene (wireframe cube), Free Games (gamepad/download) and Diagnostics
(system pulse) are original RetroRun vector symbols in
`assets/retrorun-tools/{demoscene,free-games,diagnostics}-icon.svg`, exported
offline with theme-raster at 256×256. No baked-in text or runtime SVG work.
