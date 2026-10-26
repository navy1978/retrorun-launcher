# 1.0.0-rc.1 candidate

This candidate concerns architecture/persistence ownership and product-documentation
cleanup. It does not redesign the interface, change game controls or ship new cores.

## Test on the handheld

- Open several systems, a long game list, Favorites and Last Played.
- Toggle a favorite, leave/reopen, and verify the state persists.
- Change language/theme/audio UI preferences; restart the launcher and verify them.
- Launch a game, return, inspect recent history/session duration, then reopen a save.
- An invalid launch must not create a successful activity record.
- Start Media, change channel, change aspect with X, use SELECT/START and return with B.
- Refresh/open an EPG guide; cached guides must remain usable after network failure.
- Open system information, battery/brightness controls, files, logs and manual viewer.

The new shared backend and library worker must accompany the GUI. The OS version
shown by a development device may remain alpha until a complete RC image is flashed;
changing only the launcher does not change the installed operating system release.

## Publication gates

Component build/tests and staged device acceptance precede a complete image build.
A release tag, Git history replacement and force-push are not performed by a build.
Retain source provenance, notices and third-party licenses in any new root commit.
