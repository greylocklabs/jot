# Data files

JSON, YAML, CSV and TSV files in a vault sit in their notebooks beside the notes, turn up in
search and open from a link.

- A file holding a list of records opens as a table: a row per record and a column per field.
  Edit cells in place, sort by a column, filter rows, add, rename and remove rows and columns,
  and undo. Saving rewrites only what changed, so the rest of the file keeps its formatting.
- "Edit as text", or the Source mode, shows the file as it is, colored by its kind, with a line
  over it saying where and why it stops reading as JSON, YAML or CSV.
- New, in the title bar, and New file, in a notebook's menu, make a file that starts with one
  example record.
- A date column's cells open a month to pick a day from, with a day in words such as "fri" or
  "the 12th" typed in it, and are written as 2026-03-14. Typing in the cell writes it as text. A
  column is a date column when its schema says `"format": "date"`, or, with no schema, when every
  value it has is such a date.

## Links to notes

A value that is one link to a note and nothing else, written as a note's link properties are,
`note: "[[Mara Vey]]"`, is a link. The table shows the note's name, or the label after a `|` as in
`"[[Mara Vey|the ferrywoman]]"`, and Ctrl+click opens it, as a click does while reading. The note
lists the file among its backlinks, and renaming the note rewrites the link. A link names a note
by its name, by a path from the file's folder, `"[[../Cast/Mara Vey]]"`, or by a path from the
vault's root starting with `/`. In YAML the link is quoted, since YAML reads `[[ ]]` bare as a
list.

## Schemas

New schema, in a file's table or its menu in the note list, writes `cast.schema.json` beside
`cast.json` from what it holds: a property for each column, typed from its values, for you to
tighten. Schema file, in a notebook's New file menu, starts one from scratch.

A file with a JSON Schema beside it, as `cast.schema.json` for `cast.json`, or the file its
`$schema` names, is checked against it: the table marks each value that breaks it, says why, and
offers the values the schema lists as you type. From a terminal, `jot check data/*.json` prints
`file:line:column: problem` for each and exits 1, for CI.
