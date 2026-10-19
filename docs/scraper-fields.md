# Scraper field audit (2026-10-19)

Inspected the ten pinned RDB files from [Libretro Database](https://github.com/libretro/libretro-database/tree/12c21cf79f1e20eff6ac68b80875816c717d0a7a/rdb).
This describes the source data and current importer, not guaranteed metadata for
all games. No ROM content is included. The scraper is Libretro-based, not RetroBase.

## What is imported today

For all supported systems: canonical title, developer, genre and release year
when present. SHA-1 and ROM size identify records; the year is saved without an
invented month/day. Box art/screenshot comes separately from Libretro Thumbnails.
Default UI displays Developer/Year/Genre only when present; original user XML
metadata/descriptions are preserved. The model/XML parser supports more fields
than the scraper currently imports.

## Other source fields

All ten databases have at least some records containing publisher, player count
(`users`), region, release month, series (`franchise`), ESRB classification and
serial/product ID. They also include ROM filename, CRC/MD5/SHA-1 and size.
Presence varies by exact ROM version; these are not automatic new UI fields.

| System | Additional system-specific source fields |
|---|---|
| Game Boy | Common fields above |
| Game Boy Color | `rumble` |
| Game Boy Advance | `rumble` |
| NES | Common fields above |
| SNES | `enhancement_hw`, `origin`, `edge_rating`, `edge_issue` |
| Mega Drive | `enhancement_hw` |
| Master System | Common fields above |
| Game Gear | Common fields above |
| 32X | Common fields above |
| Atari 2600 | Common fields above |

`rumble` is a capability flag; `enhancement_hw` describes special hardware.
`edge_rating`/`edge_issue` are magazine-review fields, not RetroAchievements or
a universal user score. These are not currently imported. Source `description`
can be a short title/variant label, as with the inspected NES records; it must
not automatically become a narrative DESCRIPTION. Never fabricate a synopsis.

## Coverage snapshot

Counts below are nonempty fields in source records with both a name and SHA-1,
before deduplicating hashes. They count ROM/variant records, not unique games,
and do not guarantee that a particular matched ROM has every field.
CRC-only metadata records are outside the current hash reader's scope.

| System | Named SHA-1 records | Developer | Genre | Year | Publisher | Players |
|---|---:|---:|---:|---:|---:|---:|
| Game Boy | 4259 | 1563 | 1644 | 3655 | 1654 | 1416 |
| Game Boy Color | 2846 | 1367 | 1455 | 1730 | 1491 | 1061 |
| Game Boy Advance | 3862 | 2904 | 2953 | 2247 | 3021 | 2929 |
| NES | 29275 | 2942 | 2948 | 11355 | 2962 | 2868 |
| SNES | 6966 | 3337 | 3341 | 5662 | 3338 | 3250 |
| Mega Drive | 6739 | 2151 | 2167 | 5638 | 2157 | 2133 |
| Master System | 1357 | 559 | 556 | 774 | 558 | 530 |
| Game Gear | 779 | 521 | 521 | 658 | 522 | 520 |
| 32X | 108 | 71 | 71 | 94 | 71 | 70 |
| Atari 2600 | 1535 | 648 | 693 | 861 | 708 | 646 |

## Why the two tested NES games show only Year

Exact ROM records for Dr. Mario (Europe) and Castlequest (USA) have year/month
and region but no developer or genre. The 16-byte-header-free payload records
also lack those two fields. Richer same-title records exist with different full
hashes. The importer now combines complementary exact-hash records and can fill
missing fields from records in the same system with identical canonical name,
explicit region and ROM size. Conflicting values stay absent; existing exact
values take priority. It never merges by filename or title alone.

The tested Dr. Mario and Castlequest files now receive developer/genre through
this policy. Values remain upstream data (including its classifications).
`metadataPolicy` and `metadataSha1` record the policy and contributing hashes.
An unchanged completed entry is skipped; older policy entries are verified once.
Descriptions and additional field import remain separate work.
