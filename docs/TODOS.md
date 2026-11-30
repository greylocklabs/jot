# To-dos

A to-do is a checkbox in any note. When it is due, how it repeats, how urgent it is and when it
was done are written after it in plain words, each starting with `@`:

```text
- [ ] Call Soren #calls @due 2026-11-02 14:00 @p1
- [ ] Review the budget @every 2 weeks on monday @due 2026-11-02
- [-] Book the ferry @cancelled 2026-11-03
```

The [syntax guide](../data/syntax.md#to-dos) lists every word Jot reads, and typing `@` on a
to-do offers them. Ticking one that repeats writes the next one above it, and `[-]` marks one that
will not be done. Clicking a box in a note moves it on: open, done, cancelled, open again.

## Views

Tasks, in the sidebar, gathers the to-dos of every note: Today (with what is overdue), Upcoming,
Anytime, All, Done, Cancelled, and the Inbox, where quick add puts them. Each can narrow to a priority, and
the search box finds to-dos as well as notes, as `due:..friday NOT #home`. Under each note, its
backlinks list the to-dos that link to it.

## Adding

- Quick add, Ctrl+Shift+A, takes a to-do as you would say it: `call Soren tomorrow 3pm p1 #calls`.
- Settings, Keyboard, can give quick add, or any other command, a key that works from anywhere on
  the desktop, even with Jot's window closed.
- A `jot://capture?title=&url=&text=` link, as from a browser bookmarklet, opens quick add with a
  page's title and address; see the [README](../README.md).
- `jot add` adds one from a terminal, and `:Jot add` from Neovim.

## Reminders

Jot reminds you as a to-do comes due, at its time or, for one with only a day, at the time set in
Settings, Tasks. With the window closed, Jot stays in the tray so reminders still come.

## Daily notes

A note for each day, as `Daily/2026-11-30.md`, is made when first opened, from the `Daily`
template when there is one. Alt+Page Up and Alt+Page Down go to the days before and after, links
to days such as today or next friday reach them, and Settings, Writing, can open today's note when
Jot starts. A vault's `daily` setting names its folder; see [FORMAT.md](FORMAT.md).
