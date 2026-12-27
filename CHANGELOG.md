# Changelog

What changed in each version of Jot, for the people using it. Notes collect under Unreleased
as changes land, and `make release` dates them; see [RELEASING.md](RELEASING.md).

## Unreleased

### Added

- A value in a data file that is one link to a note, as `"[[Mara Vey]]"`, shows as a link in the
  table, opens with Ctrl+click, counts among the note's backlinks, and follows the note when it is
  renamed.
- New schema, in a data file's table or its menu in the note list, writes a schema beside the
  file from its columns and their values, and a notebook's New file menu makes a schema file.
- A date column in a data file's table opens a month to pick a day from. A schema's
  `"format": "date"` makes a column one and is now checked, and a column of dates with no schema
  counts too.

### Changed

- Pointing at a dialog's close button says when Escape closes it too.
- A data file whose one list sits under a key shows that key as a heading over the table, not as
  a lone tab.

### Fixed

- A link in a note's front matter, a value that is one `[[...]]` link such as
  `location: "[[The Harbor]]"`, counts as a link: it shows among the note's backlinks and follows
  the note when it is renamed or moved.
- Shift and the wheel scroll a data table across from anywhere in it, under a short table's rows
  too.
- Tasks' Today, Tomorrow and Overdue follow the day after the computer has slept, and clicking
  Tasks catches them up at once.
- A picture, player or attachment card stays in place as the cursor passes over its line, outlined
  while the cursor rests on it, so embeds side by side no longer jump. Clicking its line, or
  moving or typing along it, shows its link to edit.

## 0.9.4 - 2026-12-25

### Fixed

- The packages no longer depend on the one Qt version they were built with, so a distribution's Qt
  update, such as Fedora 45's move to Qt 6.12, no longer holds them back or leaves them unable to
  run.

## 0.9.3 - 2026-12-11

### Fixed

- PDF export no longer fails when LaTeX lacks a package Pandoc needs: it makes the PDF with
  Typst or WeasyPrint when one is installed, and otherwise names the packages to install. The
  Export dialog names them too when nothing to make PDFs with is installed.
- With line numbers shown, a heading's fold arrow covers its line number in full, past line 99.

## 0.9.2 - 2026-12-02

### Changed

- The properties card is on every note, even one with no front matter yet, with the note's type
  at its head, reading "No type" until one is picked, so a type can be set without writing
  `type:` first. Read shows it only for notes that have properties.
- A type's properties the note leaves empty show by default, ready to fill in; "Hide empty" puts
  them away.

## 0.9.1 - 2026-12-02

### Added

- An Attach button in the format row, and Attach files in the command palette, picks files to
  attach to the note, copied beside it and linked where the cursor is, as dropping them does.
- Settings, Files, Attachments chooses how each kind of attached file shows in Styled and Read:
  as a preview drawn or played in the note, as a card with its name, type and size that opens it
  in its own app, or as a link. PDFs and files Jot can't draw show as cards to begin with, and a
  link to an attachment alone on its line shows as a card unless its kind is set to Link. The
  note's text stays as written.
- Advanced search, on Ctrl+Shift+F, `/` in vi mode outside a note, and in the command palette,
  searches the whole vault as you type and lists the to-dos and notes it finds. Under the box, a
  guide follows the filter the cursor is in, with examples to put in its place. An empty box
  offers recent searches, kept per vault on this computer, and examples to start from. "Syntax
  guide", or `?` in an empty box, opens a guide to every filter, also in the help menu as
  "Search syntax". Ctrl+F still finds in the note, and opens advanced search with no note open.
- `has:` in a search finds notes with an attachment: `has:attachment` for any, `has:image`,
  `has:audio`, `has:video` or `has:pdf` for a kind, or `has:.docx` for a file ending. It works in
  `jot search` too.
- Jot is packaged for Manjaro: a build of its own, `jot-manjaro-*.pkg.tar.zst`, as Manjaro holds
  Arch's libraries back and Arch's package may not run there. The install script takes it and
  Manjaro's section of the Greylock Labs pacman repository, and `jot upgrade` updates it.

### Fixed

- A count of one reads in the singular, as "1 note chosen" or "Push 1 commit", rather than "1
  notes chosen".
- `title:` in a search finds notes by their title, written in their front matter or taken from
  the file's name, and by their aliases, matching at the start of a word as search's words do.
  For to-dos it is their note's title. It used to be refused as a front matter key no note has.
- A search lists up to 10,000 notes, rather than stopping at 50 without a word. When it finds
  more, the note list's count reads "10,000+ notes" and a line under the results says to narrow
  the search; `jot search` says so too, and takes `--limit` for fewer or more. Searches that find
  many notes are quicker as well.
- The X on the popup of chosen notes and notebooks highlights as a circle when pointed at, as the
  pill around it is round.

### Changed

- The count on the broom, of attachments no note links to, is a badge like the dot that says a
  release is out: on the button's corner, ringed in the background so it stands off, reading 99+
  past 99, and going down with the button as it is pressed.
- A plain button beside a primary one, as Cancel beside Delete, reads as the same height: its
  edge is drawn as plainly as the primary's, in light and dark themes alike.
- The note type at the head of the properties card lines up with the keys below it, its arrow
  just after it, and like the fields under it is shaded only when pointed at. A type the vault
  does not have shows as written, rather than leaving the head blank.
- A note changed on disk by another app, but left as it was, as by a sync or a touch, no longer
  reloads, so a search open in it stays open.
- In vi mode, Escape in a note closes the find bar before it goes out to the note list, as in
  Read mode.

## 0.9.0 - 2026-12-01

### Added

- Callouts: a quote that starts `> [!NOTE]`, `[!TIP]`, `[!IMPORTANT]`, `[!WARNING]` or
  `[!CAUTION]` is drawn with its color and icon, as on GitHub, and Obsidian's types and titles
  work too. `[!tip]-` folds one until opened, and `[!tip]+` lets it fold. The format row's flag
  button makes one.
- Footnotes: `[^1]` marks one, written below as `[^1]: The note.`, and `^[The note.]` holds one
  in place. Its mark shows the note on hover and goes to it on click, in Styled and Read, and
  typing `[^` offers the labels.
- A picture's size can follow `|` in its alt text, as `![Map|300](map.png)`, `|300x200` or
  `|50%`, and dragging its corner writes one.
- `/` at the start of a line, or after a space, offers headings, a to-do, a table, a code block,
  a quote, a callout, a divider, today's date, a link to today's note and the vault's templates.
- Alt+Up and Alt+Down move the list item at the cursor, with the items under it, or a heading's
  section, a table's row or a paragraph; Shift+Alt+Left and Right raise or lower a heading.
- Pasting from a web page or a document writes its formatting as Markdown, and Ctrl+Shift+V pastes
  the plain text.
- "Move section to note..." and "Move selection to note...", in the right-click menu, move text to
  the end of another note, and can leave a link to it where the text was.
- Ctrl+click a heading's fold arrow, or a list item's, to show that section alone; the bar over it
  shows the whole note again.
- When a link's name fits more than one note, as `Mara` with a Mara in two notebooks, clicking it
  asks which, and can write the one picked into the link.
- Cancelled to-dos: `- [-]` with `@cancelled` and the day marks one that will not be done. It
  leaves the lists without counting as done. "Cancel to-do" in the right-click menu writes
  both, and `jot todos` shows it as `[-]`. Tasks has a Cancelled view of them beside Done, and
  `jot todos cancelled` lists them too.
- Clicking a to-do's box in a note moves it on: open to done, done to cancelled, and cancelled
  to open again.
- Under a note, its backlinks list the open to-dos elsewhere that link to it, with their due days,
  to tick there.
- Daily notes: Alt+Page Up and Alt+Page Down go to the day before and after, a link to a day not
  made yet makes it from the Daily template when followed, and Settings, Writing, can open today's
  note when Jot starts.
- Choose several notes in the note list with Ctrl+click, Shift+click or Ctrl+A (`v` in vi mode),
  and move, tag, star, hide or trash them at once from the popup at the window's foot, which says
  how many are chosen; several notebooks
  can be chosen in the sidebar the same way. One undo takes it all back. Opening a note in a tab
  moves to Alt+click, or a middle click.
- Settings, Keyboard, can give any command a key that works from any app on the desktop, through
  the desktop's own shortcut settings, as quick add's already could.
- `jot://` links: `jot://open?vault=<folder>&note=<note>` opens a note, and
  `jot://capture?title=&url=&text=` opens quick add with a page's title, address and selection,
  as from a browser bookmarklet; the README has one. Nothing is added until Enter.
- The Notebooks and Tags sections of the sidebar fold, each vault remembering which.
- The note column is as wide as 120 characters of the note's font, by default, so a 120-character
  line fits in Styled and Source alike. Settings, Writing, sets the width, and a vault can set its
  own with `lineWidth` in `.jot/vault.yaml`.
- `jot todos` takes a view, a priority and a tag as plain words, as `jot todos today p1 #calls`,
  with the rest a search; `jot tasks` still works. `jot todo tick`, `untick`, `cancel`,
  `retitle` and `rm` change a to-do by its words or `path:line`.
- `jot daily [day]` gives the path of a day's note, making it if need be, and `jot rename`
  renames a note or notebook with every link to it.
- `jot rm` moves a note or notebook to the vault's trash, `jot trash` lists the trash and
  `jot trash restore` brings one back, and `jot history` lists, prints or restores a note's past
  versions.
- `jot check` with no files lists the links that reach no note or file, and exits 1 when there
  are any.
- `jot lsp` names its to-do commands `jot.todos` and `jot.todos.apply` (the `jot.tasks` names
  still work), takes a search in `jot.todos` and says what one cannot read, renames notebooks with
  `jot.renameNotebook`, and moves notes to the trash with `jot.trash`.
- docs/ has a short page on each part of Jot, and docs/SETTINGS.md lists every key of
  `settings.ini` and `local.ini`, linked from Settings, Developer.

- Attachments no note links to anymore, as a recording whose line was deleted, show as a broom
  in the title bar. Hovering lists them; clicking offers to move them to Jot's trash, with Undo,
  and Trash lists them to bring back later. `jot check` lists them too.
- In Tasks, a to-do's tags show as chips beside its note's name, those that do not fit as
  "+ N more", and its words show as they read, without Markdown's marks.
- Opening a note from a link, the switcher or a search shows it in the sidebar and the note list.
- `/callout tip` and a menu beside the format row's flag button insert any kind of callout.
- Keyboard shortcuts has a search box, and a key another action has can be moved to the one being
  set.
- Tabs show their notebook's emoji, close from a right-click menu (Close, Close others, Close
  all to the right), and change with vi's `gt` and `gT`.
- The editor's right-click menu has Paste as plain text, and shows the keys beside its entries.

### Changed

- A note Jot gives front matter, as a new or daily note, starts with a blank line after it.
- Vi's `f`, `F`, `t` and `T`, and the operators and repeats that use them, match a letter in
  either case.
- A heading's fold arrow shows inside the text when the margin has no room for it.
- Playing a video or sound no longer prints FFmpeg's own output, unless debug logging is on.
- The website's features and screenshots are up to date.
- Footnotes in Read mode are smaller and muted, as asides.
- The command palette shows long command names whole, on two lines if need be.
- A new notebook's name is kept when a click lands elsewhere, not only on Return.
- Focusing on a section puts away the pictures, players, properties and backlinks of the rest.
- With line numbers on, a fold arrow takes its line's number's place.

### Fixed

- Unticking a to-do takes away the day it was said done.
- A note with nothing to fold no longer keeps the fold arrows of the note opened before it.
- In vi mode, scrolling past a picture, video or diagram no longer flips it to its link and back.

## 0.8.5 - 2026-11-29

### Added

- The inbox, where quick add puts to-dos, is in the sidebar under Tasks while it has open
  to-dos, with how many, and the task list has an Inbox view of them, due or not.
  `jot tasks --view inbox` lists them too.
- Note lists sort either way round: the arrow beside the sort menu turns it, A to Z or Z to A,
  newest first or oldest first, and Settings has the same for the default.
  `jot ls --order -title` lists notes the other way round too.
- Search reads more: `OR` between words or filters, `NOT` or `-` before one to leave it out,
  `#tag` for `tag:`, quotes around a phrase, any front matter key as `status:draft`, and when a
  note was made or is due as `created:2026-03` or `due:..friday`. `sort:title` and
  `sort:created` order what it finds.
- `jot tasks` takes a search too, as `jot tasks due:..friday p:1` or `jot tasks is:done ferry`,
  which `--view`, `--tag` and `--priority` narrow further, and `--json` says whether each to-do
  is ticked. `jot search` and `jot tasks` point out what they cannot read, and a word after them
  that starts with `-` leaves out what it names rather than being taken for an option.
- A search in the note list finds to-dos too, under the notes, ticked or opened where they are;
  what it cannot read is said under the search box as it is typed.
- The search box suggests its filters and their values as they are typed: front matter keys,
  tags, notebooks and types, and states such as `is:overdue`. Tab takes one.

### Changed

- When sync runs only when asked, the title bar says how many changes there are to send from
  the start, including those made while Jot was closed, as it does when sync runs on its own.

## 0.8.4 - 2026-11-29

### Added

- `jot lsp` serves a vault to Neovim, Helix and other editors that speak the Language Server
  Protocol: a link leads to its note or heading, a note's backlinks are its references, hovering
  a link shows the note, and link targets, headings and tags complete as they are typed. A link
  that reaches nothing, or names a heading its note lacks, is marked as it is typed. Renaming a
  note there moves it and its attachments, and every link to it follows. Commands for editor
  plugins, such as [jot.nvim](https://github.com/greylocklabs/jot.nvim), make daily notes and
  notes a link names, tick to-dos with their parents, and list to-dos, tags and search results.
  A to-do list made from many notes can be edited as one: its changes are made in each to-do's
  own note, and new to-dos go to the inbox.

## 0.8.3 - 2026-11-27

### Fixed

- A click in Read leaves the note where it is, rather than scrolling it, as it could near the
  edges of the view or in vi mode.
- As Jot starts, sync says when it last worked, rather than that the notes were never synced.

## 0.8.2 - 2026-11-26

### Added

- Jot has Arch Linux packages, in each release and in the Greylock Labs repository.
- The installer sets Jot up on Arch and the systems built on it, other than Manjaro.

### Fixed

- With smooth scrolling in vi mode, j and k keep up with the keys again, rather than crawling as
  the view and the cursor pulled against each other at the scroll margin.
- A click in vi mode puts the cursor where it lands, and no longer scrolls the note by the scroll
  margin or moves the cursor away from the click.
- A to-do opened from the to-do list or a tag's view is put in the middle of the editor, rather
  than at its top or bottom edge.
- Jot builds with Qt 6.12, as Arch Linux ships it.

## 0.8.1 - 2026-11-25

### Added

- The note glides, rather than jumps, as it scrolls to follow the cursor, and as vi's keys scroll
  Read; Settings, Writing can turn it off.
- In vi mode, lines are kept between the cursor and the top and bottom of the view, as vim's
  `scrolloff` does, so `j` and `k` scroll before the cursor reaches the edge, and a scroll puts
  the cursor that far in. Settings, Keyboard sets how many, 20 at first, at most half the view.
- More ways to say a day, in quick add and after `@due`: `the 12th` for the next 12th, `wed`
  alone, `3d`, `2w` and `1m`, `eow` or `end of week` for Friday, `eom` or `end of month`, `next
year` and `in a year`. In quick add, a short weekday or span counts only at the end, so `sat
down` or `3d print` stay as written.
- The calendar picker takes a day in words too: it goes to the day as it is typed, and Return
  picks it.
- In vi's normal mode, `/` finds in the note, as in vim: Return goes back to the note on the
  match, and `n` and `N` go to the next and previous one.
- In vi's insert mode, Ctrl+U deletes back to the line's first word, then to its start, as in
  vim.

### Changed

- A note's properties sit in a compact card above its text, set apart by its own fill and edge:
  the type heads it, with small Add and Text buttons in its corner, rows are shorter, and the
  type's empty properties are named in a faint line at its foot that shows them.
- Keyboard shortcuts has its tabs down the left, as Settings does, and vi mode's keys in tabs of
  their own: normal mode, text objects, visual mode, commands, Read mode and the leader.
  Commands lists every command of the palette that vi's `:` runs.
- Vi's `:` names the palette's commands as vim's plugins do, as `:MoveTicked`, and takes them
  in any case, with or without hyphens, so `:moveticked` and `:move-ticked` work too. Return
  runs the one command offered for what was typed, unless what was typed is a command itself.

### Fixed

- Switching between Source, Styled and Read keeps the line at the top of the view at the top,
  rather than jumping elsewhere or back to where that mode was last.
- Math is drawn at the screen's own pixel ratio and shown pixel for pixel, rather than at twice
  its size and scaled, which blurred it at ratios such as 125%, in Styled and Read.
- In Read, math with a backslash in it, such as `$\$3,000$` or `$\pi r^2$`, is drawn once rather
  than twice.
- A vault that is its own git repository sends its types when it syncs. Every sync took itself
  for the first, so the starter types were set aside each time and never committed.
- In Read, a list item's fold arrow is beside the item again, rather than a line or two above,
  or missing, when a video or picture is shown above it.
- Vi's `:` offers help once, not twice, and its list widens to fit a long description.
- Keyboard shortcuts wraps a long description onto more lines rather than cutting it short.
- Saving a note no longer stalls typing, however large the vault: the lists take in the one
  note saved rather than all of them again, the tags only when its tags changed, and the quick
  switcher and link suggestions when next asked. In a vault of 3,000 notes with a to-do each,
  a save took the editor away for about 685 ms, and now for under 10.
- Going to the next or previous match of find in a note scrolls it into view.
- Folding or unfolding a heading or list item keeps its line where it is on screen, rather than
  following the cursor, which the fold moved.

## 0.8.0 - 2026-11-22

### Added

- Commands for a note's lists, in the command palette: move ticked to-dos to the end of their
  lists, remove ticked to-dos, untick every to-do, and sort the list the cursor is in A to Z.
  Each keeps the lines under an item with it and is one step to undo.
- Vi's `:` runs any command of the palette by its name, as `:copy-link` or `:move-ticked`, and
  offers them as you type.
- A list item with lines indented under it folds like a heading: its arrow in Styled and Read,
  and vi's `za`, hide the lines under it, and the fold is kept for the note, by the item's words,
  so ticking it keeps it folded.
- Vi text objects: `d`, `c` and `y`, and `v` to select, take `iw`, `aw`, `iW`, `aW`, the quotes
  `i"` `a"` `i'` `a'` and backticks, the brackets `i(` `a(` `i[` `i{` `i<` with `ib` and `iB`, and
  paragraphs `ip` and `ap`, as in vim.
- Note types: a note's `type:` names one of the vault's types, each a file in `.jot/types` that
  gives its notes an icon, a color, a template and properties of their own kinds, such as a
  number, a date, a choice or a link to a note of another type. A value that does not fit is
  warned about with the note's other front matter problems. Every vault starts with Character,
  Location, Group, Item, Scene, Chapter and Event, to change or delete.
- Set a note's type from the command palette, make a note of a type from the palette or a
  notebook's menu, and see each note's type icon in the note list and in link suggestions.
  Settings has a Types tab listing each type with how many notes have it and break it, to edit,
  delete, add or restore the starters. Front matter completion offers a type's keys and values,
  and a link property offers only notes of its type.
- Properties: in Styled and Read, a note's front matter shows as a form above its text, with a
  control for each of its type's properties: a list of choices, a checkbox, a day to pick, or a
  field that offers notes of a link's type. Empty ones wait behind Show empty, and Add a property
  adds a key of the note's own. A value its type does not take says why on its row. Edit as text
  shows the front matter in Source, and Read shows the values without changing them.

### Fixed

- Clicking a dropdown or a date while its list is open closes it, rather than opening it again.
- In vi mode, text selected with the mouse is a visual selection, so `d`, `y` and `c` act on it.
- Git sync works with an SSH key that has a passphrase and no agent holding it: Jot asks for
  the passphrase in Settings, Sync, keeps it in the keyring, and gives it to SSH for each sync,
  in the app and with `jot sync`.
  Settings can forget it again.
- Hovering the sync stamp, the sync button or the trash button shows its tip again, so a failed
  sync says why where it shows.

### Changed

- Line numbers are switched on in Settings or from the command palette; the Lines toggle has left
  the note's bar.

## 0.7.2 - 2026-11-15

### Fixed

- A note opened from Tasks no longer sometimes shows a blank page with only its last line drawn
  until another note is opened.

## 0.7.1 - 2026-11-15

### Added

- Fold a heading away: the arrow by a heading in Styled and Read modes hides everything under it,
  down to the next heading of its level, and a click on the arrow or on the mark after it shows
  it again. Folds are kept for each note in the vault's `.jot/layout.yaml`, never in the note,
  and the cursor, a search or the outline going into a fold opens it. Fold all and show all are
  in the command palette and the outline, and vi mode has `za`, `zM` and `zR`.
- Jot's text follows the text size your desktop sets, such as GNOME's Large Text or KDE's font
  size, and Settings, Appearance, Text size makes it all larger or smaller on top of that.
  Ctrl+= and Ctrl+- zoom only the note's text, and Ctrl+0 puts it back; the zoom is kept.

### Changed

- Read mode shows the arrow pointer over a note rather than the text cursor, and the hand over
  links and checkboxes, which a click acts on.
- Quotes in Read mode sit a small step in from the text around them, with a bar down the left of
  each level, rather than far to the right.
- Read mode keeps reading when you find in a note: Ctrl+F searches the note as it is drawn and
  marks what it finds, without the replace row. Text can be selected with the keys, Shift and
  the arrows or Ctrl+A, and copied, or from a right-click; nothing typed changes the note. With
  vi mode on, j and k scroll, gg and G go to the start and end, / finds, Return goes back to the
  note, n and N step through the matches, y copies and Escape leaves.
- Shift+Tab takes an indent off the line, or off every line selected, anywhere in a note, not
  only in lists, and Tab indents every line of a selection rather than typing over it. In vi
  mode, `>>` and `<<` do the same for the line, and `>` and `<` for the lines selected.
- Settings, Writing, Indents chooses what Tab puts in and Shift+Tab takes off: a tab, as before,
  or 2 or 4 spaces. List items still nest under the item above. A tab now shows as wide as four
  spaces, or two with 2 spaces chosen.

### Fixed

- Finding in a note selects the whole match as you type, not all but its last letter.
- In vi mode, scrolling a note with the mouse keeps the cursor on a line in view, as in vi, so
  `i` after a scroll types where the note is shown instead of at a cursor left out of sight.

## 0.7.0 - 2026-11-14

### Added

- Import from Todoist, in Settings, the Notebooks menu, the palette and as `jot import todoist`.
  Each project becomes a task list note in a Task Lists notebook, with its sections, subtasks,
  priorities, due days, repeats, labels, descriptions and comments; Inbox tasks go to your inbox
  note. Your API token stays in the keyring, and importing again brings what changed in Todoist
  while keeping what you changed in Jot.
- YouTube and Vimeo videos play inside the note: put the link on a line of its own as an image,
  `![](https://youtu.be/...)`. Until you press play it is a card, and nothing is fetched from the
  site; then its player plays in place, privately, and its fullscreen button fills the window.

### Changed

- The bar over a note shows the mode switch first, above the formatting, so it stays put as you
  switch between Styled, Source and Read.

## 0.6.1 - 2026-11-13

### Changed

- A notebook lists and counts only its own notes, as Joplin does, in the app and in `jot ls`;
  notes in the notebooks inside it show there. A search within a notebook still finds them, and
  All notes lists every note.

### Fixed

- Vi insert mode no longer offers suggestions before anything is typed.
- A link in Styled mode leaves no gap before the text after it.
- Sidebar emoji keep their edges at fractional display scales, such as 125%.
- Notebooks, notes, to-dos, trashed notes and the links and mentions under a note show the
  pointer when hovered, as things that open on a click.

## 0.6.0 - 2026-11-13

### Breaking

- A note is no longer a task: a to-do is a checkbox. `task:`, `due:`, `done:`, `repeat:` and
  `priority:` in front matter are ordinary keys, and the Task toggle is gone. A Joplin to-do
  imports as a checkbox at the top of its note, with its day and when it was done.
- Favorites replace pins. Pinned notes are no longer read from `.jot/layout.yaml` or sorted first;
  favorite them again from the note's menu. `jot ls --json` says `favorite` in place of `pinned`.
- Find and replace moves to Ctrl+H, leaving Ctrl+R to vi's redo.

### Added

- Favorites, under Tasks in the sidebar: add a note from its menu, the palette or by dropping it
  there, drag them into your own order, and right-click to change the star.
- `tasks: off` in a note's front matter keeps its checkboxes out of Tasks, reminders and the CLI.
- Hide notes and notebooks from the lists without ignoring them, from their menus; Hide and Ignore
  sit side by side and say what each does.
- Each notebook remembers its own sort, and Settings sets the default for the rest.
- Line numbers in the left margin, from the toolbar, with the cursor's line in the accent color.
- Toolbar row two holds the modes, the outline, line numbers, a warning sign when front matter is
  invalid, and a red trash button that asks first. When saving by hand, a Save button joins them.
- Front matter completes keys and values as you type, marks the default value, and offers a month
  to pick `created:` from.
- Vi mode has a `:` command line (`:N`, `:$`, `:w`, `:q`, `:wq`, `:s`, `:%s`, `:noh`) that offers
  commands as you type, and `:help` opens the vi keys.
- Right-click a note for an edit menu with spelling, undo, cut, copy, paste and a Format submenu,
  and right-click a to-do in Tasks for its actions.
- Reference links, `[text][label]` with `[label]: Note.md` below, show as links, follow on click,
  count as backlinks and are kept up to date on renames.
- Sync shows as in Callie: a round button that turns while syncing, beside a status pill that says
  when the vault last synced and lists what is waiting.
- Ctrl+Shift+N makes a notebook.
- Settings can hide the word and character counts under notes; a note's own target still shows.
- Joplin imports run in the background, keeping notes made or edited meanwhile as they are.

### Changed

- Renaming a note can be undone and redone, from the note or the title field.
- The closing line of front matter shows, with room below it before the note.

### Fixed

- Global quick add brings Jot to the front on Wayland.
- The vi status line gives way as the window narrows instead of overlapping.
- A notebook's emoji is no longer cut off by the expand arrow.
- Completions show only while typing, and in vi only in insert mode.
- Sync buttons, Connect and Commit wait while a sync or a check runs.
- A line break before a list marker no longer doubles the marker.
- Line numbers keep clear of folded lines and drawings.

## 0.5.9 - 2026-11-12

### New

- Hold back or forward to pick a note from the trail
- Write and read only markdown links
- Switch data files between styled, source and read
- Keep this computer's settings in local.ini
- Change keyboard shortcuts in place

### Fixed

- Keep # and ? in note names out of link anchors and queries
- Read a data file kept as text again when its mode is picked
- Read hand-written shortcuts and keep fixed keys taken

## 0.5.8 - 2026-11-12

### New

- Play videos where they are embedded
- Keep the app's words in qt translation files

### Fixed

- Build the sync choices so qmlformat can lay settings out
- Embed attached videos so they play in place
- Icons, room and a themed seek bar for the media players
- Keep text positions inside the note when placing things

## 0.5.7 - 2026-11-11

### New

- Move through to-dos, the trash and the sidebar with vi keys
- Lay the outline over the note on a narrow window
- Show a tag's notes and to-dos together

### Fixed

- Say when a failed file is tried again when syncing by hand
- Show an empty date as something to press, not grayed out
- Let the floating outline take escape, not the whole window
- Give the note the keys back however the outline goes
- Hand the keys back only when the outline took them
- Keep the word count full width under a floating outline
- Keys, sort order and tag links follow the tag view
- Leave the tag view from notebook menus and search
- Draw code's surface behind it, so selecting never thickens it

## 0.5.6 - 2026-11-11

### New

- Set git sync's commit message, hooks and signing
- Rebase onto what git sync fetches, or merge
- Commit and push to git by hand when the vault says
- Set how often sync runs, or only when asked

### Fixed

- Rebase only a clean tree, so nothing set aside can clash
- Read uncommitted changes without git's index lock
- Count files renamed upstream as changed there
- Write whole numbers exactly and cap the sync interval

## 0.5.5 - 2026-11-11

### New

- Ignore paths by vault patterns and .gitignore files
- Adopt a vault's own git origin however it is written
- Find and replace in the note with ctrl+f and ctrl+h

### Fixed

- Escape ignored notebook names and keep .jot in git sync
- Keep tokens out of the origin shown in git errors

## 0.5.4 - 2026-11-11

### Added

- Double-click a note in the list to rename it there. Rename, from a note's menu or the keyboard,
  does the same, bringing the list back if it was put away.
- What's new shows a release's breaking changes first, in red.
- Double-click a to-do in Tasks to set its day and repeat, as Ctrl+Shift+D does in its note; a
  task note's go in its front matter.

### Changed

- The notebooks and the note list put themselves away together as the window narrows, and come
  back together, as the title bar's button shows or hides both. Shown on a narrow window, they lie
  over the note instead of squeezing it, and go again with a click on the note or a note picked.
- A data table's column headings look clickable, lighting up under the pointer with a tip that says
  a click sorts, and the column sorted by shows an arrow for which way.

### Fixed

- Renaming a notebook types the new name where the old one was, in a field the shape of its row.
- A data table's tools, Undo and Redo among them, wrap onto more lines on a narrow window instead
  of being cut off.
- In vi mode, the status line hides while a data file shows as a table, and comes back with its
  text.

## 0.5.3 - 2026-11-11

### Breaking

- To-dos no longer read Obsidian Tasks' emoji markers (📅, 🔁, ✅): write `@due`, `@weekly` and the
  other plain markers, and `@done`, instead.
- @labels are gone: an `@word` on a to-do is now just a word. Use tags.

### Added

- To-dos have a priority, as in Todoist: `@p1` urgent, `@p2` high, `@p3` medium and `@p4` low, or
  `priority: p1` on a task note. Quick add reads a bare `p1` too. The task list flags each in its
  color and filters by priority, Read mode says 🚩 Urgent,
  and `jot tasks --priority p1` narrows the list.
- Settings has a Tasks tab, in place of Reminders, with the reminders and a choice of how the
  to-do list is ordered: by due date, when the note was made, name or priority, either way round.
- A syntax guide in the help menu, below Keyboard shortcuts, explains what Jot reads in a note:
  links and embeds, tags, to-dos and their markers, front matter, tables, math, diagrams and
  CriticMarkup.

### Changed

- To-dos say when they are due, how they repeat and when they were done in plain words instead of
  emoji: `@due 2026-11-02 14:00`, `@daily`, `@weekly`, `@monthly`, `@yearly`, `@weekdays`,
  `@every 2 weeks on monday` and `@done 2026-11-01`. Days typed another way, as `@due tomorrow 3pm`,
  `@due 11-14-2026` or `@done yesterday`, and `@done` alone, become dates when you leave the line, and a to-do said
  done is ticked. Typing `@` on a to-do offers them, with
  today, tomorrow and next week as days. The editor colors each kind its own way, and Read mode
  shows them as 🔁 weekly, 📅 Nov 2 and ✅ Nov 1.
- A task note can repeat, with `repeat: every week` in its front matter: completing it moves its
  due day on instead of finishing it.

### Removed

- @labels on to-dos and task notes, with the Labels section of the sidebar, the label filter
  and `jot tasks --label`. Tags are the one way to sort notes and to-dos; an `@word` is now just
  a word.

## 0.5.2 - 2026-11-10

### Added

- The notebooks and the note list put themselves away as the window narrows, the notebooks first,
  and come back as it widens. A button at the left of the title bar, or Ctrl+\, puts them away or
  brings them back by hand.
- In vi mode, what a yank takes flashes in the selection's color for half a second.
- In vi mode, f, F, t and T reach past the line, as in flash.nvim: the character's other matches
  that way are marked, and pressing f, F, t or T again steps on or back through them.

### Changed

- The format row's record button is a microphone, and a stop square while recording.
- Formatting buttons that do not fit the format row go into a more menu at its end, instead of
  wrapping onto more lines.

### Fixed

- On a narrow note, Delete becomes a trash can and the title gets a little smaller as needed, so
  the title keeps its words whole.

## 0.5.1 - 2026-11-09

### Added

- Source mode highlights the Markdown as written: heading, list and task marks, emphasis, links,
  front matter, and code by its language, with every mark shown and nothing resized.
- A sound embedded on a line of its own plays in place in Read mode, as in the editor.
- A notebook can have a word target and a deadline, set from its menu. Under its notes, the footer
  shows the words so far and how many a day it takes to make the deadline.

### Changed

- Settings has Writing and Reminders tabs, so each tab fits without scrolling.

### Fixed

- Exporting a note keeps the first word of each footnote.
- Restore is off, saying why, for a past version the same as the note now.
- The outline's headings line up under its title.
- Read mode draws checkboxes like the rest of Jot's, with ticked tasks struck through.
- On a narrow window the format row moves its switches below the formatting buttons instead of
  piling the buttons into a column, and a long notes folder name is cut short in the title bar.

## 0.5.0 - 2026-11-09

### Added

- A setting to save notes only on Ctrl+S instead of as you type. A dot by the title marks changes
  not yet saved, and Jot asks before leaving a note or quitting with any.
- Typing a colon and part of an emoji's name, as `:fox`, offers matching emoji to put in, chosen
  with the arrows and Return like wikilinks.
- A `${toc}` line, as Joplin writes it, shows the note's headings as links, kept up to date as
  they change, in the editor and when reading.
- An outline of the note's headings beside it, from the format row or Ctrl+Shift+O, marks the
  one the cursor is under and goes to any of them.
- Tabs: a middle click or Ctrl+click on a note, or Open in a new tab from its menu, opens it in a
  tab of its own. Ctrl+Tab and Ctrl+Shift+Tab move between tabs, and Ctrl+W closes one.
- Templates: notes in a Templates notebook make new notes from a notebook's menu or the command
  palette, with the title, date and time filled in. Today's note, from the palette, opens the
  day's note in a Daily notebook, made from a Daily template when there is one.
- Word and character counts under each note, for the selection too, with progress toward a
  `target:` in its front matter, the words written today and a daily goal's streak, set in
  Settings.
- Focus mode fades all but the paragraph being written, typewriter scrolling keeps its line in
  the middle of the window, and F11 goes fullscreen with only the note.
- CriticMarkup edits show as additions and deletions, and its comments as notes in the margin
  beside their lines, where the window has room.
- Export a note to DOCX, ODT, PDF, ePub or HTML through Pandoc, from its menu or the command
  palette, in Pandoc's own look or standard manuscript format (Shunn).
- Spellcheck underlines words the dictionary does not know, with suggestions on a right click,
  in the desktop's language, a vault's or a note's own.
- Record from the microphone into a note, from the format row or the command palette. A sound
  embedded on a line of its own plays there.
- LaTeX math, `$...$` in a line and `$$` on lines of their own, is drawn off the cursor's line
  and when reading, through MicroTeX.

### Fixed

- Pictures added by dropping or pasting a file show when reading the note.

## 0.4.1 - 2026-11-07

### Added

- The links to a note and its mentions without a link fold under their headings, open to begin
  with.
- Trash can permanently delete a note, or empty itself, each after asking.
- Searching notes also finds those in the trash, listed under In the trash; choosing one shows it
  in Trash. A setting leaves the trash out. Trash has a search of its own, and right-clicking a
  note there restores or permanently deletes it.
- Ctrl+Z and Ctrl+Shift+Z outside the editor undo and redo moving a note to the trash or bringing
  it back, as well as ticking to-dos. One that would move a note to the trash asks first.
- Moving a notebook to the trash can be undone and redone too, bringing it back with everything
  left in it.
- Resting on a button that is off says why, as on Edit as table when the text is no list of
  records, or New note in Trash.

### Changed

- Trash sits at the foot of the sidebar with a 🗑️ emoji, which can be changed or removed from its
  right-click menu.
- Tasks has a ✅ emoji in the sidebar, which can be changed or removed from its right-click menu as
  Trash's can.
- The + button makes a note straight away, as Ctrl+N does; a note's extension can be changed
  after, and data files are still in a notebook's right-click menu. In Trash it is off, as there
  is no notebook for the note to go in.
- The Vi status line is flat, with only the mode on a color of its own, so nothing on it looks
  like a button.
- The Vi status line says how far through the file the cursor is, from 0% on the first line to
  100% on the last, rather than All, Top or Bot.
- Jot keeps deleted notes in its own trash, in the vault's .jot/trash folder, rather than the
  desktop's. A setting under General either keeps them until they are deleted or hands them to the
  desktop's trash after 30 days.
- Settings lists its tabs down the left, under its title, and keeps one size, scrolling a tab only
  when the window is too small for it.

### Fixed

- Choosing Trash no longer leaves the notebook or tag chosen before highlighted, and the trash
  list's rows are evenly padded.
- Search results show when each note last changed, rather than 12/31/69.
- In vi mode, leaving Insert no longer can leave a second cursor drawn on the note.

## 0.4.0 - 2026-11-07

### Added

- A JSON or YAML file holding several lists of records, under keys or in several YAML documents,
  opens as a table with a tab for each list. An edit in a tab rewrites only that list, so the rest
  of the file stays as it was.
- Trash in the sidebar lists the notes deleted from the vault, from the desktop's trash and Jot's
  own, newest first. Read one there, or restore it where it was, with its attachments. Jot never
  empties the trash.
- With vi mode on, a status line across the foot of the editor shows the mode in caps and in its
  own color, the file and its kind, the line and column, how far down the view is, and the day
  and time.

### Changed

- Removing a table row or column asks first: its X turns into a trash can in the same place, and
  a second click removes it.
- Diagrams take every color from the theme: timeline sections, pie slices, chart series and git
  branches come in the theme's sticker colors, with text that reads on each.

### Fixed

- Shift and the mouse wheel scroll a table across over its column and row headers too, not only
  over its cells.
- A wide table's bar for scrolling across sits right under its last row, not at the bottom of the
  window, where it was often out of view.
- Double-clicking a table column's heading to rename it no longer sorts the table twice, which
  could close the name field as it opened. A single click still sorts.

## 0.3.0 - 2026-11-06

### Added

- JSON, CSV, TSV and YAML files in a vault show in the note list with their extension, count in
  their notebook, turn up in search and the switcher, and open in Jot from a link, to edit as
  text.
- Data files are colored by their kind, JSON and YAML by their syntax and CSV and TSV column by
  column, with line numbers and the bracket by the cursor matched to its partner. When one stops
  reading as its kind, a line above it says where and why, and a click goes there.
- A JSON, CSV or TSV file holding a list of records opens as a table: a row per record and a
  column per field. Edit cells in place, sort by a column, filter rows, add and remove rows and
  columns, rename columns, and undo. JSON keeps its numbers, booleans and nulls, and nested values
  open in an editor of their own. Saving rewrites only what changed, so the rest of the file keeps
  its formatting, key order, quoting and line endings. Values that differ in kind from the rest
  of their column are marked. "Edit as text" shows the file as it is.
- A data file with a JSON Schema beside it, `<name>.schema.json` or the file its `$schema` names,
  is checked against it: the table marks each value that breaks it, says why, and offers the
  values the schema lists while you type. `jot check data/*.json` does the same from the command
  line, printing `file:line:column: problem` and exiting non-zero, for CI.
- Mermaid diagrams in a `mermaid` code block are drawn in place, in the theme's colors and the
  note's font, in the editor and in Read. Put the cursor in the block to edit its text. A diagram
  with a mistake in it stays as code. Drawn by [Pele](https://pele.run), inside Jot: nothing is
  fetched from the web.
- A YAML file holding a list of mappings opens as a table too. Edits keep its comments, key
  order and quoting wherever the values did not change, and nested lists and mappings edit as JSON.
- New, in the title bar, and New file, in a notebook's menu, make a JSON, CSV, TSV or YAML file
  that starts with one example record, so it opens as a table. A new note still empty, named
  `people.csv`, becomes a CSV file the same way.
- Ctrl+Q quits Jot, and F5 syncs.
- Settings, Developer: Developer mode shows each note's file path under its title, to copy, and
  Log debug details writes Jot's debug lines to its log, as in Callie.

### Changed

- Back and forward sit beside the title, and the title bar's buttons are spaced as in Callie.

### Fixed

- Delete, and Edit as table, line up with the first line of a note's title.

## 0.2.0 - 2026-11-03

### Added

- Sync a vault with another folder, such as a NAS, a USB drive or a network share, and so with
  other computers syncing with it: Settings, Sync. Jot syncs when it opens, shortly after you
  write, and every few minutes; the title bar shows how it stands, and a click syncs now. Edits
  made on both sides are merged, front matter key by key, or both versions kept; a delete never
  wins over an edit, and what a sync deletes goes to the vault's trash.
- Sync with an S3-compatible bucket too, such as on AWS, Cloudflare R2, Backblaze B2, Wasabi or
  MinIO: Settings, Sync, Sync with S3. Jot checks the bucket first, and keeps the key in your
  desktop's keyring.
- Sync with a git repository, on GitHub, GitLab, Codeberg, your own server or a NAS over SSH:
  Settings, Sync, Sync with git. Jot reaches it as git does from a terminal, with your SSH keys
  or saved logins, commits each sync, and keeps pictures, PDFs, audio and video in Git LFS.
  Edits clashing in a note are merged or kept as a conflict copy, never left as conflict
  markers.
- `jot sync` syncs the vault once from the command line.
- When another version of a note was kept beside it, as when two computers changed the same
  lines, the note says so, and Compare shows the two side by side with what differs marked, to
  keep this one or use the other. Either way, what is let go can be brought back.
- The same goes for notes in a folder that Syncthing, Nextcloud, ownCloud or Dropbox syncs: the
  copies they keep when two versions clash show beside the note, to compare and resolve.
- Past versions show what changed, line by line, against the note now or any other version,
  with the whole text a click away. Old versions thin out as they age: all from the last day,
  then one an hour for a week, one a day for a month, and one a week after.
- Add a to-do from anywhere: turn on Settings, Keyboard, Quick capture, and a system-wide key
  (Ctrl+Alt+J unless your desktop gives another) opens quick add, even with Jot's window
  closed. Or bind any key to `jot-gui --quick-add` in your desktop's shortcut settings.

### Fixed

- Menus are as wide as their entries need, so the task view's menu in a narrow column shows
  Today, Upcoming and the rest rather than blank or cut-short entries.

## 0.1.2 - 2026-11-03

### Added

- Vi mode's f, F, t and T go along the line to the next character typed, ; repeats the last one,
  and a comma repeats it the other way when the leader is another key. They select in visual
  mode, and d or c before them cuts or changes up to that character.
- A Done view in Tasks lists the to-dos ticked off and the task notes completed, most recently
  first, under the day they were done; unticking one there opens it again.
  `jot tasks --view done` lists them too.
- Back and forward through the notes opened, as in a browser: Alt+Left and Alt+Right, a mouse's
  back and forward buttons, the arrows in the title bar, or Ctrl+O and Ctrl+I in vi mode. Going
  back returns to where the cursor was, and the way follows notes renamed or moved and passes
  over those trashed.
- Ctrl+Shift+D sets the day and repeat of the to-do at the cursor:
  words in it such as "water the plants every week" or "call Soren tomorrow 3pm" become its
  markers, as quick add writes them, and with none, a popup takes them typed or a day picked.
  Emptied, it takes them away. A line that is no to-do becomes one.

### Changed

- Ticking a to-do writes the day it was done after it, as `✅ 2026-11-02`, as Obsidian Tasks
  does, and unticking it takes that away.

### Fixed

- The task view's switch and + fit a narrow middle column: the switch takes shorter labels, and
  at its narrowest becomes a menu, rather than being cut off.

## 0.1.1 - 2026-11-02

### Fixed

- The task view's Today, Upcoming, Anytime and All switch lines up with the + beside it.
- Editing a note's `title:` updates the title above it, and clicking that title no longer puts the
  old one back.
- Holding h, l or another key with accented letters in vi normal or visual mode keeps moving,
  rather than waiting to offer the accents.
- Ctrl+Z and Ctrl+Shift+Z undo and redo a to-do ticked, or a task note completed, from the task
  view. Ticking the note shown keeps the editor's own undo, and ticking a box in a note is one
  step to undo.

## 0.1.0 - 2026-10-31

### Added

- Import from Joplin reads the Joplin app on this computer when it is there, so nothing needs
  exporting first; a .jex export still works. `jot import joplin` with no file does the same.
- Joplin's note history comes across too: importing from the Joplin app brings each note's
  revisions in as past versions, at the times Joplin kept them.
- Past versions: Jot keeps earlier versions of each note, one when you start editing it and then
  one every ten minutes while you write. Open them from a note's menu, the command palette, or
  the leader key then h, read any of them, and restore one; what it replaces is kept too. They
  are plain files in the vault, under `.jot/history`, so they sync and back up with your notes.
- Reminders: a to-do notifies when it comes due, at its time, or at 9:00 on its day when it has no
  time; the morning time is in Settings. The notification opens the to-do, ticks it done, or
  snoozes it for 10 minutes. Those that came due while Jot was closed are told when it starts.
- Jot keeps running in the tray when its window closes, so reminders still come, and can start
  when you log in. Opening Jot again brings back the window rather than a second Jot.
- To-dos can repeat: `🔁 every week`, `every 2 weeks`, `every monday`, `every weekday` and the
  like, or "every week" in quick add. Ticking one writes the next one, due on its next day.
- Quick add: press Ctrl+Shift+A, or the + in Tasks, and type a to-do as you would say it, "call
  Soren tomorrow 3pm @minutes #calls" or "water the plants every week". Jot shows the day, time,
  repeat and labels it read, then adds a checkbox to the Inbox note, which `inbox:` in
  `.jot/vault.yaml` can name. `jot add` does the same from the command line.
- Tasks has Today, Upcoming, Anytime and All views, as a to-do app does. A checkbox can say when
  it is due and give itself labels, in the format of Obsidian's Tasks plugin:
  `- [ ] Call Soren @minutes 📅 2026-10-29 14:00`. Labels are listed in the sidebar, and choosing
  one, or a tag while in Tasks, narrows the list. Task notes take labels in `labels:`. The badge
  on Tasks counts what is due today or overdue.
- `jot tasks` takes `--view`, `--label` and `--tag` to match. Its JSON names a to-do's words
  `title` rather than `text`, and adds `note`, `due`, `repeat`, `labels` and `tags`.
- A reading view: choose Read beside Styled and Source, or press Ctrl+Shift+R, to see the note
  drawn as it reads, with tables, quotes, code and images. Links, wikilinks and tags open what
  they lead to, and a click on a checkbox ticks it. Formatted is now called Styled, to make room.

### Changed

- When a note changes elsewhere while you are typing in it, such as from a sync, Jot merges the
  two when they touch different lines, and the cursor stays where you were. Only where both
  changed the same lines is the other version kept aside as a conflict copy, as before.
- Callie Light's pink is deeper, with white text on it, so buttons and what is selected are
  easier to read.

### Fixed

- Renaming or moving a note keeps links to its attachments working, in the note itself and in
  any other note that links straight to one of them.
- Moving a note to the trash asks first when other notes link to its attachments, and keeps
  them unless you choose to trash them too. The editor's Delete asks the same.
- A note with both Windows and Unix line endings keeps each line's own when saved, rather than
  every line taking Windows endings; new lines take the kind most of the note uses.
- A note's attachments folder left empty, as when its files were deleted in a file manager, is
  removed when Jot opens the notes folder or the note.

## 0.0.12 - 2026-10-27

### Added

- Notebooks can have an emoji, shown before their name in the sidebar and wherever notebooks are
  listed. Choose one from a notebook's menu, by typing words of its name. It is kept in the
  notes folder's `.jot/layout.yaml`, so it syncs with the notes, and notebooks imported from
  Joplin keep theirs.
- The note list can be ordered by when notes were made, as well as by when they changed or by
  title, and `jot ls --order created` does the same.
- Pin a note from its menu, or from the command palette, to keep it at the top of the list. Pins
  are kept in `.jot/layout.yaml` too, and `jot ls` lists pinned notes first.
- Nested tags, such as `#novel/ch1`, show as a tree in the sidebar that folds like the notebooks,
  each with how many notes it covers. A tag that others are nested in shows even when no note
  has it itself, and so does `jot tags`.

## 0.0.11 - 2026-10-27

### Added

- A command palette: press Ctrl+Shift+P, or the leader then c in vi mode, and type a few letters of
  any command to run it, including those only in menus. Commands that cannot run at the moment
  are left out.

### Changed

- Choosing a file or folder opens your desktop's own file chooser, with its places and
  bookmarks, rather than a plain one of its own.

## 0.0.10 - 2026-10-27

### Added

- Import from Joplin: choose a Joplin export (.jex) from Settings › Notes folder, or from a
  notebook's menu to import into it. Jot says what it will bring across before it does. Notebooks
  become folders, and tags, to-dos, links and attachments come across. Importing again only brings
  what changed in Joplin, never over your edits in Jot. Where Joplin recorded a note being written
  is left out.
- `jot import joplin <export.jex>` does the same from the command line, with `--dry-run` to see
  what it would do first.
- `jot tags` lists every tag, with how many notes have it.

## 0.0.9 - 2026-10-25

### Fixed

- The date picker's month arrows go to the next and previous month again; west of UTC, Next stayed
  put and Previous skipped a month.

## 0.0.8 - 2026-10-19

### Added

- "Report a problem" in the ? menu files a bug or an idea as a public GitHub issue without a GitHub
  account, and shows the details it includes before you send them.
- `jot donate` opens Jot's Ko-fi page, and `--print` prints its link instead.

## 0.0.7 - 2026-10-17

### Added

- The installer adds the Greylock Labs repository at <https://packages.greylocklabs.org>, so Jot's
  updates come with `dnf upgrade` or `apt upgrade`.

## 0.0.6 - 2026-10-17

### Changed

- Jot has its own website, [jotwriter.org](https://jotwriter.org), and its installer moved there:
  `curl -fsSL https://jotwriter.org/install.sh | sh`. The old addresses on callieapp.org keep
  working.
- Jot's code, issues and releases moved to [github.com/greylocklabs/jot](https://github.com/greylocklabs/jot).
  The About dialog, problem reports and `jot upgrade` use the new addresses.

## 0.0.5 - 2026-10-16

### New

- Settings, Theme, Note text: write notes in the theme's font, a serif or a mono one.
- Code blocks take their colors from the theme, worked out from its accent, so they match it.
  A theme file can set them, and the note font, in a new `[editor]` section.
- Notebooks can be made, renamed and moved without a file manager: the + beside Notebooks makes
  one, a double-click renames one, and dragging a note or a notebook onto another moves it there.
  Links to the notes inside keep working.
- Right-click a note for Open, Rename, Move to, Copy link, Show in Files, Make a task and Move
  to trash, or a notebook for a new note or notebook inside it, Rename and Show in Files. The
  Menu key opens the selected note's.
- The sidebar and the note list can be made wider or narrower by dragging their edges; a
  double-click puts one back. While a note or notebook is dragged, a copy of it follows the
  pointer.
- The format row's Formatted and Source buttons switch between styled and as-written Markdown,
  its Task switch makes the note a task, and its H button holds the three heading sizes. Done is
  a checkbox.
- Delete moves the selected note, or the notebook clicked in the sidebar, to the trash after
  asking; a notebook's menu offers the same. A notebook goes with everything in it.
- Vi mode, under Settings, Keyboard. Notes open in normal mode, where h, j, k and l move, x, dd
  and p edit and u undoes; i, a or o start typing and Esc stops, and v selects. Out of a note,
  j and k go through the list, and / searches it: Enter goes to what was found, Esc clears
  the search and leaves it. A leader key, comma by default, starts commands such as a new
  note or the tasks, and shows what can follow it if the next key is slow to come.
- The keyboard shortcuts list (F1) is made from the same table as the shortcuts themselves,
  vi mode's keys included.

### Changed

- To-dos are now tasks, everywhere: the sidebar's Tasks, the Task button, and `jot tasks`. A
  note that is a task says `task: open` or `task: done` in its front matter; `todo:` is no longer
  read.

### Fixed

- The keyboard shortcuts dialog shows again.
- The fold arrow beside a notebook comes to a clean point.
- A long note opens at its title, not scrolled part way down.
- The sidebar leaves room under the title bar.
- `jot upgrade` on a computer without Jot's package names Jot's installer, not Callie's.

## 0.0.4 - 2026-10-15

### New

- Lists carry on as you type: Return starts the next bullet, number or unticked box, Return on an
  empty item ends the list, and Tab and Shift+Tab nest and unnest items. Shift+Return breaks the
  line without a new item.
- Tables: the format bar's table button adds one, or lines up the one you are in. Tab and
  Shift+Tab move between cells, padding them so the columns align; Tab in the last cell and
  Return add a row, and Return on an empty last row ends the table. Tables show in a monospace
  font so the columns line up on screen too.
- Typing `[[` offers your notes as you go, by title, alias or folder. Arrows choose one, Return
  or Tab puts it in and closes the link, and Escape puts the list away. When two notes share a
  title, the link names its folder too.
- Ctrl+/ or the Source button shows a note's Markdown exactly as written, in the monospace font,
  with nothing folded away; again brings the styling back. Jot remembers which you prefer.
- Code blocks are colored by their language, named after the opening fence (` ```python `,
  ` ```rust `, ` ```sh ` and hundreds more), through KDE's syntax highlighting.

## 0.0.3 - 2026-10-15

### New

- Open a folder of Markdown notes as your vault. The sidebar lists its notebooks, which fold, and
  its tags; the middle column lists their notes, newest or by title, and searches them; Ctrl+P
  finds any note by a few letters of its title, an alias or its folder.
- Write notes in Markdown that styles itself as you type: headings grow, and the marks behind
  emphasis, links and code fold away except on the line you are on. Notes save as you type.
  Ctrl+N makes a note, its title renames it and every link to it, Ctrl+click follows a link (or
  makes the note a wikilink names), and a click ticks a task.
- Paste an image, or drop files on a note, to keep them beside it in its `.assets` folder. An image
  on a line of its own shows in place of its link.
- Under each note, the lines that link to it, and the notes that name it without a link. Resting the
  pointer on a link shows the start of the note it leads to.
- To-dos, in the sidebar: notes that are to-dos, soonest due first, and every unticked box in the
  vault. Ticking one changes its note; choosing one opens the note on that line.
- `jot status`, `ls`, `search`, `new`, `show`, `open` and `todo` work on your vault from a terminal,
  with `--json` for scripts; `jot new` takes a note's body from a pipe.
- A row of formatting over each note: headings, bold, italic, strikethrough, code, links, lists,
  checkboxes, quotes and code blocks, each also undone in one step, and most with a shortcut. The
  To-do button makes the note a to-do, with a due date and a Done switch under its title.
- Settings, under the title bar's slider button or Ctrl+,: change the notes folder, pick, import,
  export or recolor a theme, and turn off the daily check for new releases. The ? menu copies debug
  info, reports a bug, lists the keyboard shortcuts, says what is new, and tells you when an update
  is out.
- `jot upgrade` and `jot downgrade` install another release, `jot logs` and `jot doctor` help with
  bug reports, and the `jot` command completes in bash, zsh and fish.

## 0.0.2 - 2026-10-14

### New

- Add an install script

## 0.0.1 - 2026-10-14

### New

- A first window with Callie's look: the shared themes, a rounded frame and its own title bar.
- `.deb` and `.rpm` packages for Fedora, Debian and Ubuntu.
