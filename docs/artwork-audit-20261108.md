# Artwork audit — 8 November 2026

Reviewed all 53 shipped illustration PNGs plus the two procedural storage-card drawings. Extra uses Media, Free Games and Demo Scene from the shared Tools namespace. Small white navigation icons remain a separate unchanged SVG family.

**Revised after user review:** first-trial subjects and faint strokes were rejected.
The active manifest now uses conservative edits of the original committed
compositions for 22 drawings, plus the matched SD pair. The first trial is retained
in `trial-1-manifest.json` for provenance, not runtime use. A common stroke prompt
is an art-direction target, not proof of identical generated line widths.

**Result:** 24 newly generated source drawings, 25 updated runtime resources (Arcade/MAME share one drawing); 30 existing system drawings retained byte-for-byte. The five named references remain untouched. Legacy bundled Continue Playing/Internet drawings were also reviewed; their menu availability is unchanged.

| Area | Image | Decision | Reason |
|---|---|---|---|
| systems | arcade | replace | Cabinet caption too large/hollow and strong edge echoes. |
| systems | atari2600 | retain | Approved reference: fine vents, slightly stronger silhouette and balanced console/joystick proportions. |
| systems | atarijaguar | retain | Retain accurate broad case and complex keypad controller; fine hardware detail stays subordinate to the silhouette. |
| systems | atarilynx | retain | Wide handheld proportions and restrained screen/button seams already match the technical family. |
| systems | atomiswave | retain | Dense ventilation reflects the hardware; individual lines remain fine, with no broad glow or filled panels. |
| systems | dos | retain | CRT, desktop and keyboard form one coherent technical group; fine keyboard detail is intentional and legible. |
| systems | dreamcast | retain | Approved reference: stable console/controller balance, fine disc-lid details and restrained wordmark. |
| systems | gamegear | retain | Landscape body and sparse control contours match the other retained handhelds; no heavy luminous border. |
| systems | gb | retain | Recognizable vertical shell and sparse internal details; the existing Nintendo wordmark is retained as identity. |
| systems | gba | retain | Wide handheld silhouette and transparent screen retain a consistent contour hierarchy. |
| systems | gbc | retain | Vertical body and simple controls already use the correct outline/detail contrast. |
| systems | mame | replace | Shares the Arcade drawing; keep one coherent cabinet derivative. |
| systems | mastersystem | retain | Low broad console and separate rectangular controller have coherent perspective and fine single contours. |
| systems | megadrive | retain | Approved reference: technical vents and disc/cartridge contours are fine; major silhouette is only mildly stronger. |
| systems | n64 | retain | Console and distinctive three-grip controller retain correct proportions and fine hardware contours. |
| systems | naomi | retain | Detailed board enclosure uses fine technical ventilation rather than thick tubes; retain this hardware-specific density. |
| systems | nds | retain | Two screens, hinge and stylus remain recognizable with sparse transparent detail and no bloom. |
| systems | neogeo | retain | Broad console, top cartridge area and controller form a balanced low horizontal composition. |
| systems | neogeocd | retain | Previously refined CD console already has thin tray/control detail, restrained contours and a compact caption. |
| systems | nes | retain | Approved reference: simple solid geometry, fine inner edges and modest original identity block. |
| systems | ngp | replace | Balance handheld outline weight and caption with approved handheld/system family. |
| systems | ngpc | replace | Balance handheld outline weight and caption with approved handheld/system family. |
| systems | pcengine | retain | Compact console/controller group is proportional and uses restrained linework with clear separation. |
| systems | ps2 | retain | Tall console plus controller intentionally retain a vertical composition; fine outlines and compact PS2 identity are coherent. |
| systems | psp | retain | Landscape shell, screen and controls use a consistent technical outline without broad luminous shading. |
| systems | psvita | retain | Retain the accurate wide handheld shell and balanced controls; existing fine-line treatment is coherent. |
| systems | psx | retain | Disc lid, console case and controller have consistent perspective and fine internal contour weight. |
| systems | saturn | retain | Three-quarter console and controller use quiet hardware seams and restrained edge emphasis. |
| systems | sega32x | replace | Dense stacked hardware with disproportionately tiny caption. |
| systems | segacd | retain | Previously refined stacked hardware already has thin tray/vent details and a subordinate compact caption. |
| systems | snes | retain | Approved reference: balanced console/controller mass, fine inner seams and restrained external emphasis. |
| systems | tg16 | retain | Compact console and controller retain their hardware proportions; the tall original wordmark is an intentional identity feature. |
| systems | virtualboy | replace | Strong headset/controller contours and uneven caption hierarchy. |
| systems | wonderswan | retain | Tilted wide handheld and sparse controls match the retained portable family without thick border glow. |
| systems | xbox | retain | Retain recognizable original-console case and technical vent details; no opaque face or tube-like contour. |
| systems | xbox360 | retain | Vertical tower and compact controller retain fine contours and an appropriately separated identity block. |
| activity | auto-lastplayed | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| activity | auto-retroachievements | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| activity | continue-playing | replace | Large coarse filled detail and caption dominate surrounding Activity artwork. |
| activity | imageviewer | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | about | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | backup | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | demoscene | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | diagnostics | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | emulator-tests | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | file-manager | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | free-games | replace | Gift graphic and caption proportion inconsistent with console references. |
| tools | internet | replace | Heavy luminous Wi-Fi bars and large caption; legacy illustration also audited. |
| tools | internet-archive | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | logs | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | media | replace | Keep multimedia metaphor, align technical stroke/spacing with the family. |
| tools | scripts | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| tools | settings | replace | Harmonize line weight, caption hierarchy and visual mass across the menu family. |
| systems | storage-sd1 | replace procedural illustration | Use the same cached raster family, theme resolver and animations as consoles; retain procedural fallback for third-party themes. |
| systems | storage-sd2 | replace procedural illustration | Use the same cached raster family, theme resolver and animations as consoles; retain procedural fallback for third-party themes. |

## Validation

The real SDL views produced 162 final screenshots at 640×480 across Default, Neon Blue and Neon Green; matching before-images were produced from the committed resources. The new family and representative full-view comparisons were visually inspected. Alpha, transparent corners, PNG bounds, current/historical source hashes, and derivative reproducibility passed. All 30 retained source hashes are unchanged.

macOS GUI/preview build and ARM GUI build succeeded using the existing SDK; the ARM link uses the same sysroot rpath-link flags as the supported OS recipe. No dependencies were installed. The focused ConsoleArtwork, SystemListView and NativeTheme tests passed (3/3), plus current artwork coverage. A stale fixed pixel band in SystemListViewTests also failed with the baseline source on macOS: it compared the new per-system description as if it were the game count. The test now isolates neutral count text and checks that it actually captured glyphs. No runtime count-layout change was made.

SD cards now use the existing theme resolver, bounded two-texture cache, optical fit and animation path; the procedural card stays as a missing-theme fallback. RG351MP physical visibility, selection animation and theme-switch review remain to be performed. No hardware frame-rate claim is made. No OS pins, image, device installation, commit or push are part of this artwork revision.
