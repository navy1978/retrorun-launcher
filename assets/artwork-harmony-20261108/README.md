# Coordinated fine-line artwork, 8 November 2026

24 accepted transparent source PNGs produce 25 runtime resources; Arcade and
MAME intentionally share one cabinet illustration. All generation/editing used
the built-in image_gen tool. Discarded variants remain outside this repository.

- `style-reference.png`: the five approved existing console illustrations on a
  dark review background, used only as style references; runtime originals unchanged.
- `audit.json`: before-hashes and decisions for all 53 raster illustrations plus
  the two previously procedural SD illustrations.
- `plan.json`: intended subject/anatomy briefs and first-pass layout constraints.
- `prompts.json`: exact generation and accepted edit prompts. SD2 was edited from
  SD1 rather than independently composed; its final numeral edit used final SD1.
- `manifest.json`: current sources, output paths, SHA-256 hashes and output sizes.

Reproduce the bounded runtime derivatives with
`python3 tools/prepare-artwork-harmony.py`. ImageMagick is an offline preparation
tool, not a runtime dependency. The script downsizes proportionally, adds only
transparent padding, strips derivative metadata, and preserves RGBA transparency.
Masters remain untouched. Do not flatten onto black, threshold away fine alpha,
stretch a console, or recolor each theme into separate copies.

The current renderer handles optical fitting, a two-illustration texture cache,
shared animations and one-time Neon Blue/Green tinting. SD1/SD2 now enter that
same resolver, with the original native outline retained as a missing-theme
fallback. No device-side generation or additional per-frame processing is added.

Read `docs/artwork-style-guide.md` before generating future additions; compare at
640×480 using `artwork-style-preview OUTPUT_DIRECTORY` (BUILD_TESTING target).
The small white SVG navigation icons are a separate retained asset family.
