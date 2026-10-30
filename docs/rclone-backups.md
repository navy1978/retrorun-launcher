# Backup & Restore

Tools → Backup & Restore offers **Create Backup**, **Restore Backup**,
**Manage Backups**, and **Cloud Accounts**. The controller UI never asks for a
manifest, remote name, rclone command or configuration path.

Create selects Saves, Save States, RetroRun Settings and Launcher Settings by
default. Screenshots and BIOS are optional. Only configured cloud accounts are
listed as destinations; local backup always works without an account. A cloud
creation retains its local safety copy, including when upload fails.

Restore and Manage discover backups automatically, displaying creation time,
device, contents, size and location. Select a backup to restore, verify, upload
or delete it. Cloud catalogs are fetched only when requested. Malformed entries
do not prevent browsing other backups. Cloud deletion removes only validated,
manifest-listed files and the manifest; it never purges unrelated cloud data.
For a malformed manifest only its catalog entry can be removed; unknown payload
files are deliberately retained.

## Accounts and authentication

The supported setup providers are Google Drive, Dropbox, OneDrive, HTTPS WebDAV,
and password-authenticated SFTP. Existing configured providers are imported
without changing their rclone names. Their friendly RetroRun names are stored
separately. Test Connection, Rename, Reconnect and Disconnect operate on one
account; disconnecting never deletes cloud files.

The bundled version is **rclone 1.75.2**. RetroRun runs its supported
`config/create` / `config/update` API through a private Unix socket, never an
unauthenticated network control API. Credentials travel through worker stdin and
local HTTP request bodies; no passwords/tokens are passed in process arguments.
The rclone process handles OAuth, token exchange, password obscuring and storage.

Google Drive, Dropbox and OneDrive use a **localhost browser callback**, not a
universal phone/device-code flow. Their console setup screen displays a command
using the computer's built-in SSH client and a short browser address:

1. Run the displayed SSH tunnel command on a computer able to reach the console.
2. Keep that terminal open and open the displayed localhost address in a browser.
3. Authorize with the provider; complete any storage selection on the console.
4. RetroRun tests the account before publishing its configuration.

No rclone installation on the computer, token copying or configuration-file
editing is needed. SSH must be enabled and accessible; its normal authentication
still applies. Phones without an SSH client cannot complete this method. A
loopback-only redirect page bridges to rclone's authorization URL; it does not
collect credentials or exchange tokens. Browser cancellation and failed setup
leave the original configuration unchanged. Real provider sign-in and account
policy/consent restrictions require hardware/account validation before release.

WebDAV uses an HTTPS address, username and password. SFTP uses host, port,
username and password, then requires confirmation of server SHA-256 host-key
fingerprints. Verify these independently with the server administrator. Known
keys are stored and checked on subsequent connections. RetroRun OS retains the
existing OpenSSH `ssh-keyscan` utility for this purpose. Key-file SFTP setup is
not exposed yet; existing manually configured key-based accounts remain usable.

Upstream references: [headless setup](https://rclone.org/remote_setup/),
[configuration API](https://rclone.org/rc/#config-create),
[noninteractive configuration](https://rclone.org/commands/rclone_config_create/).

## Storage and compatibility

- Local bundles and downloaded cloud bundles: **GAMES/backups/**.
- Cloud uploads: `retrorun/backups/<backup-id>/` in the chosen account.
- rclone configuration: `/storage/.config/rclone/rclone.conf`, mode `0600`,
  containing directory `0700`.
- Friendly labels and cached connection status: `cloud-accounts.xml` beside it.
- SFTP known hosts: private account-specific files beside the configuration.
- Sanitized, bounded log: `/storage/logs/backup.log` (one rotated file).

The XML manifest remains version 1. New optional root attributes describe the
creation time, device, categories and `categories-v1` file layout; existing file,
directory and SHA-256 fields are unchanged. The UI hides these details. Old
untyped backups remain discoverable and verifiable. Since they do not identify
live destinations safely, Restore recovers their contents under
**GAMES/restored/recovered-…/** rather than guessing which saves/settings to
replace. The legacy low-level restore operation remains compatible.

Discovery is bounded: 256 backups, 2,048 local directory candidates, cloud
manifest depth four, 1 MiB per manifest, 4,096 entries, 8 GiB per file and 64 GiB
per bundle. Existing local backups immediately under GAMES, its backups folder,
the launcher configuration folder and the historical storage backups folder are
recognized. Cloud accounts configured with encrypted, interactively unlocked
rclone configuration are not supported by this UI.

## Safety, jobs and progress

All filesystem and network work runs in the on-demand system-service process,
not the SDL renderer. Transfers reuse checksum validation and manifest-last
publication. rclone JSON statistics supply bytes/rate when available; otherwise
progress advances by completed file. B cancels lookup, upload, download and
preparation. The short restore commit/recovery stage is not cancellable in the UI.

Restore validates and stages every selected file and preserves every original
before replacing anything. A private journal coordinates atomic same-filesystem
renames across destination roots. Failures roll back. A killed worker/power loss
is recovered before the OS launcher starts, using the original GAMES volume
identity; a different card is refused. If recovery cannot finish, the launcher
is not started and SSH remains available. Restored settings take effect after
restarting the launcher. Desktop integrations should run `backup-recover` before
starting the launcher if the private restore journal exists, as the OS unit does.

Saves and state files are separated, including `.rrstate` slot previews and
identities and existing `.state` companions. Only recognized launcher settings
files are included; arbitrary files in its configuration directory and cloud
credentials are excluded. Runtime settings may contain user account data;
protect backups accordingly. No credentials or user backups belong in Git.

No persistent rclone daemon, new UI framework or new library dependency is added.
