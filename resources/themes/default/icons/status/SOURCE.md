Tabler Icons (MIT)
https://github.com/tabler/tabler-icons
Source commit: a4ce1404bc6d24d3c365afe7b258d6bf6f48d62d

Status PNGs are rendered from these outline SVGs at asset-preparation time.
Runtime uses SDL_image; no SVG renderer is required.

Prepare with `tools/prepare-status-icons.py` (CairoSVG 2.8.2, development only).
The default theme resolves currentColor to #dcdce1 before rasterizing at 32x32
with a transparent background. Original upstream SVGs remain unmodified.

Includes clock, calendar, Wi-Fi and battery outlines for the Quick Info panel.

Includes volume and volume-3 outlines for transient volume feedback.

Includes the star outline for favorite indicators in game lists.
