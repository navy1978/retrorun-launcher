# Current game metadata

The current Libretro importer deliberately reads a subset of the database.
A field supported by gamelist.xml is not necessarily fetched by this importer.
Unavailable fields remain empty; the launcher does not generate descriptions.

| Field | Current source |
| --- | --- |
| Name | Libretro Database canonical name; ROM filename before identification |
| Developer | Libretro Database, when present |
| Year | Libretro Database releaseyear, without inventing a month/day |
| Genre | Libretro Database, when present |
| Image | Libretro Thumbnails box art, or screenshot if box art is unavailable |
| ROM path | Local filesystem / gamelist.xml |
| Description | Existing gamelist.xml only |
| Publisher | Existing gamelist.xml only |
| Players | Existing gamelist.xml only |
| Rating | Existing gamelist.xml only |
| Marquee | Existing gamelist.xml only |
| Video | Existing gamelist.xml only; video playback is not implemented |
| Play count | Existing gamelist.xml only; local usage data |
| Favorite | Existing gamelist.xml only; local preference |

SHA-1 and ROM byte size are used for deterministic identification and validation,
not displayed as game metadata. The importer records source/revision and hash
provenance in gamelist.xml. It preserves existing local descriptions and other
fields it does not import.

The default game view displays Developer, Year and Genre beneath the framed
artwork, omitting empty fields and scrolling overflowing values horizontally.
An existing description gets a separate full-width vertically scrolling section;
without one, there is no description heading or reserved description section.
