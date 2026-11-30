# Importing

## Joplin

Import from Joplin in Settings, the Notebooks menu, the command palette, or with
`jot import joplin`. Jot reads the Joplin app on this computer when it is there, so nothing needs
exporting first; a `.jex` export works too. Notebooks, notes, tags, to-dos and attachments come
across, and each note's revisions come in as past versions, at the times Joplin kept them.
Importing again brings what changed while keeping your edits in Jot. `--dry-run` shows what it
would do.

## Todoist

Import from Todoist in Settings, the Notebooks menu, the command palette, or with
`jot import todoist`. Each project becomes a task list note in a Task Lists notebook, with its
sections, subtasks, priorities, due days, repeats, labels, descriptions and comments, and Inbox
tasks go to your inbox note. The API token stays in the desktop's keyring, and importing again
brings what changed in Todoist while keeping what you changed in Jot.
