# Tools wordmarks

Settings, About, Logs, Scripts and File Manager match the Art Book Water collection logos using
Changa One Italic by Eduardo Tunni. The original font is credited by Art Book
Next and is licensed under SIL OFL 1.1; the font copyright/license is retained
in `resources/themes/default/licenses/changa-one-OFL.txt`.

Settings reuses the first (gear) path of Art Book Water's `assets/logos/tools.svg`
at revision `0690693df4211bc940e944c96ee8d49247867e71`, derived from Art Book Next,
under CC BY-NC-SA 2.0. About, Logs, Scripts and File Manager use original RetroRun geometric icons.
These five matching logos are supplied under CC BY-NC-SA 2.0. Existing upstream
notices remain in the theme license directory. See `manifest.json` for hashes.

To regenerate, install fontTools and CairoSVG in a host-only virtual environment
and run `python tools/prepare-tools-logos.py --font /path/to/ChangaOne-Italic.ttf`.
The unmodified font is available in Art Book Next at
`_inc/fonts/ChangaOne-Italic.ttf`; it is not shipped to the handheld. Source SVGs
contain outlined lettering and the runtime loads only the prepared PNGs.

2026-10-22: Activity and Tools wordmarks are prepared together by the existing
SVG/font build tool: Settings, About, Logs, Scripts, File Manager, Last Played,
Screenshots and RetroAchievements. All use the same Changa One Italic glyph
scale, 22-unit icon box, 5-unit gap and shared canvas. The three additional
Activity symbols are original geometric RetroRun drawings. Upstream originals
remain retained; generated overrides and hashes are in assets/retrorun-tools.
The red right-hand illustrations are unchanged.

2026-10-22: Activity and Tools now render icon-only PNGs from `icons/menu/` next
to real, translated SDL_ttf text (shared 20 px menu style). The retained wordmark
exports are legacy assets and are no longer used by these menu rows. Icon-only
SVGs are extracted from the same source groups using `tools/prepare-menu-icons.py`
and exported with host CairoSVG; no SVG renderer/font tooling is installed on
the handheld. Original license/provenance applies to derived icons. Internet,
Diagnostics and Continue Playing are original RetroRun geometric drawings,
provided under CC BY-NC-SA 2.0 alongside the existing menu symbols.

Backup & Restore: `backup-icon.svg` is an original RetroRun icon using the same
22-unit content area, two-unit white strokes and transparent 26-unit canvas.
It has no baked-in lettering. Rasterize explicitly with the existing build-test
`theme-raster` utility to `resources/themes/default/icons/menu/backup.png` at
256x256. No image generation, new font or runtime SVG dependency is required.

Ports (19 November 2026): original white geometric windows/gamepad icon, same 1.8-unit strokes and transparent canvas as Free Games. Source ports-icon.svg, rasterized by theme-raster at 256px. Same CC BY-NC-SA 2.0 terms as the other original menu icons.
