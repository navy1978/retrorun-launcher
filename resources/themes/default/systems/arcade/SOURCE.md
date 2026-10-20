# Maintainer console-artwork correction

Supplied Mega Drive + Arcade raster sheet, 2026-10-20.
Source: assets/console-blueprints/megadrive-arcade-correction.png.
Exact crop/verification: assets/console-blueprints/correction-manifest.json.
No redraw or regeneration. The supplied PNG had fully opaque black background.
Offline unmatting uses alpha=max(R,G,B) and normalized foreground RGB, preserving
every nonblack source pixel without a darkness threshold. Compositing on black
reconstructs the original within one RGB level. Source remains untouched.
