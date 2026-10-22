# System and Activity logos

From [Art Book Water](https://github.com/navy1978/es-theme-art-book-water),
revision `0690693df4211bc940e944c96ee8d49247867e71`. Original SVGs are retained in
`assets/art-book-water/logos/` in the launcher repository. PNGs are generated
by `tools/import-art-book-water.py` with transparent backgrounds, preserved
aspect ratios and a 768×384 maximum. No SVG engine runs on the handheld.

Artwork originates from Art Book Next by Anthony Caccese and contributors,
which credits Dan Patrick's console-logo collection. The assets remain under
CC BY-NC-SA 2.0, separate from launcher code. Preserve the notices in the theme's
licenses directory. `manifest.json` records source/output hashes and conversion.
`auto-lastplayed.png` and `imageviewer.png` label Activity collections.
The previous ES-DE system-graphics-mini asset collection has been replaced.

The additional `settings.png`, `about.png`, `logs.png`, `scripts.png` and `file-manager.png` are prepared by
`tools/prepare-tools-logos.py`; their outlined SVGs and separate provenance
manifest live in `assets/retrorun-tools/`. They use Changa One Italic by
Eduardo Tunni (SIL OFL 1.1). Settings reuses the gear in the upstream tools
logo; About, Logs, Scripts and File Manager use original geometric icons. The importer preserves
these additional files. See also the theme's Changa One license notice.

2026-10-22: Activity and Tools wordmarks are prepared together by the existing
SVG/font build tool: Settings, About, Logs, Scripts, File Manager, Last Played,
Screenshots and RetroAchievements. All use the same Changa One Italic glyph
scale, 22-unit icon box, 5-unit gap and shared canvas. The three additional
Activity symbols are original geometric RetroRun drawings. Upstream originals
remain retained; generated overrides and hashes are in assets/retrorun-tools.
The red right-hand illustrations are unchanged.
