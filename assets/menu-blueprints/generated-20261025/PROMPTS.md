# Browser menu illustrations — 2026-10-25

Generated as two new standalone raster PNGs with the built-in imagegen tool.
Style reference only: maintainer-provided
`assets/menu-blueprints/replacement-20261023/sheet.png`.
The approved existing illustrations were not modified or regenerated.

Shared brief: red etched CAD/technical line art, restrained line-edge glow,
faint internal grid, isometric hardware perspective, transparent background,
wide angular uppercase block caption matching the supplied sheet. No white/gold
accents, opaque background, decorative frame or large shadow. Square composition,
subject above caption, readable within the existing 640x480 layout.

- Internet Archive: archive building with three columns, network globe and small
  document stack; exact caption `INTERNET ARCHIVE`.
- Media: portable handheld with a play triangle, filmstrip and small speaker /
  music-note detail; exact caption `MEDIA`.

Source PNGs preserve generated alpha. `tools/prepare-browser-artwork.py` trims
only empty alpha margins and applies aspect-fit downsampling onto the existing
640x640 transparent runtime canvas. Source/output SHA-256 hashes and dimensions
are recorded in `manifest.json`. Pillow is offline preparation tooling only.
