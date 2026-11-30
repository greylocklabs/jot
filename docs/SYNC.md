# Sync

Jot can sync a vault itself, in Settings, Sync, with:

- **Another folder**, such as a NAS, a USB drive or a network share, and so with other computers
  syncing with it.
- **An S3-compatible bucket**, on AWS, Cloudflare R2, Backblaze B2, Wasabi or MinIO. Jot checks
  the bucket first and keeps the key in the desktop's keyring.
- **A git repository**, on GitHub, GitLab, Codeberg, your own server or a NAS over SSH, reached as
  git does from a terminal, with your SSH keys or saved logins. Each sync is a commit; pictures,
  PDFs, audio and video go in Git LFS. The commit message, hooks, signing, and rebasing or merging
  can be set, or you can commit and push by hand.

Sync runs when Jot opens, shortly after you write and every few minutes, or only when asked: the
title bar shows how it stands, a click or F5 syncs now, and `jot sync` syncs once from a
terminal.

## When both sides change

Edits made on both sides are merged, front matter key by key, or both versions kept: the note
says so, and Compare shows the two side by side to keep one. A delete never wins over an edit,
and what a sync deletes goes to the vault's trash. Clashing edits in git are merged or kept as a
copy, never left as conflict markers.

## Other sync tools

A vault in a folder that Syncthing, Nextcloud, ownCloud or Dropbox syncs works too: Jot follows
changes made there, and shows the copies they keep when two versions clash, to compare and
resolve. Sync settings belong to each computer, in `local.ini`; see [SETTINGS.md](SETTINGS.md).
