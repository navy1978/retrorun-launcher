# Playlist names, downloads and archive extraction

Media → select a playlist → **Rename playlist** edits its display name using the
existing controller keyboard. The service atomically saves the label; the stable
identifier, source URL/path and prepared catalog remain unchanged. No network
request is made. Refresh/remove keep their previous meanings.

Internet Archive downloads reuse the File Manager's publication helper. Modern
filesystems use an exclusive rename; legacy exFAT reserves an absent filename,
verifies that reservation and renames the completed temporary file over it.
The shared OS writer lock serializes these operations. Existing destinations
are refused. This fallback is necessary on the vendor 4.4 exFAT driver, which
rejects rename flags and hard links. It does not provide atomic serialization
against unrelated external writers that ignore the OS lock.

In File Manager, focus a `.zip`, `.7z` or `.rar`, press **X → Extract archive**,
choose the new folder name and confirm. Extraction happens beside the archive,
inside GAMES. Existing folders are never merged or replaced. The service reads
libarchive incrementally into a 64 KiB buffer, shows transferred bytes and allows
B to cancel; the launcher does not decode archives or block on extraction.

The OS reuses its libarchive 3.8.9 package, statically linked into the on-demand
service with its declared codec dependencies. Native development builds also
require libarchive ≥3.8.9; older readers have failures on valid RAR regression
fixtures. The SDL launcher has no libarchive dependency. No extraction command
or downloaded script is executed.

Paths are confined through directory descriptors; absolute/traversal paths,
links, devices, duplicates, encrypted archives and damaged/incomplete data are
rejected. Unspecified RAR Unix type metadata becomes an ordinary, non-executable
file. Limits: 32 path components, 100,000 entries, 64 GiB expanded data bounded by
available space, and a 256 MiB Linux address-space ceiling for the worker (not
for the launcher). Large dictionaries may exceed that worker limit and fail.
Multipart/password workflows are not implemented.

Extraction uses a marked, hidden staging folder and publishes only after all
entries and checks complete. Interrupted marked staging is reclaimed on the next
extraction in the same parent folder; unrelated similarly named directories are
kept. Cancellation/power loss can therefore leave staging disk usage until a
retry. Legacy exFAT publication has the same cooperative-lock limitation above.

Tests include streamed ZIP/7z, upstream synthetic RAR3/RAR5 and encryption refusal,
Unicode paths, traversal/links, duplicates, corruption, existing destinations,
interrupted staging and forced legacy rename/link behavior. Fixtures and their
attribution live in `tests/fixtures/archives`; no game/BIOS data is included.
