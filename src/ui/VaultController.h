#pragma once

#include "BacklinksModel.h"
#include "NoteListModel.h"
#include "NotebookModel.h"
#include "SwitcherModel.h"
#include "SyncController.h"
#include "TagModel.h"
#include "TaskModel.h"
#include "TrashModel.h"

#include "jot/JoplinImport.h"
#include "jot/Layout.h"
#include "jot/NoteTrail.h"
#include "jot/NoteTypes.h"
#include "jot/TodoistImport.h"
#include "jot/Vault.h"
#include "jot/VaultIndex.h"
#include "jot/VaultWatcher.h"

#include <QFile>
#include <QFileSystemWatcher>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include "jot/TaskLine.h"
#include "jot/WritingStats.h"

#include <QDate>

#include <functional>
#include <memory>
#include <optional>

namespace jot {

class Settings;

/// The `Vault` singleton QML reads: the open vault, its index kept level with the files
/// by a watcher, and the models the sidebar, note list and switcher show.
class VaultController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Vault)
    QML_SINGLETON

    Q_PROPERTY(bool isOpen READ isOpen NOTIFY openChanged)
    /// The sidebar's sections folded shut in this vault on this computer: "notebooks", "tags".
    Q_PROPERTY(QStringList foldedSidebar READ foldedSidebar WRITE setFoldedSidebar NOTIFY
                   foldedSidebarChanged)
    /// The searches last run in this vault on this computer, newest first.
    Q_PROPERTY(QStringList recentSearches READ recentSearches NOTIFY recentSearchesChanged)
    /// How many characters a note's line holds: the vault's `lineWidth`, else the app's
    /// setting; 0 fills the window.
    Q_PROPERTY(int lineWidth READ lineWidth NOTIFY lineWidthChanged)
    Q_PROPERTY(QString root READ root NOTIFY openChanged)
    /// The same folder, for a folder dialog to start in.
    Q_PROPERTY(QUrl rootUrl READ rootUrl NOTIFY openChanged)
    /// The kinds of data file New can make, as `{kind, label}`.
    Q_PROPERTY(QVariantList dataKinds READ dataKinds CONSTANT)
    /// The vault's folder name, for the title bar.
    Q_PROPERTY(QString name READ name NOTIFY openChanged)
    Q_PROPERTY(bool writable READ writable NOTIFY openChanged)
    /// Why the vault last asked for could not be opened, or empty.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int noteCount READ noteCount NOTIFY notesChanged)
    Q_PROPERTY(QStringList tags READ tags NOTIFY notesChanged)
    /// Each notebook's emoji, by its path, for those that have one.
    Q_PROPERTY(QVariantMap notebookEmoji READ notebookEmoji NOTIFY notesChanged)
    /// The attachments no note links to, as `{path, note, size}`: the file, the note whose
    /// folder holds it, and its size in bytes. Looked for a moment after the notes change.
    Q_PROPERTY(
        QVariantList unlinkedAttachments READ unlinkedAttachments NOTIFY unlinkedAttachmentsChanged)
    /// The emoji before Tasks and Trash in the sidebar, by view, each empty for none.
    Q_PROPERTY(QVariantMap viewEmoji READ viewEmoji NOTIFY notesChanged)
    /// The favorite notes, in their order.
    Q_PROPERTY(QStringList favorites READ favorites NOTIFY notesChanged)
    Q_PROPERTY(jot::NotebookModel *notebooks READ notebooks CONSTANT)
    /// The tags, nested ones as a tree that folds.
    Q_PROPERTY(jot::TagModel *tagTree READ tagTree CONSTANT)
    Q_PROPERTY(jot::NoteListModel *notes READ notes CONSTANT)
    Q_PROPERTY(jot::SwitcherModel *switcher READ switcher CONSTANT)
    /// The notes offered while typing a link's target.
    Q_PROPERTY(jot::SwitcherModel *linkSuggestions READ linkSuggestions CONSTANT)
    /// What is left to do across the vault.
    Q_PROPERTY(jot::TaskModel *tasks READ tasks CONSTANT)
    /// Where the vault syncs to, and how that stands.
    Q_PROPERTY(jot::SyncController *sync READ sync CONSTANT)
    /// The middle column shows tasks rather than notes.
    Q_PROPERTY(bool showingTasks READ showingTasks WRITE setShowingTasks NOTIFY showingTasksChanged)
    /// What the trash holds from the vault, read again each time Trash is shown.
    Q_PROPERTY(jot::TrashModel *trash READ trash CONSTANT)
    /// The notes in the trash that the note list's search finds, when settings say to look there.
    Q_PROPERTY(jot::TrashModel *trashHits READ trashHits CONSTANT)
    /// The note in the trash Trash shows, by where it is there; empty for none.
    Q_PROPERTY(
        QString chosenTrashed READ chosenTrashed WRITE setChosenTrashed NOTIFY chosenTrashedChanged)
    /// The middle column shows the trash rather than notes or tasks.
    Q_PROPERTY(bool showingTrash READ showingTrash WRITE setShowingTrash NOTIFY showingTrashChanged)
    /// The tag whose notes and to-dos are shown together, or empty while another view is.
    Q_PROPERTY(QString shownTag READ shownTag WRITE setShownTag NOTIFY shownTagChanged)
    /// The shown tag's notes, and its open to-dos.
    Q_PROPERTY(jot::NoteListModel *tagNotes READ tagNotes CONSTANT)
    Q_PROPERTY(jot::TaskModel *tagTasks READ tagTasks CONSTANT)
    /// The to-dos the note list's search finds, within its notebook or tag.
    Q_PROPERTY(jot::TaskModel *searchTasks READ searchTasks CONSTANT)
    /// What links to, or names, the note shown.
    Q_PROPERTY(jot::BacklinksModel *backlinks READ backlinks CONSTANT)
    /// The note shown, by vault path, and what it says.
    Q_PROPERTY(QString current READ current WRITE setCurrent NOTIFY currentChanged)
    /// The word target of the shown note's notebook, or of the nearest notebook around it with
    /// one: `{path, name, words, deadline, others}`, its deadline as YYYY-MM-DD or empty, and
    /// `others` the words of every other note in it and its notebooks. Empty for none.
    Q_PROPERTY(QVariantMap currentTarget READ currentTarget NOTIFY currentTargetChanged)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentTitleChanged)
    Q_PROPERTY(QString currentText READ currentText NOTIFY currentChanged)
    /// The open file's kind: "markdown" for a note, else its data format: "json", "csv", "tsv"
    /// or "yaml".
    Q_PROPERTY(QString currentKind READ currentKind NOTIFY currentChanged)
    Q_PROPERTY(QVariantList currentConflicts READ currentConflicts NOTIFY currentConflictsChanged)
    /// Whether the last change outside the editor can be undone or redone: a to-do ticked from
    /// the task view, or a note moved to the trash or brought back.
    /// Ticks typed in the editor are the editor's own to undo.
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    /// The title of the note undoing, or redoing, would move to the trash; empty when it would
    /// not, so asking first is needed only then.
    Q_PROPERTY(QString undoTrashes READ undoTrashes NOTIFY historyChanged)
    Q_PROPERTY(QString redoTrashes READ redoTrashes NOTIFY historyChanged)
    /// Whether there is a note opened before or after this one to go back or forward to.
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY trailChanged)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY trailChanged)
    /// Where the editor has its cursor, which going back to the note later returns to.
    Q_PROPERTY(int cursorPosition MEMBER m_cursorPosition NOTIFY cursorPositionChanged)
    /// Where the cursor goes in the note just opened: where it was, for one gone back or
    /// forward to, and its start otherwise.
    Q_PROPERTY(int openingCursor READ openingCursor NOTIFY currentChanged)
    /// How each type looks, `{name, icon, color}`, by its name and id in lower case, so a note's
    /// `type:` finds it as written in any case.
    Q_PROPERTY(QVariantMap typeLooks READ typeLooks NOTIFY typesChanged)
    /// The vault's types, by name, each `{id, name, icon, color, problems}`, problems being how
    /// many things are wrong in its file.
    Q_PROPERTY(QVariantList noteTypes READ noteTypeList NOTIFY typesChanged)
    /// Edits not yet written to the note's file.
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY unsavedChanged)
    /// The notes open in tabs, the note shown among them at `tabIndex`. Opening a note puts
    /// it in the tab shown, unless it is open in another already.
    Q_PROPERTY(QStringList tabs READ tabs NOTIFY tabsChanged)
    /// Words written today in this vault, on every computer, and the days in a row the daily
    /// goal was met, or any written without one.
    Q_PROPERTY(int wordsToday READ wordsToday NOTIFY statsChanged)
    Q_PROPERTY(int streak READ streak NOTIFY statsChanged)
    Q_PROPERTY(int tabIndex READ tabIndex NOTIFY tabsChanged)
    /// What went wrong with the note shown, such as a save that failed and is being
    /// retried; empty when all is well.
    Q_PROPERTY(QString problem READ problem WRITE setProblem NOTIFY problemChanged)
    /// The notes and notebooks kept out of view, by vault path.
    Q_PROPERTY(QStringList hiddenPaths READ hiddenPaths NOTIFY notesChanged)
    /// A Joplin import, or a look at what one would do, is under way in the background.
    Q_PROPERTY(bool importingJoplin READ importingJoplin NOTIFY joplinImportChanged)
    /// The sort of the notebook shown, when it has one of its own; empty when it uses the
    /// default.
    Q_PROPERTY(QString notebookSort READ notebookSort NOTIFY noteSortChanged)
    /// Of the notes the import under way writes, how many are written so far.
    Q_PROPERTY(int joplinImportDone READ joplinImportDone NOTIFY joplinImportChanged)
    Q_PROPERTY(int joplinImportTotal READ joplinImportTotal NOTIFY joplinImportChanged)
    /// A Todoist import, or a look at what one would do, is under way in the background.
    Q_PROPERTY(bool importingTodoist READ importingTodoist NOTIFY todoistImportChanged)

public:
    explicit VaultController(Settings &settings, QObject *parent = nullptr);
    ~VaultController() override;

    /// The process-wide instance, which QML also receives. main() makes it first.
    static VaultController *instance();
    static void setInstance(VaultController *controller);
    static VaultController *create(QQmlEngine *, QJSEngine *);

    /// Opens the folder at `path`, making it a vault if it is not one, and remembers it.
    Q_INVOKABLE bool openPath(const QString &path);
    /// As openPath(), for a folder from a folder dialog.
    Q_INVOKABLE bool openFolder(const QUrl &folder);
    /// Opens the vault used last, if there is one.
    bool openLast();
    /// The text of the note shown, as the user typed it; written out shortly after typing
    /// stops, or at once on saveNow().
    Q_INVOKABLE void edit(const QString &text);
    /// Writes any edits waiting, as before switching notes or quitting.
    Q_INVOKABLE void saveNow();
    /// Drops the edits not yet written, going back to the note's file.
    Q_INVOKABLE void discardChanges();
    /// Whether the note shown can be left now. Not when saving is manual and it has edits
    /// not yet written: then it asks with leavingUnsaved(), and once answered runs `retry`,
    /// unless the answer is to stay.
    bool readyToLeave(std::function<void()> retry);
    /// How leavingUnsaved() was answered: "save", "discard" or "stay".
    Q_INVOKABLE void answerLeaving(const QString &answer);
    /// Quits Jot, asking first about edits not yet written.
    Q_INVOKABLE void quit();
    /// Opens the note at `path` in a tab of its own after the one shown, or shows its tab if
    /// it has one.
    Q_INVOKABLE void openInNewTab(const QString &path);
    /// Shows the note in the tab at `index`; a tab whose note is gone closes instead.
    Q_INVOKABLE void selectTab(int index);
    /// Closes the tab at `index`. Closing the one shown shows the one after it, or before.
    Q_INVOKABLE void closeTab(int index);
    /// Closes every tab but the one at `index`, showing it.
    Q_INVOKABLE void closeOtherTabs(int index);
    /// Closes the tabs after the one at `index`; it shows when the one shown was among them.
    Q_INVOKABLE void closeTabsAfter(int index);
    /// Shows the tab `by` places along, round from the last to the first.
    Q_INVOKABLE void stepTab(int by);
    /// Whether leaving the note shown asks first.
    Q_INVOKABLE bool asksBeforeLeaving() const;
    /// Makes a note in the notebook shown and shows it. Gives its path.
    Q_INVOKABLE QString newNote(const QString &title = {});
    /// Makes a data file of `kind` ("json", "csv", "tsv" or "yaml") in the notebook shown, with
    /// one example record, or with "schema" a schema for such records, and shows it. Gives its
    /// path.
    Q_INVOKABLE QString newFile(const QString &kind);
    /// Whether the file at `path` is a data file that a schema can be made for: not a schema
    /// itself.
    Q_INVOKABLE static bool takesSchema(const QString &path);
    /// Writes `<name>.schema.json` beside the data file at `path`, from the columns it has and
    /// their values, and shows it. Gives its path, or nothing, saying why, when it cannot.
    Q_INVOKABLE QString newSchemaFor(const QString &path);
    /// The templates, as `{path, title, slash}`: the notes in the vault's templates notebook, and
    /// the slash command each one's front matter `slash:` key names it by, or empty.
    Q_INVOKABLE QVariantList templates() const;
    /// The template at `path` filled in for the note shown, without its front matter, to put in
    /// the note, as a slash command does.
    Q_INVOKABLE QString templateBody(const QString &path) const;
    /// A link to today's daily note from the note shown, whether or not it is made yet.
    Q_INVOKABLE QString dailyNoteLink() const;
    /// The value of `key` in the vault's `.jot/vault.yaml`, such as `language`.
    Q_INVOKABLE QString vaultSetting(const QString &key) const
    {
        return m_vault ? m_vault->setting(key) : QString();
    }
    /// Sets `key` in the vault's `.jot/vault.yaml` to `value`, a string, list, bool or number, or
    /// takes it out when `value` is empty or null. Whether it could be written.
    Q_INVOKABLE bool setVaultSetting(const QString &key, const QVariant &value);
    [[nodiscard]] int lineWidth() const;
    /// The vault's own ignore patterns, as `ignore:` in `.jot/vault.yaml` lists them.
    Q_INVOKABLE QStringList ignorePatterns() const;
    /// Whether the vault leaves out what its `.gitignore` files ignore.
    Q_INVOKABLE bool respectsGitignore() const;
    /// Sets what the vault ignores, `patterns` read as a `.gitignore` is, and reads the vault
    /// again. Whether the settings could be written.
    Q_INVOKABLE bool setIgnore(const QStringList &patterns, bool gitignore);
    /// Adds the notebook at `path` to the vault's ignore patterns.
    Q_INVOKABLE bool ignoreNotebook(const QString &path);
    /// Adds the note at `path` to the vault's ignore patterns, so Jot no longer reads it.
    Q_INVOKABLE bool ignoreNote(const QString &path);
    /// The notebook templates are kept in.
    Q_INVOKABLE QString templatesFolder() const;
    /// Makes a note in the notebook shown from the template at `path`, its variables filled
    /// in, and shows it. Gives its path.
    Q_INVOKABLE QString newNoteFromTemplate(const QString &path);
    /// The file types a note exports as, `{id, label, extension}`.
    Q_INVOKABLE static QVariantList exportFormats();
    /// The desktop's Documents folder, where exports go to begin with. Asked of Jot rather than
    /// QML's QtCore, which not every desktop installs.
    Q_INVOKABLE static QUrl documentsFolder()
    {
        return QUrl::fromLocalFile(
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    }
    /// Whether Pandoc, which export runs, is installed.
    Q_INVOKABLE bool pandocFound() const;
    /// Whether a program Pandoc makes PDFs with is installed: LaTeX, Typst or WeasyPrint.
    Q_INVOKABLE bool pdfEngineFound() const { return !pdfEnginesFound().isEmpty(); }
    /// Which distribution packages make PDFs, for when they are missing.
    Q_INVOKABLE static QString pdfPackagesHint();
    /// Writes the note at `path` to `to` as `format` with Pandoc, in the background, in
    /// `preset`'s look: "standard" or "manuscript". exported() says how it went.
    Q_INVOKABLE void exportNote(const QString &path, const QString &format, const QString &preset,
                                const QUrl &to);
    /// For tests: the Pandoc to run.
    void setPandoc(const QString &program) { m_pandoc = program; }
    /// For tests: the PDF engines, of jot::pdfEngines(), taken as installed.
    void setPdfEngines(const QStringList &engines) { m_pdfEngines = engines; }
    /// Shows today's daily note, making it from the daily template, or empty, the first time.
    Q_INVOKABLE QString openDailyNote();
    /// Whether the note at `path` is a daily note, `<daily folder>/YYYY-MM-DD.md`.
    Q_INVOKABLE bool isDailyNote(const QString &path) const;
    /// The note `note` names, a path from the vault's root or a title, alias or name as a link
    /// would, or empty when none fits.
    Q_INVOKABLE QString notePathFor(const QString &note) const;
    /// Opens the vault at `path`, as a jot:// link asks, only when it is one already: a folder
    /// that holds `.jot/vault.yaml`. False, saying why, when it is not or could not be opened.
    bool openLinkedVault(const QString &path);
    /// Opens the daily note before the one shown, or after it with `step` 1, skipping days with
    /// none; false when the note shown is no daily note or there is none that way.
    Q_INVOKABLE bool openNextDailyNote(int step);
    /// The days `typed` names, as quick add reads them, for completing a link to their daily
    /// notes, made or not: `{text, detail, path}` each, Today and Tomorrow when nothing is typed.
    Q_INVOKABLE QVariantList daySuggestions(const QString &typed) const;
    /// For tests: the day openDailyNote() takes as today.
    void setToday(QDate today) { m_today = today; }
    /// Gives the note shown a new title, renaming its file and the links to it. A note still
    /// empty, named with a data file's extension ("people.csv"), becomes that kind of file.
    Q_INVOKABLE bool renameCurrent(const QString &title);
    /// Moves the note shown, and its attachments, to the trash.
    Q_INVOKABLE bool trashCurrent();
    /// Moves the note at `path`, and its attachments unless `keepAttachments`, to the trash.
    Q_INVOKABLE bool trashNote(const QString &path, bool keepAttachments);
    /// The other notes that link into the attachments of the note at `path`, which trashing
    /// them with it would break.
    Q_INVOKABLE QStringList notesUsingAttachments(const QString &path) const;
    /// Moves the notebook at `path`, and everything in it, to the trash.
    Q_INVOKABLE bool trashNotebook(const QString &path);
    /// Brings the note at `location` in the trash back where it was, or beside a note that has
    /// its place now, and shows it. Gives its vault path, or empty when it could not.
    Q_INVOKABLE QString restoreTrashed(const QString &location);
    /// What the note at `location` in the trash says, to read before bringing it back.
    Q_INVOKABLE QString trashedText(const QString &location) const;
    /// For an attachment in the trash at `location`, `{size, picture}`: its size as words, and
    /// a URL to show it by when it is a picture. Empty for a note.
    Q_INVOKABLE QVariantMap trashedAttachment(const QString &location) const;
    /// The title of the note at `location` in the trash.
    Q_INVOKABLE QString trashedTitle(const QString &location) const;
    /// Deletes the note at `location` in the trash, and its attachments, for good.
    Q_INVOKABLE bool deleteTrashed(const QString &location);
    /// Deletes everything in the trash for good.
    Q_INVOKABLE bool emptyTrash();
    /// Shows Trash with the note at `location` in it chosen.
    Q_INVOKABLE void showTrashed(const QString &location);
    /// How many notes the notebook at `path` holds, inside notebooks within it too.
    Q_INVOKABLE int notesInNotebook(const QString &path) const;
    /// A Markdown link to the note at `path`, by its title and its path from the vault's root,
    /// for pasting into any note: `[Soren](/Ashfall/Soren.md)`.
    Q_INVOKABLE QString linkTo(const QString &path) const;
    /// The target a link in the note shown writes for `path`: its path from the note's folder.
    Q_INVOKABLE QString linkTargetTo(const QString &path) const;
    /// Opens the folder holding the note at `path`, or the notebook at `path`, in Files.
    Q_INVOKABLE void showInFiles(const QString &path) const;
    /// Opens the file at `path`, absolute and in the vault, in the desktop's own app for its type.
    Q_INVOKABLE bool openWithDesktop(const QString &path) const;
    /// What an attachment's card says of the file at `path`, absolute: `{name, type, size}`, its
    /// file name, its type in words and its size in words.
    [[nodiscard]] static QVariantMap attachmentCard(const QString &path);
    /// Every notebook's path, folded or not, in the order the sidebar lists them.
    Q_INVOKABLE QStringList notebookPaths() const;
    /// The title of the note at `path`, as the note list shows it.
    Q_INVOKABLE QString titleOf(const QString &path) const;
    /// The notebook the note at `path` is in; empty for the top of the vault.
    Q_INVOKABLE QString notebookOf(const QString &path) const { return Vault::notebookOf(path); }
    /// Makes the note at `path` a favorite, last in Favorites, or not. Undoable.
    Q_INVOKABLE bool setFavorite(const QString &path, bool favorite);
    /// The headings folded away in the note at `path`, as headingKeys() names them.
    Q_INVOKABLE QStringList foldsOf(const QString &path) const;
    /// Keeps which of the note's headings are folded, for the next time it opens; says whether
    /// they were kept.
    Q_INVOKABLE bool setFolds(const QString &path, const QStringList &headings);
    Q_INVOKABLE bool isFavorite(const QString &path) const { return m_favorites.contains(path); }
    /// Moves the favorite at `path` to `at` in Favorites' order, as dragging it does.
    Q_INVOKABLE bool moveFavorite(const QString &path, int at);
    /// The favorite notes, in their order.
    [[nodiscard]] QStringList favorites() const { return m_favorites; }
    /// Keeps the note or notebook at `path` out of the lists, quick open, search, Tasks and
    /// tags, or shows it again; links to it still work. Undoable.
    Q_INVOKABLE bool setHidden(const QString &path, bool hidden);
    /// The notes and notebooks kept out of view, by vault path.
    [[nodiscard]] QStringList hiddenPaths() const { return m_hidden; }
    /// Shows `emoji` before the notebook's name, or no emoji when it is empty.
    Q_INVOKABLE bool setNotebookEmoji(const QString &path, const QString &emoji);
    /// Shows `emoji` before `view`, "tasks" or "trash", or none when it is empty.
    Q_INVOKABLE bool setViewEmoji(const QString &view, const QString &emoji);
    /// The notebook's word target, `{words, deadline}`, 0 words for none.
    Q_INVOKABLE QVariantMap notebookTarget(const QString &path) const;
    /// Sets the notebook's word target and the day, YYYY-MM-DD, to reach it by, or none when
    /// `deadline` is empty; 0 words takes the target away.
    Q_INVOKABLE bool setNotebookTarget(const QString &path, int words, const QString &deadline);
    /// How the shown note's notebook stands against its target, with `noteWords` for the note
    /// as it is now: "Novel: 41,200 of 90,000, 1,630 a day to make Jan 30", today counting as
    /// a day. Empty when there is no target.
    Q_INVOKABLE QString targetProgress(int noteWords) const;
    /// Makes a notebook in `parent`, or at the top for none, and gives its path.
    Q_INVOKABLE QString newNotebook(const QString &parent = {});
    /// Renames the notebook at `path`, rewriting links to the notes in it.
    Q_INVOKABLE bool renameNotebook(const QString &path, const QString &name);
    /// Moves the notebook at `path` into `parent`, or to the top for none, rewriting links.
    /// Moving it where it is, or into itself, does nothing and says false.
    Q_INVOKABLE bool moveNotebook(const QString &path, const QString &parent);
    /// Moves the note at `path`, and its attachments, into `notebook`, rewriting links.
    Q_INVOKABLE bool moveNoteTo(const QString &path, const QString &notebook);
    /// Moves the notes and notebooks at `paths` into `notebook` (the vault's top when empty), as
    /// one step to undo; a note inside a notebook moved with it goes with it. Gives how many moved.
    Q_INVOKABLE int moveAll(const QStringList &paths, const QString &notebook);
    /// Moves the notes and notebooks at `paths` to the trash, as one step to undo, keeping
    /// attachments other notes link into. Gives how many went.
    Q_INVOKABLE int trashAll(const QStringList &paths);
    /// Hides the notes and notebooks at `paths`, or shows them, as one step to undo.
    Q_INVOKABLE int setHiddenAll(const QStringList &paths, bool hidden);
    /// Makes the notes at `paths` favorites, or not, as one step to undo; notebooks are skipped.
    Q_INVOKABLE int setFavoriteAll(const QStringList &paths, bool favorite);
    /// Adds `tag` to the front matter `tags:` of the notes at `paths`, or takes it away, as one
    /// step to undo; notebooks are skipped. Gives how many changed.
    Q_INVOKABLE int tagAll(const QStringList &paths, const QString &tag, bool add);
    /// The tags any of the notes at `paths` has in its front matter, which tagAll() can take
    /// away, without their `#`, sorted.
    Q_INVOKABLE QStringList removableTags(const QStringList &paths) const;
    /// Follows a link written in the note shown: opens a note, makes the note a link to a
    /// `.md` file names when there is none yet, or opens anything else with the desktop.
    Q_INVOKABLE bool follow(const QString &target);
    /// The notes a link in the note shown could mean when its name fits more than one equally
    /// well, as VaultIndex::ambiguousTargets() finds them.
    Q_INVOKABLE QStringList ambiguousTargets(const QString &target) const;
    /// What to write in place of `target`, a link in the note shown, so it names `path`, in the
    /// style it was written in.
    Q_INVOKABLE QString linkTargetFor(const QString &target, const QString &path) const;
    /// Keeps the clipboard's image as an attachment of the note shown and gives the Markdown
    /// that shows it, or nothing when the clipboard holds no image.
    Q_INVOKABLE QString pasteImage();
    /// What pasting puts in, as `{text}`, when it is more than the clipboard's plain text: a web
    /// address over `selected` words makes them a link to it, and a web page's or a document's
    /// HTML is written as Markdown. Empty when the plain text is what goes in.
    Q_INVOKABLE QVariantMap pasteText(const QString &selected) const;
    /// Adds `text`, cut from the note being edited, to the end of the note at `target`, or of a
    /// new note titled `title` beside it when `target` is empty, with its links rewritten to work
    /// from there. Gives `{path, link}`: the note it went to, and a link to it from this one; empty
    /// when it could not be added.
    Q_INVOKABLE QVariantMap moveTextTo(const QString &text, const QString &target,
                                       const QString &title);
    /// Copies files dropped on the note into its attachments and gives the Markdown that
    /// shows images and links the rest, a line each.
    Q_INVOKABLE QString attachFiles(const QList<QUrl> &files)
    {
        return attachFilesTo(m_current, files);
    }
    /// As attachFiles(), for the note at `note`, shown or not.
    QString attachFilesTo(const QString &note, const QList<QUrl> &files);
    /// Attaches `file` to the note at `note`, one not shown, and embeds it at the note's end.
    Q_INVOKABLE bool attachToNoteEnd(const QString &note, const QUrl &file);
    /// Where to put `markdown` so it sits on lines of its own at `position` in `text`:
    /// `{position, text, cursor}`, the text padded with the line breaks it needs and the
    /// cursor just after it.
    Q_INVOKABLE QVariantMap placeBlock(const QString &text, int position,
                                       const QString &markdown) const;
    /// How quick add reads `typed`: `{title, due, when, repeat, priority, line}`, where `when` says
    /// the day and time for people, and `line` is the checkbox it would add.
    Q_INVOKABLE QVariantMap readQuickTask(const QString &typed) const;
    /// The day `words` name and nothing else, as a local midnight, or an invalid date when they
    /// say more or none, as the date picker's field reads them. A QDateTime, as QML would take a
    /// QDate as a midnight in UTC.
    Q_INVOKABLE QDateTime dayNamed(const QString &words) const;
    /// A checkbox's words, `text`, with the day and repeat they say written as markers, as
    /// quick add does; empty when they say neither.
    Q_INVOKABLE QString scheduledFromWords(const QString &text) const;
    /// Where the words of the checkbox on the line at `position` in `text` are, as `{start,
    /// end, words}`; empty when that line is no checkbox.
    Q_INVOKABLE QVariantMap taskWordsAt(const QString &text, int position) const;
    /// A checkbox's words, `text`, due and repeating as `when` says, such as "friday 3pm every
    /// week", or with neither when `when` is empty; empty when `when` says neither.
    Q_INVOKABLE QString scheduledAs(const QString &text, const QString &when) const;
    /// The day and repeat a checkbox's words, `text`, are marked with, as words quick add reads
    /// back, such as "2026-11-07 15:00 every week"; empty when it has neither.
    Q_INVOKABLE QString scheduleWords(const QString &text) const;
    /// How to tick done today the checkbox on the line holding `position` in the editor's
    /// `text`: `{start, end, text}`, the line's stretch and what replaces it, with the next one
    /// above it when it repeats.
    Q_INVOKABLE QVariantMap tickedLineAt(const QString &text, int position) const;
    /// The edit that opens the to-do on the line holding `position` in `text` again, without
    /// its done or cancelled day: {start, end, text}, or empty when it is no to-do.
    Q_INVOKABLE QVariantMap openedLineAt(const QString &text, int position) const;
    /// The edit a click on the box of the to-do on the line holding `position` in `text` makes,
    /// as cycleTask() says: {start, end, text}, or empty when it is no to-do.
    Q_INVOKABLE QVariantMap cycledLineAt(const QString &text, int position) const;
    /// The edit that cancels the to-do on the line at `position` in `text`, or opens it again
    /// when it is cancelled, as `{start, end, text}`; empty when that line is no to-do.
    Q_INVOKABLE QVariantMap cancelledLineAt(const QString &text, int position) const;
    /// Adds the to-do `typed` says to the inbox note, making the note if need be.
    Q_INVOKABLE bool addQuickTask(const QString &typed);
    /// Where the editor's cursor at `cursor` in `shown`, the text it has, belongs in the note
    /// shown now that it has changed, such as by an outside edit merged in.
    Q_INVOKABLE int movedCursor(const QString &shown, int cursor) const;
    /// The file an image link in the note shown reaches, or empty for none.
    Q_INVOKABLE QString attachmentPath(const QString &target) const
    {
        return attachmentPathFrom(m_current, target);
    }
    /// As attachmentPath(), for a link in the note at `from` rather than the one shown.
    [[nodiscard]] QString attachmentPathFrom(const QString &from, const QString &target) const;
    /// What a link in the note shown leads to, for a preview: `{path, title, text}`, where
    /// `text` is the start of the note without its front matter. Empty when it leads to no note.
    Q_INVOKABLE QVariantMap preview(const QString &target) const;
    /// Moves the to-do on `line` of the note at `path` on, as a click on its box does: open to
    /// done, done to cancelled, cancelled to open. Found as setTaskDone() finds it.
    Q_INVOKABLE bool cycleTask(const QString &path, int line, const QString &task = {});
    /// Cancels the to-do on `line` of the note at `path`, or opens it again when it is
    /// cancelled, found as setTaskDone() finds it.
    Q_INVOKABLE bool setTaskCancelled(const QString &path, int line, const QString &task = {});
    /// Ticks or unticks the task on `line` of the note at `path`, in its file or, for the
    /// note shown, in the editor's text.
    Q_INVOKABLE bool setTaskDone(const QString &path, int line, bool done,
                                 const QString &text = {});
    /// Puts `now` in place of the words of the checkbox on `line` of the note at `path`, which
    /// say `text`, as the day popup does for a to-do in Tasks.
    Q_INVOKABLE bool setTaskText(const QString &path, int line, const QString &text,
                                 const QString &now);
    /// Gives the to-do on `line` of the note at `path`, which says `text`, `priority`, 1 to 4,
    /// or none for 0. Undoable.
    Q_INVOKABLE bool setTaskPriority(const QString &path, int line, const QString &text,
                                     int priority);
    /// Takes the line of the to-do on `line` of the note at `path`, which says `text`, out of
    /// the note. Undoable.
    Q_INVOKABLE bool deleteTask(const QString &path, int line, const QString &text);
    /// Takes back the last change, or does again the last one taken back. Refused, and
    /// forgotten, when the note has changed or gone since.
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    /// Whether undo, or redo, would rename the note shown, as Ctrl+Z in its title does.
    Q_INVOKABLE bool undoRenames() const;
    Q_INVOKABLE bool redoRenames() const;
    [[nodiscard]] bool canRedo() const { return !m_redo.isEmpty(); }
    [[nodiscard]] QString undoTrashes() const;
    [[nodiscard]] QString redoTrashes() const;
    /// Shows the note opened before this one, or after it once gone back, as a browser does.
    Q_INVOKABLE bool goBack();
    Q_INVOKABLE bool goForward();
    /// Jumps `steps` notes back, when negative, or forward, as picked from trailBehind() or
    /// trailAhead().
    Q_INVOKABLE bool goBy(int steps);
    /// The notes back or forward lists, nearest first, as {path, title}: the one at index i
    /// is goBy(-(i + 1)) or goBy(i + 1) away. A browser's menu shows the nearest few, as these do.
    Q_INVOKABLE QVariantList trailBehind() const;
    Q_INVOKABLE QVariantList trailAhead() const;
    [[nodiscard]] bool canGoBack() const { return m_trail.canGoBack(); }
    [[nodiscard]] bool canGoForward() const { return m_trail.canGoForward(); }
    [[nodiscard]] int openingCursor() const { return m_openingCursor; }
    /// Shows the note at `path` with the cursor on `line`.
    Q_INVOKABLE void openAt(const QString &path, int line);
    /// The database of the Joplin app on this computer, or an empty URL when there is none.
    Q_INVOKABLE QUrl joplinProfile() const;
    /// Imports the Joplin export or database at `file` into the notebook `folder`, or with
    /// `dryRun` says what it would do. The map has `ok` and `error`, `source` naming where it
    /// came from, the counts `created`, `updated`, `unchanged`, `notebooks`, `attachments` and
    /// `versions`, and the lists `keptEdits` (notes left as edited in Jot), `notBroughtBack` and
    /// `skipped`.
    QVariantMap importJoplin(const QUrl &file, const QString &folder, bool dryRun);
    /// importJoplin() in the background, ending with joplinImportFinished(). Nothing while
    /// another is under way.
    Q_INVOKABLE void startJoplinImport(const QUrl &file, const QString &folder, bool dryRun);
    /// Sorts the notes as `sort` says: the notebook shown keeps it as its own, and All notes and
    /// tags make it the default. Empty puts the notebook shown back on the default.
    Q_INVOKABLE void chooseSort(const QString &sort);
    [[nodiscard]] QString notebookSort() const;
    [[nodiscard]] bool importingJoplin() const { return m_joplinThread != nullptr; }
    [[nodiscard]] int joplinImportDone() const { return m_joplinDone; }
    [[nodiscard]] int joplinImportTotal() const { return m_joplinTotal; }
    /// Imports the Todoist account `token` belongs to in the background, or with `dryRun` says
    /// what it would do, ending with todoistImportFinished(). An empty `token` is the one kept in
    /// the keyring; one given is kept there once Todoist takes it. The map has `ok` and `error`,
    /// `needsToken` when there is no token or Todoist refused it, the counts `created`,
    /// `updated`, `unchanged`, `notebooks`, `tasks` and `inboxTasks`, `inboxPath`, the lists
    /// `keptEdits`, `notBroughtBack` and `skipped`, and `tokenKept`, false when the keyring could
    /// not keep a token given. Nothing while another is under way.
    Q_INVOKABLE void startTodoistImport(const QString &token, bool dryRun);
    /// Removes the Todoist token from the keyring.
    Q_INVOKABLE bool forgetTodoistToken();
    [[nodiscard]] bool importingTodoist() const { return m_todoistThread != nullptr; }
    /// What to offer for front matter being typed, as MarkdownStyler::frontMatterAt() gives
    /// it: for a key, the keys Jot reads and then those other notes use; for a value, the
    /// vault's tags, types, a switch's on and off, or today for `created`. Each is
    /// `{text, detail}`, those starting with `typed` first.
    Q_INVOKABLE QVariantList frontMatterSuggestions(const QString &kind, const QString &key,
                                                    const QString &typed);
    /// What to offer for the word at `cursor` in a search being typed, as searchSuggestions()
    /// gives it, from this vault's keys, tags, notebooks and types. Each is `{text, detail,
    /// search, cursor}`: the search with it in place, and where the cursor goes then.
    Q_INVOKABLE QVariantList searchSuggestions(const QString &text, int cursor) const;
    /// The word at `cursor` in a search being typed, as searchWordAt() finds it: `key`, `typed`,
    /// `start` and `end`.
    Q_INVOKABLE static QVariantMap searchWordAt(const QString &text, int cursor);
    /// The search with `word` in place of the word at `cursor`: `search`, and `cursor` after it.
    Q_INVOKABLE static QVariantMap searchWithWord(const QString &text, int cursor,
                                                  const QString &word);
    /// The past versions of the note at `path`, newest first, each a map with `path` (the
    /// version's own vault path), `written`, and `label`, when it was written in words.
    Q_INVOKABLE QVariantList historyOf(const QString &path) const;
    /// The text of the past version at vault path `version`.
    Q_INVOKABLE QString versionText(const QString &version) const;
    /// Whether the past version at `version` holds just what the note shown does now.
    Q_INVOKABLE bool sameAsNow(const QString &version) const
    {
        return !version.isEmpty() && versionText(version) == m_currentText;
    }
    /// Makes the past version at `version` the current note's text, keeping what it replaces
    /// as a version of its own. When it cannot be written, the note stays as it was.
    Q_INVOKABLE bool restoreVersion(const QString &version);
    /// What changed from `older` to `newer`, each a version's path or empty for the note shown
    /// as it is now: `lines` of `{kind, text}`, kind being "same", "removed" or "added", and
    /// `changes`, how many places changed; or `error`.
    Q_INVOKABLE QVariantMap compareVersions(const QString &older, const QString &newer) const;
    /// Other versions of the note shown, kept beside it when two could not be merged, oldest
    /// first: each a map with `path`, `from`, the computer it came from when known, and `when`.
    [[nodiscard]] QVariantList currentConflicts() const;
    /// The note shown beside its conflict copy at `copy`, as `rows` of `{mine, theirs, change}`,
    /// change being "same", "changed", "mine" or "theirs" for a line in only one, and
    /// `differences`, how many places differ; or `error`.
    Q_INVOKABLE QVariantMap compareWith(const QString &copy) const;
    /// Keeps the note as it is, moving the conflict copy at `copy` to the trash.
    Q_INVOKABLE bool keepThisVersion(const QString &copy);
    /// Replaces the note with its conflict copy at `copy`, which goes to the trash. What it
    /// replaces is kept in the note's history, so it can be undone.
    Q_INVOKABLE bool useOtherVersion(const QString &copy);
    /// How long typing must pause before edits are written, in ms.
    void setSaveDelay(int ms)
    {
        m_saveDelay = ms;
        m_saveTimer.setInterval(ms);
    }
    /// The least time between two versions kept of a note while it is edited, in ms.
    void setHistoryInterval(int ms) { m_historyInterval = ms; }
    /// Index the database at `path` rather than the default one, as tests do.
    void setIndexPath(const QString &path) { m_indexPath = path; }
    /// How notes leave for the desktop's trash, which tests replace.
    void setDiscard(VaultTrash::Discard discard) { m_discard = std::move(discard); }

    [[nodiscard]] bool isOpen() const { return m_vault != nullptr; }
    [[nodiscard]] QStringList foldedSidebar() const;
    void setFoldedSidebar(const QStringList &sections);
    [[nodiscard]] QStringList recentSearches() const;
    /// Puts `search` first among the recent searches, keeping the last few.
    Q_INVOKABLE void rememberSearch(const QString &search);
    Q_INVOKABLE void forgetSearches();
    [[nodiscard]] QString root() const;
    [[nodiscard]] QUrl rootUrl() const { return isOpen() ? QUrl::fromLocalFile(root()) : QUrl(); }
    [[nodiscard]] static QVariantList dataKinds();
    [[nodiscard]] QString name() const;
    [[nodiscard]] bool writable() const;
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] int noteCount() const;
    /// What a priority is called: Urgent, High, Medium, Low, or None for 0.
    Q_INVOKABLE static QString priorityName(int priority) { return jot::priorityName(priority); }
    [[nodiscard]] QStringList tags() const;
    [[nodiscard]] QVariantMap notebookEmoji() const { return m_notebookEmoji; }
    /// The emoji of the notebook the note at `path` is in, or of the nearest one above it with
    /// one; empty for none.
    Q_INVOKABLE QString notebookEmojiFor(const QString &path) const;
    [[nodiscard]] QVariantMap currentTarget() const { return m_currentTarget; }
    [[nodiscard]] QVariantMap viewEmoji() const { return m_viewEmoji; }
    [[nodiscard]] NotebookModel *notebooks() { return &m_notebooks; }
    [[nodiscard]] TagModel *tagTree() { return &m_tagTree; }
    [[nodiscard]] NoteListModel *notes() { return &m_notes; }
    [[nodiscard]] SwitcherModel *switcher() { return &m_switcher; }
    [[nodiscard]] SwitcherModel *linkSuggestions() { return &m_linkSuggestions; }
    [[nodiscard]] BacklinksModel *backlinks() { return &m_backlinks; }
    [[nodiscard]] TaskModel *tasks() { return &m_tasks; }
    [[nodiscard]] SyncController *sync() { return &m_sync; }
    [[nodiscard]] bool showingTasks() const { return m_showingTasks; }
    void setShowingTasks(bool showing);
    [[nodiscard]] QString shownTag() const { return m_shownTag; }
    /// Shows `tag`'s notes and to-dos, or, given none, goes back to the view shown before.
    void setShownTag(const QString &tag);
    [[nodiscard]] NoteListModel *tagNotes() { return &m_tagNotes; }
    [[nodiscard]] TaskModel *tagTasks() { return &m_tagTasks; }
    [[nodiscard]] TaskModel *searchTasks() { return &m_searchTasks; }
    /// Leaves the tag's view for another, without going back to what was shown before it.
    Q_INVOKABLE void dropTag();
    [[nodiscard]] QVariantList unlinkedAttachments() const { return m_unlinked; }
    /// Moves the attachments at `paths` to the vault's trash, as one step to undo. Gives how
    /// many went.
    Q_INVOKABLE int trashAttachments(const QStringList &paths);
    /// Looks for unlinked attachments again now.
    Q_INVOKABLE void findUnlinkedAttachments();
    /// `bytes` as people read a file's size, as "3.1 MB".
    Q_INVOKABLE static QString sizeText(qint64 bytes);
    /// Shows the open note where it lives: its notebook, unfolded, in the sidebar and its row in
    /// the note list, when the list does not hold it already. Tasks and the trash stay as they are.
    Q_INVOKABLE void revealCurrent();
    [[nodiscard]] TrashModel *trash() { return &m_trash; }
    [[nodiscard]] TrashModel *trashHits() { return &m_trashHits; }
    [[nodiscard]] QString chosenTrashed() const { return m_chosenTrashed; }
    void setChosenTrashed(const QString &location);
    [[nodiscard]] bool showingTrash() const { return m_showingTrash; }
    void setShowingTrash(bool showing);
    [[nodiscard]] QString current() const { return m_current; }
    void setCurrent(const QString &path);
    [[nodiscard]] QString currentTitle() const;
    [[nodiscard]] QString currentKind() const;
    [[nodiscard]] QString currentText() const { return m_currentText; }
    [[nodiscard]] bool unsaved() const { return m_unsaved; }
    [[nodiscard]] QStringList tabs() const { return m_tabs; }
    [[nodiscard]] int wordsToday() const;
    [[nodiscard]] int streak() const;
    [[nodiscard]] int tabIndex() const { return m_tabIndex; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] const VaultIndex *index() const { return m_index.get(); }
    [[nodiscard]] QVariantMap typeLooks() const;
    [[nodiscard]] QVariantList noteTypeList() const;
    /// For each type by id, `{notes, breaking}`: how many notes have it, and how many of those
    /// have values it does not take. It reads each typed note, so it is for when it is shown.
    Q_INVOKABLE QVariantMap typeUse() const;
    /// Gives the note shown the type `name`, or takes its type away when `name` is empty. The
    /// type's template gives it the front matter keys it lacks, and its sections too when the
    /// note has no text yet. Gives `offerTemplate`, true when the template has sections the note
    /// could take with applyTypeTemplate().
    Q_INVOKABLE QVariantMap setType(const QString &name);
    /// Sets the note shown's property `key` to `value` as its properties panel gives it: a bool
    /// for a checkbox, otherwise text, a list's items separated by commas. A link's notes are
    /// written as links, and empty text takes the key away.
    Q_INVOKABLE void setNoteProperty(const QString &key, const QVariant &value);
    /// The note shown's list actions, each one step to undo, its front matter left as it is:
    /// ticked to-dos moved to the end of their lists, or taken out, every to-do unticked, or the
    /// list the cursor is in sorted A to Z. Each says whether anything changed.
    Q_INVOKABLE bool moveTicked();
    Q_INVOKABLE bool removeTickedToDos();
    Q_INVOKABLE bool untickAllToDos();
    Q_INVOKABLE bool sortListAtCursor();
    /// Adds the sections of the note's type's template after the note's text.
    Q_INVOKABLE void applyTypeTemplate();
    /// Makes a note of type `name` in the notebook shown, from its template when it has one,
    /// and shows it. Gives its path.
    Q_INVOKABLE QString newNoteOfType(const QString &name);
    /// Makes a type called `name`, or finds the one by that name. Gives its file's vault path.
    Q_INVOKABLE QString newType(const QString &name);
    /// Shows the file of the type `id`.
    Q_INVOKABLE void openType(const QString &id);
    /// Deletes the file of the type `id`. Notes of the type keep their `type:`.
    Q_INVOKABLE bool deleteType(const QString &id);
    /// The names of the starter types restoreDefaultTypes() would write back: those missing or
    /// changed.
    Q_INVOKABLE QStringList defaultTypesToRestore() const;
    /// Writes back the starter types that are missing or changed.
    Q_INVOKABLE bool restoreDefaultTypes();
    /// The type `id` as its file has it, for a form to edit: `{id, name, icon, color, extends,
    /// template, properties, editable}`, each property `{key, kind, list, choices, linkType}`,
    /// choices as text with commas between. Only its own properties, not those of a type it
    /// extends. `editable` is false for a file the form could not write back as it is, such as
    /// one with a comment or a line it cannot read. `basis` is the file's text it was read from.
    Q_INVOKABLE QVariantMap typeForm(const QString &id) const;
    /// Writes the type `id` from `form`, as typeForm() gives it, unless its file is not editable
    /// in the form, changed since the form was read, or the name is another type's. A new name is
    /// written into the notes of the type too, so they keep it.
    Q_INVOKABLE bool saveTypeForm(const QString &id, const QVariantMap &form);
    /// The text of the type `id`'s file, to put back with writeTypeFile() after a delete.
    Q_INVOKABLE QString typeFileText(const QString &id) const;
    Q_INVOKABLE bool writeTypeFile(const QString &id, const QString &text);
    /// What a property can be, as type files name them.
    Q_INVOKABLE static QStringList propertyKinds();
    /// The named colors a type can have.
    Q_INVOKABLE static QStringList typeColorNames() { return colorNames(); }
    /// The vault's note types, as `.jot/types` has them now.
    [[nodiscard]] const NoteTypes &types() const { return m_types; }
    /// The type of the note a link written in the note shown leads to, empty when it has none,
    /// or nothing when it leads to no note.
    [[nodiscard]] std::optional<QString> typeOfLink(const QString &target) const;

Q_SIGNALS:
    void foldedSidebarChanged();
    void recentSearchesChanged();
    /// follow() was asked for a link that fits more than one note equally well, which are
    /// `choices`, to ask which is meant.
    void linkAmbiguous(const QString &target, const QStringList &choices);
    void openChanged();
    /// The vault's note types were read again.
    void typesChanged();
    void errorChanged();
    void notesChanged();
    void currentChanged();
    void currentTargetChanged();
    /// The note shown changed by replacing `length` characters at `start` with `text`, just
    /// before currentChanged(), so the editor can make the same edit and keep its undo history.
    void currentPatched(int start, int length, const QString &text);
    void historyChanged();
    void trailChanged();
    void cursorPositionChanged();
    /// With every currentChanged(), and when saving changes the note's title, as editing its
    /// `title:` key does.
    void currentTitleChanged();
    /// The note shown gained or lost a conflict copy, or another note is shown.
    void currentConflictsChanged();
    /// Another note is about to be shown, just before currentChanged(). Not sent when the
    /// note shown is renamed or moved, which keeps it the same note.
    void opening();
    void unsavedChanged();
    void tabsChanged();
    void statsChanged();
    /// An export finished; `message` says what went wrong, or where it went.
    void exported(bool ok, const QString &message);
    /// Leaving the note shown waits for answerLeaving(), as it has edits not yet written.
    void leavingUnsaved();
    void problemChanged();
    void showingTasksChanged();
    void unlinkedAttachmentsChanged();
    void shownTagChanged();
    void showingTrashChanged();
    void chosenTrashedChanged();
    /// The editor should put the cursor here in the note shown, as the editor counts
    /// characters: line breaks as one, without a byte order mark.
    void revealPosition(int position);
    void joplinImportChanged();
    void lineWidthChanged();
    void noteSortChanged();
    /// A startJoplinImport() finished, with the map importJoplin() gives.
    void joplinImportFinished(const QVariantMap &summary);
    void todoistImportChanged();
    /// A startTodoistImport() finished, with its map.
    void todoistImportFinished(const QVariantMap &summary);

private:
    /// The PDF engines installed, best first.
    [[nodiscard]] QStringList pdfEnginesFound() const;
    /// Runs Pandoc with `arguments` for the first of `engines`, or for none outside a PDF, in
    /// `work`, to write `output`. Should LaTeX lack a package, the next engine that needs
    /// none has a go.
    void runPandoc(const std::function<QStringList(const QString &)> &arguments,
                   QStringList engines, const std::shared_ptr<QTemporaryDir> &work,
                   const QString &output);
    /// Writes `to` for `from` where other types than `id` build on it or link to it by name.
    void renameInOtherTypes(const QString &id, const QString &from, const QString &to);
    /// Writes the starter types into a vault that has no types folder.
    void seedTypes();
    /// Puts back the starters set aside for a first sync, unless types came in with it.
    void restoreSetAsideTypes(bool failed);
    /// Notes to link to as `typed` is, those of `type` or a type extending it, or any note when
    /// it is empty, as completion offers them.
    [[nodiscard]] QVariantList typedLinkSuggestions(const QString &type,
                                                    const QString &typed) const;
    /// Changes the note shown's body by `change`, given the body and the cursor's place in it,
    /// as one step to undo. Whether anything changed.
    bool changeBody(const std::function<QString(const QString &, int)> &change);
    /// Reads the vault's note types again and watches their files.
    void readTypes();
    /// Why an import cannot start now, as a failed summary, or nothing.
    std::optional<QVariantMap> importCannotStart(bool dryRun);
    /// Shows what an import wrote: the lists, and the note shown if it changed.
    void takeImportedFiles();
    /// Shows what an import into this vault wrote, unless another vault is open now, and says
    /// what it did.
    QVariantMap joplinFinished(const QString &file, bool dryRun, bool sameVault,
                               const std::optional<jot::JoplinImport> &done, const QString &error);
    void close();
    void notesChangedOnDisk(const QStringList &paths);
    void reloadModels();
    /// Takes in the notes saved since the last reload, each already in the vault, without
    /// reloading what they cannot have changed.
    void reloadSavedNotes();
    /// Reloads what is due: all, or only what the notes saved since can have changed.
    void reloadDue();
    /// Says whether notes wait for the next sync: changed since the last began, not by it, or
    /// made, moved or gone since it ended.
    void updateSyncPending();
    /// The notes there were when the last sync ended.
    QSet<QString> m_syncedPaths;
    /// Reads the whole vault again after what it ignores changed.
    void readIgnoreAgain();
    /// Works out currentTarget() again.
    void refreshTarget();
    /// Reads the trash again for Trash.
    void reloadTrash();
    /// Hands notes in the trash longer than settings keep them to the desktop's trash.
    void expireTrash();
    /// Searches the trash again for what the note list's search finds there.
    void updateTrashHits();
    void readCurrent();
    void fail(const QString &error);
    void setUnsaved(bool unsaved);
    /// Saves after a short pause in typing, when saving is automatic.
    void saveSoon();
    /// A note or notebook went from `from` to `to`: the trail back and forward, and the tabs,
    /// follow it.
    void moved(const QString &from, const QString &to);
    /// Puts the note shown in its tab: the one it has, or the tab shown, as when it was
    /// renamed. Tabs whose notes are gone close.
    void followCurrentInTabs();
    /// Keeps `before`, the text a write to the note at `path` replaces, as one of its past
    /// versions: always with `now`, otherwise once per history interval.
    void keepHistory(const QString &path, const QString &before, bool now = false);
    /// Forgets when versions were kept of the note or notebook at `path`, which has moved or
    /// gone, so a note later there keeps its first version.
    void forgetHistoryKept(const QString &path);
    void setProblem(const QString &problem);
    /// After a rename that did not finish, shows whichever of the two paths now holds
    /// the note, so nothing writes to one that is gone.
    void resyncAfterRename(const QString &from, const QString &to);
    /// Moves a notebook from one path to another, and what refers to it with it.
    bool relocateNotebook(const QString &from, const QString &to);
    /// After a notebook moved: the folded notebooks, the list's notebook, the note shown and
    /// the watcher follow it, and notes in `written` are read again.
    void followNotebook(const QString &from, const QString &to, const QStringList &written);
    /// After notes were moved or rewritten: shows the note shown where it went, read again.
    void afterMove(const QString &current, const QStringList &written);
    /// Goes back (`by` -1) or forward (1) through the notes opened.
    bool travel(int by);
    [[nodiscard]] QVariantList trailEntries(int direction) const;
    /// Puts `text` in place of the note shown, keeping what it replaces in the note's history.
    bool replaceCurrentText(const QString &text);
    /// Replaces the whole text of the note at `path`, through the editor's copy when shown.
    /// With `undoable`, the change joins the task history.
    bool rewriteNote(const QString &path,
                     const std::function<std::optional<QString>(const QString &)> &change,
                     bool undoable = false);
    /// Changes the note at `path` from `from` to `to`, for undo and redo. `stale` says whether it
    /// failed because the note is gone or no longer reads `from`, so the step can never apply.
    bool replaceTaskText(const QString &path, const QString &from, const QString &to, bool *stale);
    /// Brings what another program wrote to the note shown into the edits not yet saved, or,
    /// where both changed the same lines, keeps it beside the note as a copy.
    void takeOutsideEdit(const QString &theirs);
    /// Keeps what another program wrote to the note shown beside it, as the user's own
    /// edits are about to replace it.
    void keepConflict(const QString &theirs);
    void scheduleModelReload();
    /// Schedules taking in a save of the note at `path`, already in the vault, whose tags
    /// changed when `tagsChanged`.
    void scheduleNoteReload(const QString &path, bool tagsChanged);

    Settings &m_settings;
    std::unique_ptr<Vault> m_vault;
    std::unique_ptr<VaultIndex> m_index;
    /// Each template's `slash:` name, with the modification time it was read at.
    mutable QHash<QString, std::pair<qint64, QString>> m_templateSlash;
    std::unique_ptr<VaultWatcher> m_watcher;
    NoteTypes m_types;
    /// The starter types set aside for a first sync, and the types kept, by id.
    QStringList m_setAsideTypes;
    QStringList m_keptTypes;
    /// `.jot/types` and its files, which the vault's watcher leaves out.
    QFileSystemWatcher m_typesWatcher;
    QTimer m_typesTimer;
    QTimer m_attachmentsTimer;
    QVariantList m_unlinked;
    QPointer<QThread> m_joplinThread;
    QPointer<QThread> m_todoistThread;
    /// The front matter keys the vault's notes use, most used first; read when first wanted,
    /// once for each vault opened, so keys new since come with the next.
    std::optional<QStringList> m_frontMatterKeys;
    /// Each notebook's own sort, by its path, as the layout file keeps them.
    QHash<QString, QString> m_notebookSorts;
    /// Sorts the note list as the notebook shown says, or else as the default.
    void applyNoteSort();
    QStringList m_hidden;
    /// setHidden() without remembering it for undo.
    bool writeHidden(const QString &path, bool hidden);
    /// What of the note or notebook at `path` is hidden, as the rest of each path after `path`.
    [[nodiscard]] QStringList hiddenUnder(const QString &path) const;
    /// Hides again what hiddenUnder() said of a note or notebook now at `path`.
    void hideAgain(const QString &path, const QStringList &hidden);
    int m_joplinDone = 0;
    int m_joplinTotal = 0;
    NotebookModel m_notebooks;
    TagModel m_tagTree;
    NoteListModel m_notes;
    SwitcherModel m_switcher;
    SwitcherModel m_linkSuggestions;
    BacklinksModel m_backlinks;
    TaskModel m_tasks;
    NoteListModel m_tagNotes;
    TaskModel m_tagTasks;
    TaskModel m_searchTasks;
    QString m_shownTag;
    /// Whether Tasks or the trash was shown before the tag, to go back to.
    bool m_tasksBeforeTag = false;
    bool m_trashBeforeTag = false;
    TrashModel m_trash;
    TrashModel m_trashHits;
    /// Everything in the trash, as last read.
    QList<TrashedNote> m_trashed;
    QString m_chosenTrashed;
    VaultTrash::Discard m_discard = [](const QString &path) { return QFile::moveToTrash(path); };
    /// Hands old notes in the trash to the desktop's, when settings say to.
    QTimer m_expireTimer;
    bool m_showingTrash = false;
    SyncController m_sync{m_settings};
    bool m_showingTasks = false;
    QVariantMap m_notebookEmoji;
    QVariantMap m_currentTarget;
    /// Each note's words, front matter aside, by its file and when that last changed, so a
    /// notebook's count reads only what changed since.
    QHash<QString, std::pair<QDateTime, int>> m_noteWords;
    QVariantMap m_viewEmoji;
    QStringList m_favorites;
    /// Makes the note at `path` a favorite at `at`, or not, without remembering it for undo.
    bool writeFavorite(const QString &path, bool favorite, int at);
    QString m_indexPath;
    QString m_error;
    QString m_current;
    QString m_currentText;
    /// The note shown as it was last read from or written to its file, which outside edits
    /// and the user's are merged from.
    QString m_savedText;
    bool m_unsaved = false;
    QString m_problem;
    /// Whether the note on disk starts with a byte order mark, which the editor does not keep
    /// but the file must. Its line endings are kept from the text it had.
    bool m_byteOrderMark = false;
    int m_saveDelay = 500;
    int m_historyInterval = 10 * 60 * 1000;
    /// When a version of each note was last kept while running.
    QHash<QString, QDateTime> m_historyKept;
    /// A change that can be undone: a note's text rewritten, or a note moved to the trash or
    /// brought back from it.
    struct Change
    {
        enum class Kind {
            Text,
            Trash,
            Notebook,
            Favorite,
            Hide,
            Rename,
            Move,
            MoveNotebook,
            /// An attachment to the trash: `path` where it was, `location` where it went.
            Attachment,
            Group
        };
        Kind kind = Kind::Text;
        QString path;
        /// Text and Rename: what the note said before and after.
        QString before;
        QString after;
        /// Trash and Notebook: where the note or notebook is in the trash while it is there.
        QString location;
        /// Trash and Notebook: what of it was hidden, as the rest of each path after its own,
        /// so bringing it back hides that again.
        QStringList hidden;
        bool keepAttachments = false;
        /// Trash: the change moved the note to the trash, rather than bringing it back.
        /// Favorite: the change made it a favorite, rather than taking that away. Hide: the
        /// change hid it, rather than showing it.
        bool trashed = true;
        /// Favorite: where it is, or was, in Favorites' order.
        int place = -1;
        /// Group: the changes done together, as one step, in the order they were done. Move
        /// and MoveNotebook: `path` is where it went, `location` where it was.
        QList<Change> parts;
    };
    /// Does `change`, or takes it back, keeping where the note went. `stale` says whether it
    /// cannot be done any more, as when the note has changed or gone since. A Group that fails
    /// partway keeps only the parts left to do, and gives those done in `partly`.
    bool apply(Change &change, bool back, bool *stale, std::optional<Change> *partly = nullptr);
    /// Undoes (`back`) or redoes the last change, moving it to the other history.
    bool step(bool back);
    /// What undoing (`back`) or redoing `change` would move to the trash: a title, a count for
    /// several, or empty.
    [[nodiscard]] QString trashedBy(const Change &change, bool back) const;
    /// Undoes (`back`) or redoes a rename: the note goes from one path to the other, and its
    /// text back to what it was, the title key included.
    bool moveRenamed(Change &change, bool back, bool *stale);
    void remember(const Change &change);
    /// Changes remembered from here to endBatch() are undone and redone as one.
    void beginBatch();
    void endBatch();
    /// Moves the note at `from` to `to`, links and all, without remembering it.
    bool relocateNote(const QString &from, const QString &to);
    /// Moves the note at `path` to the trash, and gives where it went there.
    std::optional<QString> moveNoteToTrash(const QString &path, bool keepAttachments);
    /// Moves the notebook at `path` to the trash, and gives where it went there.
    std::optional<QString> moveNotebookToTrash(const QString &path);
    /// Brings the notebook at `location` in the trash back to `path`, and gives where it went.
    std::optional<QString> bringNotebookBack(const QString &location, const QString &path,
                                             bool *gone);
    /// Brings the note at `location` in the trash back, and gives the path it went to.
    std::optional<QString> bringBack(const QString &location, bool *gone);
    QList<Change> m_undo;
    QList<Change> m_redo;
    /// The changes of a batch under way, to remember as one.
    std::optional<QList<Change>> m_batch;
    /// An undo or redo is under way, which remembers nothing of its own.
    bool m_applying = false;
    NoteTrail m_trail;
    /// Going back or forward, which is no new visit.
    bool m_travelling = false;
    /// What waits for leavingUnsaved() to be answered.
    std::function<void()> m_afterLeaving;
    QStringList m_tabs;
    int m_tabIndex = -1;
    QDate m_today;
    std::unique_ptr<WritingStats> m_stats;
    QString m_pandoc;
    std::optional<QStringList> m_pdfEngines;
    int m_cursorPosition = 0;
    int m_openingCursor = 0;
    QTimer m_saveTimer;
    QTimer m_reloadTimer;
    /// What the next reload takes in: everything, or the notes saved since, and whether any of
    /// their tags changed.
    bool m_reloadAll = false;
    QSet<QString> m_savedNotes;
    bool m_savedTags = false;
};

} // namespace jot
