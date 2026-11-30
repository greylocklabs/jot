# Organizing

## Notebooks and tags

A vault's folders are its notebooks, and a notebook lists its own notes. A notebook's menu gives
it an emoji, and each notebook keeps the sort last picked in it. Tags are written in notes, as `#ferry` or
`#cast/lead`, where `/` nests one in another, or in front matter as `tags: [ferry]`; the sidebar
lists both, and its sections fold away.

Favorites, starred from a note's menu, gather notes from anywhere, in your own order. Hide a note
or notebook to keep it out of the lists, or ignore it, as a vault's `ignore` patterns and
`.gitignore` files do, to leave it out of Jot altogether.

## Choosing many

In the note list, Ctrl+click, Shift+click or Ctrl+A chooses several notes (`v` in vi mode), and the
bar over the list moves, tags, stars, hides or trashes them at once; Escape lets them go. In the
sidebar, Ctrl+click chooses several notebooks to move or trash together. One undo takes back the
lot. Alt+click, or a middle click, opens a note in a tab of its own.

## Trash

A deleted note or notebook goes to the vault's own trash, Trash in the sidebar, to restore or
delete for good, and undo brings it straight back. Settings, Sync, sets how many days it stays
before going to the desktop's trash, and whether search finds it there. `jot rm`, `jot trash` and
`jot trash restore` do the same from a terminal.

## History

Jot keeps past versions of each note: one when you start editing it, then one every ten minutes
while you write. Open them from the note's menu, the command palette or the leader key then `h`,
see what changed line by line, and restore one; what it replaces is kept too. Old versions thin
out as they age: all from the last day, then one an hour for a week, one a day for a month, and
one a week after. They are plain files under `.jot/history`, so they sync and back up with the
notes. `jot history` lists, prints and restores them too.
