# Shared NeoMutt setup

This directory tracks preferences and helper scripts. Actual identity, aliases,
filesystem locations and proxy settings belong in a private profile outside this
repository. The `.gitignore` allows only the explicitly listed public files.

## Files

- `config/neomuttrc`: keybindings, colors, threading and cache preferences.
- `config/lei-mailboxes.json`: public Lore sources; `{email}` is filled from the private profile.
- `config/local.example.json`: placeholder profile for a new machine.
- `bin/neomutt`: launcher that syncs before interactive startup; `--no-sync` skips fetching.
- `bin/neomutt-lei-sync`: updates saved searches, preserving downloaded mail.
- `bin/neomutt-track-threads`: flags local conversation follow-ups after a successful send.
- `bin/install-personal-links`: generates private settings and installs symlinks.

## Set up a machine

Install Python 3.9 or newer, lei, msmtp, and the dependencies needed to build
NeoMutt with LMDB. Configure msmtp separately; its credentials are not part of
this repository.

```sh
mkdir -p ~/.config/neomutt
cp personal/config/local.example.json ~/.config/neomutt/local.json
chmod 600 ~/.config/neomutt/local.json
```

Edit `local.json` to set your real name, email, aliases, mail root, binary paths
and optional proxy. Keep it outside the repository. Then run:

```sh
personal/bin/install-personal-links
```

The installer places the real shared files in this repository and points the
normal config/script locations at them with symlinks. It generates a private
`~/.config/neomutt/local.rc` and backs up replaced files outside the repository.
Edit `local.json` and rerun the installer when changing identity or local paths.
Restart NeoMutt after changing its binary.

The default profile uses `~/.local` as the installation prefix:

```sh
./configure --prefix="$HOME/.local" --ssl --disable-doc --lmdb
make -j8 neomutt
install -Dm755 neomutt "$HOME/.local/libexec/neomutt/neomutt.real"
```

The configuration uses local extensions for escaped message-file paths,
numeric Message-ID sequences and copying entire threads. Build this fork to use
those features. The `t` shortcut copies the current downloaded thread to
`linux-me`, preserves unrelated tags and excludes deleted messages. Repeating
it can create duplicate copies. `T` tags individual messages.

## Private files and runtime data

Only the example identity is tracked. Keep `local.json`, generated `local.rc`,
SMTP/IMAP credentials, address books, mail, caches, conversation tracking state,
audit reports and backups outside this repository. Do not force-add ignored
files. Existing usage documents from a configured machine may contain personal
paths or addresses; they are not copied into this directory.

The scripts read the usual `~/.config/neomutt` directory. `NEOMUTT_CONFIG_DIR`
can override their profile directory; the shared NeoMutt configuration itself
sources `~/.config/neomutt/local.rc`.

Before committing, review `git diff --cached`. Public Git commits also expose
author information: use the GitHub-provided noreply address from your GitHub
email settings if you want to keep your account email private.
