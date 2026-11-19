## Active revision — 8 November 2026

The active artwork manifest is `assets/artwork-harmony-20261108/manifest.json`.
After user review, conservative edits preserve the original compositions with
brighter continuous contours; exact prompts are in `original-composition-review/prompts.json`.
The first trial is superseded and retained only as historical provenance.
Runtime derivatives preserve alpha and proportions; no device-side generation.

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

2026-10-25: Internet Archive (archive building) and Media (screen/play symbol)
are original RetroRun icon-only geometric vectors, provided under the same
CC BY-NC-SA 2.0 terms as the other original menu symbols. Their source SVGs
remain in `assets/retrorun-tools/`; row text is rendered by SDL_ttf.

2026-10-31: Emulator Test Suite uses an original checklist SVG menu symbol,
under the same CC BY-NC-SA 2.0 terms. The corresponding red technical artwork
and revised Internet Archive/Media captions were prepared with built-in imagegen;
source, prompts and checksums are retained under
`assets/menu-blueprints/refinement-20261031/`.

The original icon-only wireframe cube (Demo Scene), gamepad/download (Free
Games) and system pulse (Diagnostics), added 2026-11-08, follow the same
CC BY-NC-SA 2.0 terms as the other RetroRun menu symbols. SVG sources are
retained in assets/retrorun-tools and exported offline.

2026-11-08: the coordinated fine-line menu illustrations and SD1/SD2 cards are
new built-in image_gen outputs using the existing approved console family only
as style reference. Sources, prompts, and SHA-256 hashes are retained under
`assets/artwork-harmony-20261108/`. Existing menu row SVG icons are unchanged.

Ports (2026-11-19): original geometric menu icon by RetroRun, under the same CC BY-NC-SA 2.0 terms. The generated technical illustration, exact prompts, reference and source/runtime hashes are retained in assets/ports-20261119; preparation preserves generated alpha and proportions.
