<img src="https://raw.githubusercontent.com/greylocklabs/jot/main/assets/logo.svg"
     width="48" height="48" alt="Jot logo" />

# jot

> plain-file notes for Linux

---

Jot is a Markdown notes app for Linux, from the makers of [Callie](https://callieapp.org). Notes
are plain files in a folder you choose. Jot syncs them itself with another folder, an S3 bucket
or a git repository, or keep the folder in Syncthing, Nextcloud or Dropbox and Jot picks up the
changes. Sync with Dropbox and Google Drive is coming. It is built for everyday notes first, and
for writers and worldbuilders next.

Jot is at the very start. [jotwriter.org](https://jotwriter.org/) shows what it does so
far, [docs/](docs/README.md) has a short page on each part of it, and
[docs/ROADMAP.md](docs/ROADMAP.md) has the plan.

## Installation

On Fedora 44 or later, Debian 13 (trixie) or later, Ubuntu 26.04 or later, Arch Linux and systems
like it, such as CachyOS, or Manjaro, on x86_64:

```sh
curl -fsSL https://jotwriter.org/install.sh | sh
```

It finds the latest [GitHub release](https://github.com/greylocklabs/jot/releases), checks the
package against the checksum GitHub records for it, and installs it with `dnf`, `apt` or `pacman`. On any
other system it stops before changing anything. Run again, it updates Jot, or says it is up to
date. `sh -s -- --dry-run` shows what it would do, `--version 0.0.1` installs that version, and
`--force` installs it again. It also adds the
[Greylock Labs repository](https://packages.greylocklabs.org), which carries Jot and Callie, so
later updates come with `dnf upgrade`, `apt upgrade` or `pacman -Syu`; that page shows how to add it
by hand. The packages can also be downloaded from the release and installed by hand.

This installs the `Jot` desktop app and the `jot` command. `jot upgrade` installs the latest release,
`jot downgrade` goes back one, `jot logs` and `jot doctor` help with bug reports, and `jot donate`
opens Jot's Ko-fi page. A development build from `make run` is called Jot Devel and keeps its own
settings and folders, so it runs beside an installed Jot.

## The command line

`jot` works on the vault the app has open, or the one given with `--vault <folder>`:

```sh
jot status                       # the vault, its notes and what is left to do
jot ls Recipes --order title     # a notebook's own notes, or all of them
jot ls --order -updated          # oldest changes first; - turns any order round
jot search ferry NOT draft in:Ashfall  # words, OR, NOT, and filters such as tag: and due:
echo "Bring a lantern." | jot new "Ferry checklist" --notebook Ashfall
jot show "mara"                  # print a note, by title, alias or path
jot open "mara"                  # or open it in the app
jot daily tomorrow               # the path of tomorrow's daily note, made if need be
jot rename Recipes Cooking       # a notebook or a note, with every link to it
jot rm "old draft"               # a note or notebook to the vault's trash
jot trash restore "old draft"    # list the trash, or bring one back
jot history "mara" 2 --restore   # a note's past versions; print one, or put it back
jot todos today                  # to-dos due today or overdue; also upcoming, anytime, all, done, cancelled, inbox
jot todos p1 #calls              # urgent to-dos with a tag
jot todos due:..friday NOT tag:home  # those a search finds, as jot search reads it
jot add "call Soren tomorrow 3pm p1 #calls"  # a to-do in the inbox, as you would say it
jot todo tick "call soren"       # tick, untick, cancel, retitle or rm a to-do, by its words or path:line
jot tags                         # every tag, and how many notes have it
jot check                        # links that reach nothing, and attachments nothing links to
jot import joplin --dry-run      # what importing the Joplin app on this computer would do
jot import joplin notes.jex      # or a Joplin export
jot import todoist --dry-run     # what importing your Todoist tasks would do
```

`jot tasks` is the same as `jot todos`. `--json` gives scripts the same, and the shell
completions know your notebooks and notes.

Other apps and the browser can call Jot with a `jot://` link:

- `jot://open?vault=<folder>&note=<path or title>` opens a note, as `jot open` does.
- `jot://capture?title=&url=&text=` opens quick add with the page's title linked to its address
  and the words chosen on it, to add to the inbox with Return.

A browser asks the first time whether to open such a link with Jot.

A bookmark whose address is this captures the page shown, as a web clipper with no extension:

```text
javascript:location.href='jot://capture?title='+encodeURIComponent(document.title)+'&url='+encodeURIComponent(location.href)+'&text='+encodeURIComponent(getSelection())
```

## Settings

Preferences live in `$XDG_CONFIG_HOME/jot/settings.ini`, which can be copied or synced to another
computer as it is. What belongs to this computer goes in `local.ini` beside it: the vault's folder,
each vault's sync settings, the window's column widths and the modes it was left in, folded
notebooks and tags, the to-do view shown, the quick capture shortcut, and the last version run.
Sign-ins stay in the system keyring, and a vault's own settings in its `.jot/vault.yaml`.

Shortcuts can be changed in Keyboard shortcuts, in the help menu: click one and press the new keys.
[docs/SETTINGS.md](docs/SETTINGS.md) lists every key both files take, `[keys]` included.

## Development

On Fedora 44+, Debian 13+ or Ubuntu 26.04+, in a clone made with `git clone --recurse-submodules`:

```sh
make deps    # build dependencies, via dnf or apt
make setup   # core, dev tooling, git hooks, configure
make run     # build and open the app
make check   # what CI runs
```

Run `make` to list every command. Read [CONTRIBUTING.md](CONTRIBUTING.md) before sending a change.

## License

MIT
