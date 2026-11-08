# RetroRun technical illustration family

## Visual contract

The approved reference family is **SNES, Mega Drive, NES, Atari 2600 and Dreamcast**.
Their original runtime files remain untouched. Use the checked-in reference board
`assets/artwork-harmony-20261108/style-reference.png` with every generation;
never use a recently generated outlier as the sole style reference.

This is precise red technical illustration, not a thick luminous neon sign.
A readable external contour carries the silhouette; sparse finer lines explain
buttons, seams and hardware. Empty faces and the background are transparent.
Avoid broad glow, white highlights, filled red planes, double-tube contours,
hatching, particles and tiny decorative circuitry. Preserve real device anatomy.
An arcade cabinet remains tall; a handheld stays wide. Equal canvas dimensions
must not imply distorted physical proportions.

At a nominal 1024px source, aim for roughly 5px outside contours and 3px interior
lines. These are art-direction targets, not a promise of generator precision.
Judge the **composited result at 200–250px**, not the raw transparent preview.
At the 640×480 menu scale, aim for a quiet silhouette around 1px and subordinate
internal detail. Simplify detail that turns into a red blot or noisy mesh.

Use one centered object/group, modest perspective, generous safety margins and
one subordinate caption. Caption text is compact solid red, never hollow or
extruded. Use a single line when readable; do not shrink a long phrase into dust.
The left-hand menu and contextual description already provide the full label.
No image should dominate merely because its lettering is larger.

Keep drawing and caption visually separated. A useful source composition is
object within x=12–88%, y=11–76%, caption around y=86%, with clear margins. Fit
wide/tall subjects proportionally; these guides are not permission to stretch.
The renderer derives visible/optical bounds, so adding empty padding does not
make an oversized object smaller. Verify the real menu before accepting scale.

## Reusable generation prompt

For a restyle, attach the ORIGINAL committed target as image 1 and the approved
reference board as image 2. Preserve the original subject, orientation, composition
and readable caption size. The reference is for stroke treatment only. Replace the
bracketed fields; keep the remainder. English is used for consistent tool briefs.

```text
Use case: style-transfer.
Asset: one RetroRun Launcher technical illustration, displayed at about 220px
inside a 640×480 SDL2 menu.

Image 2 is STRICT STYLE ONLY: approved SNES, Mega Drive, NES, Atari 2600 and
Dreamcast illustrations. Match their fine, sparse red technical linework,
modest perspective and quiet caption hierarchy. Do not copy their subjects.
Image 1 is the exact edit target: preserve its objects, orientation, relative
positions, physical proportions, controls and caption size. No substitution or
redesign. Fidelity takes priority over creative interpretation.

Subject: [PRECISE OBJECT AND REQUIRED ANATOMY; LIST ONLY ESSENTIAL DETAILS].
Caption, verbatim: [SHORT CAPTION].

One centered composition, full object visible, balanced visual mass. At 1024px,
external contours roughly 5px, internal details roughly 3px, single precise
strokes. External silhouette only mildly heavier than internal detail. Readable
at 220px; simplify small features instead of thickening the whole drawing.

Vivid red near #ED2029 with fully opaque continuous stroke centerlines.
No opacity reduction, stippling, hairlines or broken contours. True transparent RGBA background AND transparent
empty object faces. No opaque black/white matte. No filled red planes, white
cores, neon tubes, broad glow, halo, gradients, contour echoes, crosshatching,
dense mesh, textures, particles or photographic shading.

Object within approximately x=12–88%, y=11–76%, respecting its real proportions;
caption centered near y=86%, clean compact solid red condensed sans-serif, about
4% canvas cap height, maximum width 82%. Clear gap below the object. No giant,
hollow or extruded text. Safe transparent margins on every edge.

One isolated square PNG only. No contact sheet, extra subjects, panel, background,
mockup, watermark or reference labels. Keep transparent pixels transparent.
```

For a matched pair (SD1/SD2), approve the first asset, then edit that exact asset
changing only the identifying numeral/caption. Do not generate the two cards
independently. For licensed console wordmarks, use existing approved assets as
identity references and check spelling/anatomy; the prompt is no authenticity
verification.

## Acceptance and preparation

1. Compare side by side with all five references on the actual dark background.
2. Inspect the full-resolution drawing and a 220px reduction: silhouette weight,
   interior detail, caption hierarchy, authentic controls, transparency and edges.
3. Reject inconsistent outputs; make one targeted edit rather than expanding the
   prompt with unrelated detail. Keep rejected drafts out of runtime resources.
4. Retain the accepted source, exact prompt and SHA-256 provenance. Prepare a
   proportional RGBA derivative, maximum 640px side; never decode large masters
   at runtime. Do not introduce a new device-side generator or image processor.
5. Inspect real 640×480 screenshots of Systems, SD chooser, Activity, Extra and
   Tools in Default, Neon Blue and Neon Green. Check captions and clipping.
6. Check current manifests and asset coverage after replacement. Historical
   source manifests remain historical; record explicit supersession rather than
   pretending a replacement came from an older source.

The shared cached artwork renderer and one-time theme recoloring remain in use.
SD artwork uses that same resolver and bounded texture lifecycle; the procedural
outline remains available for themes that do not supply a card illustration.

## Review correction, 8 November

The first trial was too faint and changed some subjects. It is superseded by
`original-composition-review/`, whose prompts include the original illustration
as the edit target. Do not halve stroke width or opacity after generation.
Two renderer defects also affected continuity: nearest-neighbor bounded scaling
and a deliberate periodic glitch. Filtered scaling and continuous source rendering
replace those behaviors. Inspect real display size before accepting artwork.

## Optical scale and menu motion

Normalize the cached optical ink bounds rather than native source pixel size.
Allow 12% optical margin; distant near-transparent alpha fringes do not determine
scale. Keep the full texture and clip rendering to the themed preview, including
when animations are Off. Proportions and all PNG resources remain unchanged.
Existing per-entry effects must stay intact: do not add a common dot/HUD overlay.
Only previously unmapped Free Games, Demo Scene and Continue Playing receive new
ink-only illumination (rising gift sheen, CRT raster, play-symbol sweep).

## Recognizable motion revision

All entries retain exactly the same shared acquisition, breathing and idle scan
behavior. Profiles add only small local primitives; they never translate, rotate,
scale or split the illustration or caption. No profile suppresses common motion.

- File Manager: a small outlined document slides behind a folder lip.
- Settings: three short adjustment sliders with moving knobs.
- About: a small information bubble that reveals two short lines.
- RetroAchievements: a central point and eight pulsing short rays.
- Free Games: three animated rays per side, below the existing printed rays.
- Demo Scene: twelve-edge wireframe cube inside the monitor.
- Screenshots: focus brackets on the front photo, using optical fractions.

All primitives use the primary theme accent. Retain cached textures and the
existing clip/Full/Reduced/Off lifecycle; no new bitmaps, offscreen surfaces,
per-frame image transforms or texture creation. Other profiles remain unchanged.
