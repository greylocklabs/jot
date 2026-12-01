# Settings files

Jot keeps its preferences in two INI files in `$XDG_CONFIG_HOME/jot/` (a development build uses
`jot-devel/`):

- `settings.ini` holds preferences that suit any computer, so it can be copied or synced to
  another one as it is.
- `local.ini` holds what belongs to this computer: folders, window sizes, the modes the window was
  left in, sync settings and shortcuts the desktop keeps.

Sign-ins stay in the system keyring, and a vault's own settings in its `.jot/vault.yaml` (see
[FORMAT.md](FORMAT.md)). Every key is optional; a missing or unreadable value means the default.
Jot rewrites these files as settings change, so edit them while it is closed.

## settings.ini

### [appearance]

| Key         | Values                                                                                        | Default                  |
| ----------- | --------------------------------------------------------------------------------------------- | ------------------------ |
| `theme`     | A built-in theme id, or the path of a `.toml` theme file, relative to this folder or absolute | empty, the default theme |
| `textScale` | Text size in percent: `90`, `100`, `110`, `125` or `150`                                      | `100`                    |

### [editor]

| Key              | Values                                                                                    | Default |
| ---------------- | ----------------------------------------------------------------------------------------- | ------- |
| `autosave`       | Write notes as they are typed (`true`), or only on Save                                   | `true`  |
| `spellcheck`     | Underline misspelled words                                                                | `true`  |
| `font`           | Font notes are written in: empty for the theme's, `serif` or `mono`                       | empty   |
| `indent`         | What Tab inserts: `tab`, `2` or `4` spaces                                                | `tab`   |
| `zoom`           | Note text zoom in percent, `50` to `300`                                                  | `100`   |
| `lineWidth`      | Characters a line holds before it wraps; `0` fills the window. A vault's `lineWidth` wins | `120`   |
| `lineNumbers`    | Line numbers beside a note while it is edited; data files always have them                | `false` |
| `typewriter`     | Keep the line being written in the middle of the window                                   | `false` |
| `smoothScroll`   | The note glides, rather than jumps, as it scrolls to follow the cursor                    | `true`  |
| `moveLeavesLink` | Text moved to another note leaves a link to it behind                                     | `true`  |

### [notes]

| Key                | Values                                                                                       | Default   |
| ------------------ | -------------------------------------------------------------------------------------------- | --------- |
| `sort`             | Note list order: `updated`, `created` or `title`; a leading `-`, as `-title`, turns it round | `updated` |
| `openTodayAtStart` | Open today's daily note when Jot starts                                                      | `false`   |

### [tasks]

| Key              | Values                                               | Default |
| ---------------- | ---------------------------------------------------- | ------- |
| `sort`           | To-do order: `due`, `created`, `title` or `priority` | `due`   |
| `sortDescending` | Reverse that order                                   | `false` |

### [keyboard]

| Key              | Values                                                               | Default |
| ---------------- | -------------------------------------------------------------------- | ------- |
| `viMode`         | Vi keys in the editor                                                | `false` |
| `viScrollMargin` | Lines kept above and below the cursor in vi mode, `0` to `99`        | `20`    |
| `leaderKey`      | The vi leader: `,`, `:` or a space                                   | `,`     |
| `leaderTimeout`  | Milliseconds to wait for the key after the leader; `0` waits forever | `5000`  |

### [reminders]

| Key    | Values                                                     | Default |
| ------ | ---------------------------------------------------------- | ------- |
| `on`   | Remind of to-dos as they come due                          | `true`  |
| `time` | When a to-do due on a day with no time reminds, as `HH:mm` | `09:00` |

### [trash]

| Key      | Values                                                                               | Default |
| -------- | ------------------------------------------------------------------------------------ | ------- |
| `days`   | Days a deleted note stays in Jot's trash before going to the desktop's; `0` keeps it | `0`     |
| `search` | Searching notes also finds those in the trash                                        | `true`  |

### [writing]

| Key         | Values                                                             | Default |
| ----------- | ------------------------------------------------------------------ | ------- |
| `dailyGoal` | Words to write each day, for a streak; `0` for no goal             | `0`     |
| `counts`    | The counts under a note: words, characters and those written today | `true`  |

### [app]

| Key           | Values                                                                     | Default |
| ------------- | -------------------------------------------------------------------------- | ------- |
| `keepRunning` | Closing the window leaves Jot running in the tray, so reminders still come | `true`  |

### [updates]

| Key     | Values                             | Default |
| ------- | ---------------------------------- | ------- |
| `check` | Look for newer releases once a day | `true`  |

### [developer]

| Key              | Values                                                           | Default |
| ---------------- | ---------------------------------------------------------------- | ------- |
| `mode`           | Show each note's file path in the vault under its title, to copy | `false` |
| `verboseLogging` | Write debug lines to the log                                     | `false` |

### [attachments]

How each kind of attached file shows in Styled and Read: `preview`, drawn or played in the note,
`card`, or `link`. Other files take only `card` or `link`.

| Key     | Values                    | Default   |
| ------- | ------------------------- | --------- |
| `image` | `preview`, `card`, `link` | `preview` |
| `audio` | `preview`, `card`, `link` | `preview` |
| `video` | `preview`, `card`, `link` | `preview` |
| `pdf`   | `preview`, `card`, `link` | `card`    |
| `other` | `card`, `link`            | `card`    |

### [keys]

Shortcuts changed in Keyboard shortcuts, one line for each action whose keys differ from Jot's
own, by its action id: `bold=Ctrl+J`, `syncNow=` for none, or `settings="Ctrl+,; F12"` for two,
in quotes since a `;` otherwise starts a comment.

## local.ini

### [vault]

| Key    | Values                              | Default               |
| ------ | ----------------------------------- | --------------------- |
| `path` | The folder of the vault opened last | empty, asked at start |

### [notes]

| Key                  | Values                                        | Default |
| -------------------- | --------------------------------------------- | ------- |
| `collapsedNotebooks` | Notebooks folded shut in the sidebar, by path | empty   |
| `collapsedTags`      | Tags folded shut in the sidebar               | empty   |

### [tasks]

| Key    | Values                                                                                  | Default |
| ------ | --------------------------------------------------------------------------------------- | ------- |
| `view` | To-do view shown: `today`, `upcoming`, `anytime`, `all`, `done`, `cancelled` or `inbox` | `today` |

### [editor]

| Key          | Values                                               | Default |
| ------------ | ---------------------------------------------------- | ------- |
| `sourceMode` | The editor was left in Source mode                   | `false` |
| `readMode`   | The editor was left in Read mode                     | `false` |
| `outline`    | The outline was shown                                | `false` |
| `focusMode`  | Everything but the paragraph being written was faded | `false` |

### [layout]

| Key             | Values                                                         | Default |
| --------------- | -------------------------------------------------------------- | ------- |
| `sidebarWidth`  | Sidebar width in pixels, `180` to `480`; `0` for the theme's   | `0`     |
| `noteListWidth` | Note list width in pixels, `220` to `640`; `0` for the theme's | `0`     |
| `columnsHidden` | The notebook and note list columns were put away               | `false` |

### [app]

| Key               | Values                                                                                        | Default           |
| ----------------- | --------------------------------------------------------------------------------------------- | ----------------- |
| `quickCaptureKey` | A desktop-wide key opens quick add                                                            | `false`           |
| `globalShortcuts` | Commands given a desktop-wide key, by action id, and `showWindow`; the desktop keeps the keys | empty             |
| `lastSeenVersion` | The version last run, for What's new                                                          | empty             |
| `computerId`      | A name for this computer's own files in a synced vault, made on first use                     | made on first use |

### [reminders]

| Key         | Values                              | Default |
| ----------- | ----------------------------------- | ------- |
| `lastCheck` | When reminders were last looked for | empty   |

### [sync], [sidebar] and [searches]

Each vault has its own keys, under a 16-character id made from its folder's path:

- `sync/<id>/vault` is the vault's folder, and `sync/<id>/remote` where it syncs to, as
  `kind:where`, such as `folder:/mnt/nas/Notes`.
- `sidebar/<id>/folded` lists the sidebar sections folded shut.
- `searches/<id>` lists the last eight advanced searches, newest first.

## Example

```ini
; settings.ini
[appearance]
theme=callie
textScale=110

[editor]
font=serif
lineWidth=100

[keyboard]
viMode=true
leaderKey=" "

[keys]
bold=Ctrl+J
settings="Ctrl+,; F12"
```
