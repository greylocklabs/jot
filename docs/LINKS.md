# Links

Links between notes are plain Markdown, as `[Mara](Characters/Mara%20Vey.md)`, so other apps
follow them too.

- Type `](` after a link's words, or press Ctrl+K, to pick the note to link to. Days such as
  today or next friday link to their daily notes.
- Following a link to a note that does not exist yet makes it.
- Resting on a link previews where it leads.
- When a link could mean more than one note, as when two notebooks each have a Mara, clicking it
  asks which, and can point the link at the one you pick.

## Backlinks

Under each note are the notes that link to it, the to-dos that do, with their due days to tick
there, and the notes that name it without a link. A data file that links to it, with a value
such as `"[[Mara Vey]]"`, is listed too.

## Moving and renaming

- Renaming a note, or a notebook, rewrites every link to it, in the style each was written in.
- "Move section to note..." or "Move selection to note...", in the right-click menu, moves text
  to the end of another note you pick, and can leave a link to it where the text was.

## Broken links

`jot check` lists the links in a vault that reach no note or file, and exits 1 when there are
any. Editors on `jot lsp` mark them as you type, along with links to headings a note lacks.
It also lists attachments no note links to anymore, with `"attachment": true` under `--json`;
those alone leave the exit code at 0.
