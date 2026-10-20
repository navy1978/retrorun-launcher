# Console blueprint collection

The RetroRun maintainer supplied the 24-drawing raster sheet on 2026-10-20.
The baseline console.png files are lossless RGBA crops of that sheet, including
its original console captions. No redraw, regeneration, recoloring, thresholding
or image resampling was used. Only wholly transparent outer margins were trimmed.

Original sheet: assets/console-blueprints/sheet.png.
Reproducible import: tools/import-console-blueprints.py (Pillow, offline only).
Crop coordinates, dimensions and SHA-256: assets/console-blueprints/manifest.json.
Configured IDs, unused artwork and missing systems: docs/console-artwork-catalog.md.

The sheet's original fine lines and alpha are preserved. Unused source RGB in
fully transparent pixels can resemble a red cloud in alpha-ignoring viewers;
normal SDL alpha compositing correctly reveals the launcher background.

The later Mega Drive/Arcade correction takes precedence for those two assets;
see their individual SOURCE.md notices and correction-manifest.json. Its opaque
black matte required threshold-free alpha extraction, without redrawing.
