# Supplied console blueprint catalog

Imported from the maintainer's single 1536×1024 RGBA PNG sheet (24 drawings).
No separate PNG/ZIP set was supplied at import time. The importer splits the
sheet along visually inspected gutters, avoiding controllers and captions.
All captions, fine outlines and remaining RGBA pixels are preserved exactly.
No regeneration/redraw, recoloring, resampling or alpha threshold is used
for the baseline sheet. The later supplied Mega Drive/Arcade correction is
described below.

## Current configured IDs

The live RG351MP `es_systems.cfg` and RetroRun OS source catalog were compared;
both contain exactly these 13 IDs. Launcher desktop examples are a subset.
This table describes configured systems, not merely artwork filenames.

| Configured ID | Resolved theme artwork |
| --- | --- |
| `gb` | `systems/gb/console.png` |
| `gbc` | `systems/gbc/console.png` |
| `gba` | `systems/gba/console.png` |
| `snes` | `systems/snes/console.png` |
| `psx` | `systems/psx/console.png` |
| `megadrive` | `systems/megadrive/console.png` |
| `mastersystem` | `systems/mastersystem/console.png` |
| `gamegear` | `systems/gamegear/console.png` |
| `segacd` | Missing in supplied sheet; existing clean fallback |
| `sega32x` | Missing in supplied sheet; existing clean fallback |
| `atari2600` | `systems/atari2600/console.png` |
| `nes` | `systems/nes/console.png` |
| `dreamcast` | `systems/dreamcast/console.png` |

No configured IDs in this catalog require shared artwork aliases. The previous
example `genesis` alias was removed from the default XML because that ID is not
configured. Generic XML alias support remains intact and tested; no new IDs or
system-specific rendering conditions were introduced. `ngp`/`ngpc` are absent.
`pcengine` and `tg16` are currently artwork keys only, with separate supplied
regional drawings, not newly enabled systems or active aliases.

## Additional supplied drawings

These 13 artwork keys are retained for future use, without adding OS systems,
ROM directories or cores: `n64`, `nds`, `saturn`, `ps2`, `psp`, `psvita`, `xbox`,
`xbox360`, `atarilynx`, `pcengine`, `neogeo`, `tg16`, `wonderswan`.
They use the same `systems/<artwork-key>/console.png` convention. All 24 drawings
are imported; none were silently substituted for missing hardware.

## Technical checks and cleanup

Source sheet and every output are valid RGBA PNGs with genuine alpha-zero
background pixels. Output PNGs are reopened and compared byte-for-byte against
the expected cropped RGBA pixels. Original color/alpha values and artwork
proportions remain unchanged; unused source RGB may look red in a viewer that
ignores alpha, but SDL composites it correctly.

Only completely transparent outer rows/columns were trimmed for: `megadrive`, `snes`, `nes`, `n64`, `gb`, `gba`, `gbc`, `nds`, `mastersystem`, `dreamcast`, `ps2`, `psp`, `xbox`, `xbox360`, `neogeo`, `wonderswan`.
No glow/background removal, line cleanup or AI editing was performed for this
set. The new sheet crops replace the earlier separate Mega Drive/GBA variants.
Captions embedded in the sheet are deliberately retained as supplied.

## Files and reproduction

- `assets/console-blueprints/sheet.png`: untouched original supplied sheet.
- `assets/console-blueprints/manifest.json`: source/output SHA256, exact crop
  rectangles and dimensions for all 24 drawings.
- `tools/import-console-blueprints.py`: deterministic offline import; Pillow is
  needed only on the asset-preparation host, with no new runtime dependency.
- `resources/themes/default/systems/*/console.png`: 24 imported drawings; 22 new
  artwork paths, two replacements. Collection/individual provenance notices
  and `console-artwork.xml` updated.
- `tests/SystemListViewTests.cpp`: extra real 640×480 compositions.
- Documentation/checklist updated. No renderer, layout, input, launch, ROM
  scanning, runtime, service or cache code changes in this import.

Reproduce from the repository root using a host with Pillow installed:

```sh
python3 tools/import-console-blueprints.py
```

The existing two-entry texture cache, selected theme-color modulation and
aspect-fit preview box are unchanged. Missing images remain clean.

## Verification

24 PNG outputs verified losslessly; all drawings reviewed in an alpha-composited
contact sheet. Native Linux targeted navigation/console-artwork/SystemListView
tests: 3/3 pass, 0.50 seconds. Native and RG351MP SDK builds pass. Real SDL
640×480 screenshots reviewed for portrait Game Boy, landscape GBA, Mega Drive,
PlayStation and Dreamcast; no list/count/footer/tab overlap or opaque backdrop.
Rapid switching/tint/cache regression tests continue to pass.

The later maintainer correction supplies the missing Arcade cabinet. Its tall
preview is now verified at 640×480 using test-only data; no Arcade ID has been
added to the production system configuration. Physical acceptance remains a
separate check.
No commit/push is performed.

## Later Mega Drive / Arcade correction and white logos

The maintainer supplied a second 2079×756 PNG with the correct Mega Drive and
Arcade cabinet. It is retained unchanged as
`assets/console-blueprints/megadrive-arcade-correction.png`.
`tools/import-console-blueprint-correction.py` separates the two drawings and
removes the fully opaque black matte without thresholding: alpha is max(R,G,B),
foreground RGB is normalized by that alpha. Every nonblack pixel survives;
recompositing against black reproduces each source pixel within one RGB level.
Only fully transparent outer margins are then trimmed. No AI/redraw is used.
Exact crops, output hashes and validation are in `correction-manifest.json`.
The main importer reapplies this correction after splitting the baseline sheet.
The baseline manifest describes the original sheet; correction-manifest entries
take precedence for the current Mega Drive, and add Arcade.

Current collection: **25 drawings**, including updated `systems/megadrive/console.png`
and new `systems/arcade/console.png`. Configured-ID mappings remain unchanged
(11/13 covered, Mega CD and 32X absent); Arcade is an additional inactive asset.
It is never substituted for an unrelated production system.

Per the latest maintainer request, left-side selected logos are white again.
`SystemListView` explicitly establishes neutral texture modulation for every
logo; the selection bar and right-side console drawing retain red. Layout,
preview bounds, controllers, cache and count placement stay unchanged.

Native targeted tests pass (3/3, 0.55 s), with repeated selection and white-logo
pixel assertions. The corrected wide Mega Drive and portrait Arcade snapshots
were inspected at640×480, including background transparency and footer/count
clearance. Replacing the production catalog with test-only Arcade data is not
part of deployment. No automatic commit/push.
