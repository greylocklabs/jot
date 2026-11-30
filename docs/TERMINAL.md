# The terminal and editors

## The jot command

`jot` works on the vault the app has open, or the one given with `--vault <folder>`. It lists,
searches, shows, opens, makes, renames and trashes notes, keeps their history, adds, ticks and
lists to-dos, makes daily notes, imports, syncs, and checks data files and links. `--json` gives
scripts the same, and completions for bash, zsh and fish know your notebooks and notes. The
[README](../README.md#the-command-line) shows each command, and `jot --help` lists them.

## jot lsp

`jot lsp` serves a vault to Neovim, Helix and other editors that speak the Language Server
Protocol: a link leads to its note or heading, a note's backlinks are its references, hovering
a link shows the note, and links, headings and tags complete as they are typed. A link that
reaches nothing is marked. Renaming a note moves it and its attachments, and every link to it
follows.

Editor plugins get commands for daily notes, to-dos, search, tags, the trash and renaming
notebooks. [jot.nvim](https://github.com/greylocklabs/jot.nvim) uses them to bring Jot to
Neovim, with `:Jot today`, `:Jot todos`, `:Jot add` and the rest.
