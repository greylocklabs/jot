# Keyboard

- **Keyboard shortcuts**, in the help menu, lists every shortcut, with a search box for a name
  or a key: click one and press the new keys. A key another action has is refused, with Move it
  here to take it from that action. Changed ones are kept in `settings.ini` under `[keys]`; see
  [SETTINGS.md](SETTINGS.md).
- **The command palette**, Ctrl+Shift+P, finds any command by name, with its keys beside it.
- **Ctrl+P** opens any note by a few letters of its title, an alias or its notebook.
- **From anywhere**: Settings, Keyboard, can give quick add, or any command, a key that works
  from any app on the desktop. The desktop asks for the key and keeps it.

## Vi mode

Settings, Keyboard, turns on vi keys in the editor, with a status line under the note. The
leader key, `,` unless set to `:` or a space, starts Jot's own commands, as the leader then `h`
for the note's history, and `:` runs any palette command by name, as `:copy-link` or
`:MoveTicked`. `gt` and `gT` go to the next and previous tab. Keyboard shortcuts has a tab for
vi's keys too.
