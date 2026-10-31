# Menu illustrations

The current active Tools illustrations (Settings, About, Logs, Scripts, File
Manager, Diagnostics and Backup & Restore) come from the maintainer-supplied
replacement sheets of 2026-10-23. Sources, explicit crop boxes, dimensions and
SHA-256 hashes are retained in `assets/menu-blueprints/replacement-20261023/`.

Reproduce with `tools/import-menu-blueprints-replacement.py` (Pillow is an offline
asset-preparation dependency only). Crops preserve the supplied drawings and
captions. Black-background cleanup inverts matting without a darkness threshold;
recompositing recovers the original RGB within one channel level. No artwork was
redrawn, regenerated or recolored. All runtime outputs have a shared 640x640 RGBA
canvas. Aspect ratio is preserved; only the larger standalone Backup illustration
is downsized to fit. The transparent padding is handled by the existing cached
visible/optical bounds in the renderer.

Earlier supplied sheets and generated Internet/Diagnostics variants remain in
`assets/menu-blueprints/` as historical source material and attribution. They are
not the active replacements above. The old Internet router illustration remains unused legacy source material.

Internet Archive and Media (2026-10-25) are new generated illustrations matching
the supplied replacement sheet as a style reference. Their source PNGs, brief
and preparation/hash manifest are in `assets/menu-blueprints/generated-20261025/`.
Reproduce runtime exports with `tools/prepare-browser-artwork.py` (offline Pillow).
Only empty alpha margins are trimmed; aspect ratio and generated alpha are
preserved on the common 640x640 canvas. Existing approved illustrations are
unchanged. The runtime uses the same visible-bounds cache and generic animator.

2026-10-31 refinement: dedicated Emulator Test Suite illustration and revised
solid arcade captions for Internet Archive/Media. Built-in imagegen outputs and
prompts are retained in `assets/menu-blueprints/refinement-20261031/`; runtime
exports are aspect-preserving 640px PNG reductions (alpha retained). Other
approved illustrations are unchanged. The old browser import script reproduces
the October 25 versions only, not these replacements. The new white checklist
row icon is authored SVG (`assets/retrorun-tools/emulator-tests-icon.svg`), exported
with the existing `theme-raster` utility at 256px.

All Activity/Tools illustrations have shared acquisition/breathing/scan/glitch
behavior plus their configured lightweight profile. Archive, Media, Emulator
Tests and Last Played now have compact data, equalizer, checklist and history
markers respectively. All obey UI Animations OFF and existing clipping.
