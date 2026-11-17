# Responsive typography

Appearance > Font size offers Normal (default) and Bigger. Normal gives lists
more space, smaller supporting details and compact command hints; dialog titles
retain a separate heading role. Bigger preserves the familiar compact-handheld
body sizes. The preference is independent of palette and contrast.

Raw theme typography is scaled once using the shorter logical renderer dimension;
compact screens use a readable floor and higher-density displays scale up. No
device-name table is needed. On480x320, Normal roles are heading18/list16/detail13/
footer11; Bigger22/18/16/13. At640x480, Normal20/18/14/12; Bigger24/20/17/14. Theme
fonts and relative roles remain supported. Font/viewport changes reload from an
unscaled theme copy, so repeated changes never shrink or grow cumulatively.

Navigation, footer reservation, list rows, artwork and metadata geometry share
the effective metrics. System games, Favorites, Last Played, Demo Scene and Free Games suppress
the redundant upper heading and use their footer location; the recovered region enlarges the artwork and clears
space for activity details. The cached artwork and drawn rows use the same top
coordinate, including explicit theme overrides.

The XML fontSize node uses normal/bigger; existing files without it default to
normal. Other settings saves preserve it. No shared backend object layout change
is required. GUI and backend must still be deployed together for added methods.

Native UI tests exercise both sizes at480x320,640x480,960x544,1280x720 and1920x1152,
checking actual screenshot dimensions and that the cover uses the header-free
region. Physical readability on each hardware family remains a separate check.
