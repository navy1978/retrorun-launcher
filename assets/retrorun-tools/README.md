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
