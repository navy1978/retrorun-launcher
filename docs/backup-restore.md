# Backup & Restore

Tools -> Backup & Restore provides explicit local export, local restore and
restore from an owner-supplied HTTPS manifest. The SDL UI owns selection,
confirmation and cancellable ServiceJob progress. The on-demand
`retrorun-system-service` owns paths, networking, hashes, file I/O and publication.
There is no daemon, package manager, preset content URL, automatic sync or rclone
integration in this tranche.

Create local backup selects a storage root, optional relative folder, destination
root and a new bundle name. The output is `NAME/manifest.xml` plus `NAME/files/`
with preserved relative names, including empty directories. The destination may be on the same SD/root: the reserved staging folder is
excluded at every depth and the new bundle is published only after copying.
Existing bundles are never overwritten.
Source data is not deleted. Permissions, ownership, hard links and symlinks are
not archived; this is a user-data backup rather than a whole-OS image.

Local restore takes a manifest path. HTTPS restore takes a manifest URL explicitly
entered by the user. Inspection lists contents without downloading file payloads.
Choose the complete backup, one listed item or a folder prefix, then a target
root. Restore always asks before replacing matching files; unrelated destination
files are retained. This can restore saves, states, configuration, artwork or
other user-owned regular data. Account data in a selected configuration folder
remains account data: the backend neither adds it implicitly nor redacts files.

## Manifest v1

```xml
<retroRunBackup version="1">
  <directory path="saves"/>
  <file path="saves/Game.srm" bytes="32768"
        sha256="64 lowercase hexadecimal digits"
        url="https://your-backup-host/example/Game.srm"/>
</retroRunBackup>
```

`url` is required for remote files and omitted for local bundles, which read
`files/PATH`. Paths are relative and cannot contain traversal, symlink components,
reserved staging names, control characters or conflicting file/parent entries.
A manifest is data; there are no commands/scripts. Limits: 1 MiB manifest,
4096 entries, 32 path levels, 8 GiB per file and 64 GiB declared total. Normal
exports/restores use a 64 KiB transfer buffer and streaming SHA-256.

TLS peer/host verification remains enabled, with the existing `SSL_CERT_FILE`
convention for a custom CA. Only HTTPS is accepted; redirects, embedded URL
credentials and non-HTTPS payloads are rejected. Errors do not echo authenticated
URLs. Inspection returns a SHA-256 fingerprint of the manifest; the UI pins it
when restoring, so a changed index requires renewed inspection.

All selected files are staged on the destination filesystem and validated before
publication. Replacements are atomic **per file**, not a transaction covering
the entire directory: an interruption during publication can leave a subset
already restored. No partially downloaded file is presented as a successful
restore. Newly created empty parent directories can remain after a failed job.
Destination directories are opened without following symlinks. Backup/restore and
File Manager use the same advisory writer lock. No-overwrite backend operations
use atomic no-replace publication, with an exclusive reservation fallback on
older exFAT kernels.

B cancels by terminating the helper through existing ServiceJob behavior. An
interrupted hidden `.retrorun-backup-stage` is never a valid bundle and is cleaned
on the next backup/export operation against that destination. There is no
background cleanup scan. The UI shows a busy state, not byte-level transfer
progress in this version. Text entry for a remote URL/local manifest and folder
paths reuses the current input widget; a richer folder picker can be added later.
