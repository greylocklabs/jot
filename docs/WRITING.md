# Writing

A note is a Markdown file, and the editor styles it as you type: headings grow, emphasis shows,
and the marks behind them fold away except on the line you are on. The
[syntax guide](../data/syntax.md), in the help menu, shows everything Jot reads.

## Modes

The switch over each note picks how it shows:

- **Styled**, the default, to write in with the Markdown styled.
- **Source**, the Markdown exactly as written, with line numbers if you like.
- **Read**, the note drawn to read, with links to click.

Outline, beside the switch, lists the note's headings. Ctrl+click a heading's fold arrow to show
that section alone; the bar over it shows the whole note again. Settings, Writing, sets how many
characters a line holds before it wraps, and a vault can set its own `lineWidth`.

## Formatting

- The row over each note formats the selection, makes lists, to-dos, callouts and tables, and
  records sound.
- `/` at the start of a line, or after a space, offers headings, a to-do, a table, a code block,
  a callout, today's date, a link to today's note and the vault's templates.
- Return carries a list on. Alt+Up and Alt+Down move the list item, section, table row or
  paragraph at the cursor, and Shift+Alt+Left and Right raise or lower a heading.
- Pasting from a web page or a document writes its formatting as Markdown, and Ctrl+Shift+V
  pastes plain text.
- Pictures pasted or dropped are kept beside the note and shown in place; drag a picture's corner
  to size it.
- Ctrl+F finds in the note and Ctrl+H replaces.

## Words

Under each note are its words, characters and those written today. Front matter `target: 2000`
gives a note a word target, and Settings, Writing, a daily goal. Spelling is checked in the
language `lang:` names, or the desktop's.

## Export

"Export the note..." writes the note out with [Pandoc](https://pandoc.org) as a Word or
OpenDocument file, a PDF, an ePub book or a web page, in Pandoc's own look or standard manuscript
format. PDFs use LaTeX when it has the packages Pandoc needs, and otherwise Typst or WeasyPrint if
one is installed. For LaTeX, install `pandoc-pdf` on Fedora, `texlive-latex-recommended` and
`texlive-latex-extra` on Debian and Ubuntu, or `texlive-latexextra` and
`texlive-fontsrecommended` on Arch.
