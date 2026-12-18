# Contributing to Jot

## Commit messages

Jot uses [Conventional Commits](https://www.conventionalcommits.org), enforced by
commitlint in CI and optionally by a local hook.

```text
<type>(<scope>): <subject>

<body>

<footer>
```

Types: `build`, `chore`, `ci`, `docs`, `feat`, `fix`, `perf`, `refactor`, `revert`,
`style`, `test`.

Scopes: `core`, `gui`, `qml`, `editor`, `theme`, `cli`, `sync`, `import`, `packaging`, `data`,
`site`, `ci`, `deps`, and `deps-dev` for Dependabot's updates to development dependencies. Omit
the scope for genuinely cross-cutting changes.

Rules the linter enforces:

- Subject is lower case, imperative mood, no trailing period.
- Header is at most 72 characters.
- Body lines wrap at 100 characters, with a blank line before the body.

Good:

```text
feat(editor): dim markdown markers outside the cursor's block
fix(core): keep front matter when a note has windows line endings
docs(theme): explain why tokens live in a singleton
```

Bad:

```text
Updated stuff.
feat(qml): Added drag and drop to the notebook tree, which required changes to NoteList
fix: bug
```

Write the body when the change needs a reason. Explain why, not what. The diff already
says what.

### Local hook

```sh
npm install
git config core.hooksPath .githooks
```

The hook exits silently if `node_modules` is missing, so contributors who do not want a
Node toolchain can rely on CI instead.

## Comments

Comments are for the reader who understands the language but not the decision. Keep them
short and explain intent.

- Use `///` on public types and functions in headers, and on the root of every QML
  component. Say what it is for and what it deliberately does not do.
- Use `//` inline, sparingly, to explain why something non-obvious is the way it is.
- One or two sentences. If a comment needs a paragraph, either the code should be
  restructured or the explanation belongs in a document.
- Sentence case, ending with a period.
- No em dashes. Use a colon, a comma, or a second sentence.
- Do not restate the code. `// increment i` earns nothing.
- Never commit commented-out code. Git remembers it.
- Wrap comments at the same 100 column limit as code.

`TODO` format, so they can be found and retired:

```cpp
// TODO(sync): drop once transports report their own capabilities.
```

Good:

```cpp
/// Front matter is a `---` line at the very start of the note, closed by a `---` or `...`
/// line. Anything else, including an unclosed fence, is all body, so no text is lost.

// Re-hash only when size, mtime or inode changed; hashing every note on startup is slow.
```

Bad:

```cpp
// This function splits the note into parts - it is very important for the
// editor to work correctly and is called by the NoteModel class whenever a
// note is opened.

// loop over the notes
```

## Code style

`clang-format`, `qmlformat` and `.editorconfig` handle formatting. One script drives the first
two so that CMake, CI and a local run agree:

```sh
core/tooling/format.sh fix      # rewrite
core/tooling/format.sh check    # verify, as CI does
```

Markdown, JSON and YAML are formatted by prettier and linted by markdownlint:

```sh
npm run format:md
npm run lint:md
```

## Wording and translations

Every string Jot shows, core's included, is written in the code with `qsTr()` in QML or `tr()` in
C++, and kept in `translations/jot_en.ts`. To reword one without touching the code, fill in its
`<translation>` there, in Qt Linguist or by hand; an empty one shows the code's words. Another
language is another `translations/jot_<language>.ts` beside it, which the build finds by itself.

After changing strings in the code, run `make translations`. A test fails while the file and the
code disagree. Write a string with `%1` for what goes into it rather than joining pieces, so a
translation can put the words in its own order.

## Tests

Qt Test cases live in `tests/`, one executable per file, registered with ctest.

```sh
ctest --preset dev
```

New logic in `src/core/` needs a test. Anything asserting on wall-clock values must pin `TZ`, as
`tests/CMakeLists.txt` does.

Beyond formatting:

- Every visual value in QML reads from the `Theme` singleton, core's and shared with Callie, or
  from `AppTheme`, Jot's own, such as the editor's and vi's. Their values come from the theme files
  in `core/themes/`. Do not hard-code colors, spacing, radii, or durations. Callie's
  [DESIGN.md](https://github.com/greylocklabs/callie/blob/main/DESIGN.md) explains what each token is
  for until Jot has its own.
- To work on a theme, run `make gallery THEME=path/to/theme.toml`. It shows every token and
  component, and updates as you save the file. `make watch` reloads the app's QML on save, and
  `make screenshots` renders the app and the gallery in every built-in theme, as CI does.
- Keep text and layout arithmetic in C++ models. QML positions things, it does not compute them.
- Do not add Kirigami or any dependency that imports another desktop's visual language.

### jot:// links

A Devel build installs no desktop entry, so nothing hands it `jot://` links, and a browser that
knows no app for the scheme searches for the address instead. To try links before a release,
register the build by hand, then click a link or use the README's bookmarklet; a browser hands
over only links, so an address typed in its bar still searches.

```sh
cat > ~/.local/share/applications/jot-devel-url.desktop <<EOF
[Desktop Entry]
Type=Application
Name=Jot Devel
Exec=$PWD/build/dev/src/gui/jot-gui %u
MimeType=x-scheme-handler/jot;
NoDisplay=true
EOF
update-desktop-database ~/.local/share/applications
xdg-mime default jot-devel-url.desktop x-scheme-handler/jot
```

`xdg-open 'jot://capture?title=Hi'` tries it without a browser. Remove the file, and run
`xdg-mime default org.callieapp.Jot.desktop x-scheme-handler/jot`, to hand links back to an
installed Jot.
