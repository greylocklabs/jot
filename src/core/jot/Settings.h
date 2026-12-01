#pragma once

#include <QDateTime>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QVariantMap>

namespace jot {

/// The user's preferences, kept as INI in the config folder. Every setter saves at once
/// and signals only on a change. settings.ini holds what could go to another computer as it
/// is; local.ini, beside it, holds this computer's folders, window and what it last did.
/// Settings that belong to a vault rather than to this computer live in the vault's `.jot/`.
class Settings : public QObject
{
    Q_OBJECT
    /// The folder of the vault open last, empty before one is chosen.
    Q_PROPERTY(QString vaultPath READ vaultPath WRITE setVaultPath NOTIFY vaultPathChanged)
    /// A built-in theme id or a theme file path; empty is the default theme.
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    /// attachmentShow() for each of attachmentKinds(), by kind.
    Q_PROPERTY(QVariantMap attachmentShows READ attachmentShows NOTIFY attachmentShowChanged)
    /// How the note list is ordered: "updated", "created" or "title".
    Q_PROPERTY(QString noteSort READ noteSort WRITE setNoteSort NOTIFY noteSortChanged)
    /// Which to-dos Tasks shows: "today", "upcoming", "anytime", "all", "done", "cancelled" or
    /// "inbox".
    Q_PROPERTY(QString tasksView READ tasksView WRITE setTasksView NOTIFY tasksViewChanged)
    /// What open to-dos are ordered by: "due", "created", "title" or "priority".
    Q_PROPERTY(QString tasksSort READ tasksSort WRITE setTasksSort NOTIFY tasksSortChanged)
    /// Ordered the other way round: latest, newest, Z to A, or low to high first.
    Q_PROPERTY(bool tasksSortDescending READ tasksSortDescending WRITE setTasksSortDescending NOTIFY
                   tasksSortChanged)
    /// Notebooks folded shut in the sidebar, by vault path.
    Q_PROPERTY(QStringList collapsedNotebooks READ collapsedNotebooks WRITE setCollapsedNotebooks
                   NOTIFY collapsedNotebooksChanged)
    /// Tags folded shut in the sidebar, as written.
    Q_PROPERTY(QStringList collapsedTags READ collapsedTags WRITE setCollapsedTags NOTIFY
                   collapsedTagsChanged)
    /// Looks for newer releases once a day.
    Q_PROPERTY(bool checkForUpdates READ checkForUpdates WRITE setCheckForUpdates NOTIFY
                   checkForUpdatesChanged)
    /// The sidebar's and the note list's widths in pixels, as dragged; 0 is the theme's own.
    Q_PROPERTY(int sidebarWidth READ sidebarWidth WRITE setSidebarWidth NOTIFY sidebarWidthChanged)
    Q_PROPERTY(
        int noteListWidth READ noteListWidth WRITE setNoteListWidth NOTIFY noteListWidthChanged)
    Q_PROPERTY(int minNoteListWidth READ minNoteListWidth CONSTANT)
    /// The font notes are written in: "" for the theme's, "serif" or "mono".
    Q_PROPERTY(QString noteFont READ noteFont WRITE setNoteFont NOTIFY noteFontChanged)
    /// How large Jot's text is drawn, in percent of the theme's own, on top of the desktop's
    /// text size: one of textScales().
    Q_PROPERTY(int textScale READ textScale WRITE setTextScale NOTIFY textScaleChanged)
    /// How large the note's text is zoomed, in percent, from kMinNoteZoom to kMaxNoteZoom.
    Q_PROPERTY(int noteZoom READ noteZoom WRITE setNoteZoom NOTIFY noteZoomChanged)
    /// How many characters a line of a note holds before it wraps, measured in the note's own
    /// font; 0 lets lines fill the window. A vault's `lineWidth` wins over it.
    Q_PROPERTY(int lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged)
    /// Moving a section or selection to another note leaves a link to that note where it was.
    Q_PROPERTY(bool moveLeavesLink READ moveLeavesLink WRITE setMoveLeavesLink NOTIFY
                   moveLeavesLinkChanged)
    /// Jot opens today's daily note when it starts, making it if need be.
    Q_PROPERTY(bool openTodayAtStart READ openTodayAtStart WRITE setOpenTodayAtStart NOTIFY
                   openTodayAtStartChanged)
    /// What Tab indents with, and Shift+Tab takes off: "tab", "2" or "4" spaces.
    Q_PROPERTY(QString indent READ indent WRITE setIndent NOTIFY indentChanged)
    /// The text of one indent, as `indent` chooses it.
    Q_PROPERTY(QString indentText READ indentText NOTIFY indentChanged)
    /// How many spaces wide one indent, a tab included, is shown.
    Q_PROPERTY(int indentWidth READ indentWidth NOTIFY indentChanged)
    /// Notes show their Markdown as written rather than styled.
    Q_PROPERTY(bool sourceMode READ sourceMode WRITE setSourceMode NOTIFY sourceModeChanged)
    /// Notes are shown rendered, to read, rather than to write in.
    Q_PROPERTY(bool readMode READ readMode WRITE setReadMode NOTIFY readModeChanged)
    /// The outline of the note's headings beside it.
    Q_PROPERTY(bool outlineShown READ outlineShown WRITE setOutlineShown NOTIFY outlineShownChanged)
    /// The notebook and note list columns put away by hand, at any width.
    Q_PROPERTY(
        bool columnsHidden READ columnsHidden WRITE setColumnsHidden NOTIFY columnsHiddenChanged)
    /// Everything but the paragraph being written faded.
    Q_PROPERTY(bool focusMode READ focusMode WRITE setFocusMode NOTIFY focusChanged)
    /// The line being written kept in the middle of the window.
    Q_PROPERTY(bool typewriter READ typewriter WRITE setTypewriter NOTIFY focusChanged)
    /// Whether the note glides, rather than jumps, as it scrolls to follow the cursor.
    Q_PROPERTY(bool smoothScroll READ smoothScroll WRITE setSmoothScroll NOTIFY focusChanged)
    /// Line numbers beside a note while it is edited; data files always have them.
    Q_PROPERTY(bool lineNumbers READ lineNumbers WRITE setLineNumbers NOTIFY lineNumbersChanged)
    /// Shows what is behind a note for debugging: its file's path in the vault, to copy.
    Q_PROPERTY(bool developerMode READ developerMode WRITE setDeveloperMode NOTIFY developerChanged)
    /// Writes Jot's debug lines to the log, as QT_LOGGING_RULES would.
    Q_PROPERTY(
        bool verboseLogging READ verboseLogging WRITE setVerboseLogging NOTIFY developerChanged)
    /// Single keys act, as in vi, with a leader key before commands.
    Q_PROPERTY(bool viMode READ viMode WRITE setViMode NOTIFY keyboardChanged)
    Q_PROPERTY(QString leaderKey READ leaderKey WRITE setLeaderKey NOTIFY keyboardChanged)
    /// Milliseconds the leader waits for the next key; 0 waits until Escape.
    Q_PROPERTY(int leaderTimeout READ leaderTimeout WRITE setLeaderTimeout NOTIFY keyboardChanged)
    /// In vi mode, the lines kept between the cursor and the top and bottom of the view, as vim's
    /// scrolloff; the editor keeps no more than half the view.
    Q_PROPERTY(
        int viScrollMargin READ viScrollMargin WRITE setViScrollMargin NOTIFY keyboardChanged)
    /// Closing the window leaves Jot running in the tray, so reminders still come.
    Q_PROPERTY(bool keepRunning READ keepRunning WRITE setKeepRunning NOTIFY remindersChanged)
    /// Notify when a to-do comes due.
    Q_PROPERTY(bool remindersOn READ remindersOn WRITE setRemindersOn NOTIFY remindersChanged)
    /// A system-wide key opens quick add, from anywhere on the desktop.
    Q_PROPERTY(bool quickCaptureKey READ quickCaptureKey WRITE setQuickCaptureKey NOTIFY
                   quickCaptureKeyChanged)
    /// The commands given a key that works from any app, by KeyRouter's action ids, and
    /// "showWindow"; the desktop chooses each key, and keeps them for this computer.
    Q_PROPERTY(QStringList globalShortcuts READ globalShortcuts WRITE setGlobalShortcuts NOTIFY
                   globalShortcutsChanged)
    /// When, as "HH:mm" local time, a to-do due on a day with no time of its own reminds.
    Q_PROPERTY(QString reminderTime READ reminderTime WRITE setReminderTime NOTIFY remindersChanged)
    /// Days a deleted note stays in Jot's trash before going to the desktop's; 0 keeps it there
    /// until it is deleted for good.
    Q_PROPERTY(int trashDays READ trashDays WRITE setTrashDays NOTIFY trashChanged)
    /// Searching notes also finds those in the trash, marked as there.
    Q_PROPERTY(bool searchTrash READ searchTrash WRITE setSearchTrash NOTIFY trashChanged)
    /// Notes are written as they are typed, or only on Save.
    Q_PROPERTY(bool autosave READ autosave WRITE setAutosave NOTIFY autosaveChanged)
    /// Words the dictionary does not know are underlined.
    Q_PROPERTY(bool spellcheck READ spellcheck WRITE setSpellcheck NOTIFY spellcheckChanged)
    /// Words to write each day, for a streak; 0 for no goal.
    Q_PROPERTY(int dailyWordGoal READ dailyWordGoal WRITE setDailyWordGoal NOTIFY writingChanged)
    /// The counts under a note: its words, characters and those written today. A word target
    /// shows either way.
    Q_PROPERTY(bool showCounts READ showCounts WRITE setShowCounts NOTIFY writingChanged)
    /// The shortcuts chosen in place of the built-in ones, by action id, each as Qt writes key
    /// sequences portably: "Ctrl+J", several apart with "; ", or "" for none.
    Q_PROPERTY(QVariantMap keys READ keys NOTIFY keysChanged)
    /// The version that ran last, so a new one can say what changed.
    Q_PROPERTY(QString lastSeenVersion READ lastSeenVersion WRITE setLastSeenVersion NOTIFY
                   lastSeenVersionChanged)

public:
    /// `path` is settings.ini; local.ini goes in the same folder.
    explicit Settings(const QString &path, QObject *parent = nullptr);

    /// $XDG_CONFIG_HOME/jot/settings.ini
    [[nodiscard]] static QString defaultPath();
    /// The orders note lists take: updated, created and title.
    [[nodiscard]] static QStringList noteSorts();
    /// Whether `sort` is one of noteSorts(), or one with "-" before it for the other way round,
    /// as `-title` for Z to A.
    [[nodiscard]] static bool isNoteSort(const QString &sort);
    /// The kinds of attachment, as Vault::attachmentKind() names them.
    Q_INVOKABLE static QStringList attachmentKinds();
    /// How an attachment of `kind` can show: "preview", drawn in the note, for those Jot can
    /// draw; "card", its icon, name, type and size, opening it in the desktop's own app; "link".
    Q_INVOKABLE static QStringList attachmentChoices(const QString &kind);
    /// How attachments of `kind` show in Styled and Read; the Markdown stays as written.
    Q_INVOKABLE QString attachmentShow(const QString &kind) const;
    Q_INVOKABLE void setAttachmentShow(const QString &kind, const QString &show);
    [[nodiscard]] QVariantMap attachmentShows() const;
    /// The views Tasks has, as toDoView() names them.
    [[nodiscard]] static QStringList toDoViews();

    [[nodiscard]] QString vaultPath() const { return m_vaultPath; }
    void setVaultPath(const QString &path);
    [[nodiscard]] QString theme() const { return m_theme; }
    void setTheme(const QString &idOrPath);
    [[nodiscard]] QString noteSort() const { return m_noteSort; }
    void setNoteSort(const QString &sort);
    [[nodiscard]] QStringList collapsedNotebooks() const { return m_collapsedNotebooks; }
    void setCollapsedNotebooks(const QStringList &paths);
    [[nodiscard]] QString tasksView() const { return m_tasksView; }
    [[nodiscard]] QString tasksSort() const { return m_tasksSort; }
    void setTasksSort(const QString &sort);
    [[nodiscard]] bool tasksSortDescending() const { return m_tasksSortDescending; }
    void setTasksSortDescending(bool descending);
    void setTasksView(const QString &view);
    [[nodiscard]] QStringList collapsedTags() const { return m_collapsedTags; }
    void setCollapsedTags(const QStringList &tags);
    [[nodiscard]] bool checkForUpdates() const { return m_checkForUpdates; }
    void setCheckForUpdates(bool check);
    [[nodiscard]] int sidebarWidth() const { return m_sidebarWidth; }
    /// Kept between 180 and 480; resetSidebarWidth() goes back to the theme's.
    void setSidebarWidth(int width);
    Q_INVOKABLE void resetSidebarWidth();
    [[nodiscard]] int noteListWidth() const { return m_noteListWidth; }
    /// Kept between kMinNoteListWidth and 640; resetNoteListWidth() goes back to the theme's.
    void setNoteListWidth(int width);
    Q_INVOKABLE void resetNoteListWidth();
    static constexpr int kMinNoteListWidth = 220;
    [[nodiscard]] static int minNoteListWidth() { return kMinNoteListWidth; }
    [[nodiscard]] static QStringList noteFonts();
    [[nodiscard]] QString noteFont() const { return m_noteFont; }
    void setNoteFont(const QString &font);
    [[nodiscard]] static QList<int> textScales();
    [[nodiscard]] int textScale() const { return m_textScale; }
    void setTextScale(int percent);
    static constexpr int kMinNoteZoom = 50;
    static constexpr int kMaxNoteZoom = 300;
    [[nodiscard]] int noteZoom() const { return m_noteZoom; }
    [[nodiscard]] int lineWidth() const { return m_lineWidth; }
    void setNoteZoom(int percent);
    void setLineWidth(int characters);
    [[nodiscard]] bool moveLeavesLink() const { return m_moveLeavesLink; }
    void setMoveLeavesLink(bool leave);
    [[nodiscard]] bool openTodayAtStart() const { return m_openTodayAtStart; }
    void setOpenTodayAtStart(bool open);
    [[nodiscard]] static QStringList indents();
    [[nodiscard]] QString indent() const { return m_indent; }
    void setIndent(const QString &indent);
    [[nodiscard]] QString indentText() const;
    [[nodiscard]] int indentWidth() const;
    [[nodiscard]] bool sourceMode() const { return m_sourceMode; }
    void setSourceMode(bool source);
    [[nodiscard]] bool readMode() const { return m_readMode; }
    void setReadMode(bool read);
    [[nodiscard]] bool outlineShown() const { return m_outlineShown; }
    void setOutlineShown(bool shown);
    [[nodiscard]] bool columnsHidden() const { return m_columnsHidden; }
    void setColumnsHidden(bool hidden);
    [[nodiscard]] bool focusMode() const { return m_focusMode; }
    void setFocusMode(bool on);
    [[nodiscard]] bool typewriter() const { return m_typewriter; }
    void setTypewriter(bool on);
    [[nodiscard]] bool smoothScroll() const { return m_smoothScroll; }
    void setSmoothScroll(bool on);
    [[nodiscard]] bool lineNumbers() const { return m_lineNumbers; }
    void setLineNumbers(bool on);
    [[nodiscard]] bool developerMode() const { return m_developerMode; }
    void setDeveloperMode(bool on);
    [[nodiscard]] bool verboseLogging() const { return m_verboseLogging; }
    void setVerboseLogging(bool on);
    [[nodiscard]] bool viMode() const { return m_viMode; }
    void setViMode(bool on);
    [[nodiscard]] QString leaderKey() const { return m_leaderKey; }
    /// One of kLeaderKeys; anything else is ignored.
    void setLeaderKey(const QString &key);
    [[nodiscard]] int leaderTimeout() const { return m_leaderTimeout; }
    [[nodiscard]] int viScrollMargin() const { return m_viScrollMargin; }
    void setViScrollMargin(int lines);
    void setLeaderTimeout(int ms);
    [[nodiscard]] int trashDays() const { return m_trashDays; }
    void setTrashDays(int days);
    [[nodiscard]] bool searchTrash() const { return m_searchTrash; }
    void setSearchTrash(bool on);
    [[nodiscard]] bool autosave() const { return m_autosave; }
    void setAutosave(bool on);
    /// An id for this computer, made the first time it is asked for and kept in these
    /// settings, never in a vault, so files a computer writes for itself in a synced vault
    /// have names no other computer uses.
    [[nodiscard]] QString computerId();
    [[nodiscard]] bool spellcheck() const { return m_spellcheck; }
    void setSpellcheck(bool on);
    [[nodiscard]] int dailyWordGoal() const { return m_dailyWordGoal; }
    [[nodiscard]] bool showCounts() const { return m_showCounts; }
    void setShowCounts(bool shown);
    void setDailyWordGoal(int words);
    static inline const QStringList kLeaderKeys = {QStringLiteral(","), QStringLiteral(":"),
                                                   QStringLiteral(" ")};
    [[nodiscard]] QString lastSeenVersion() const { return m_lastSeenVersion; }
    void setLastSeenVersion(const QString &version);
    /// The searches last run in the vault at `vaultRoot`, newest first, kept on this computer.
    [[nodiscard]] QStringList recentSearches(const QString &vaultRoot) const;
    void setRecentSearches(const QString &vaultRoot, const QStringList &searches);
    /// The sidebar's sections folded shut in the vault at `vaultRoot`: notebooks, tags or both.
    [[nodiscard]] QStringList foldedSidebar(const QString &vaultRoot) const;
    void setFoldedSidebar(const QString &vaultRoot, const QStringList &sections);
    /// Where the vault at `vaultRoot` syncs to from this computer, as `kind:where`, such as
    /// `folder:/mnt/nas/Notes`; empty when it does not sync.
    [[nodiscard]] QString syncRemote(const QString &vaultRoot) const;
    /// How many vaults sync with `remote`.
    [[nodiscard]] int syncRemoteUses(const QString &remote) const;
    void setSyncRemote(const QString &vaultRoot, const QString &remote);
    [[nodiscard]] bool keepRunning() const { return m_keepRunning; }
    void setKeepRunning(bool keep);
    [[nodiscard]] bool remindersOn() const { return m_remindersOn; }
    void setRemindersOn(bool on);
    [[nodiscard]] bool quickCaptureKey() const { return m_quickCaptureKey; }
    [[nodiscard]] QStringList globalShortcuts() const { return m_globalShortcuts; }
    void setGlobalShortcuts(const QStringList &commands);
    void setQuickCaptureKey(bool on);
    [[nodiscard]] QString reminderTime() const { return m_reminderTime; }
    /// Takes "H:mm" or "HH:mm"; anything else is ignored.
    void setReminderTime(const QString &time);
    /// When reminders were last looked for, so those that came due while Jot was closed can be
    /// told; invalid before the first look.
    [[nodiscard]] QDateTime lastReminderCheck() const { return m_lastReminderCheck; }
    void setLastReminderCheck(const QDateTime &at);

    [[nodiscard]] QVariantMap keys() const { return m_keys; }
    /// Gives the action `id` the shortcuts in `sequences`, as keys() writes them.
    Q_INVOKABLE void setKeys(const QString &id, const QString &sequences);
    /// Gives the action `id` its built-in shortcuts again.
    Q_INVOKABLE void resetKeys(const QString &id);

    /// Puts every choice back to its default, shortcuts included. The vault stays open, and which
    /// notebooks are folded is kept, since neither is a preference.
    Q_INVOKABLE void reset();

Q_SIGNALS:
    void vaultPathChanged();
    void keysChanged();
    void themeChanged();
    void developerChanged();
    void noteSortChanged();
    void attachmentShowChanged();
    void collapsedNotebooksChanged();
    void collapsedTagsChanged();
    void tasksViewChanged();
    void tasksSortChanged();
    void checkForUpdatesChanged();
    void noteFontChanged();
    void indentChanged();
    void textScaleChanged();
    void noteZoomChanged();
    void lineWidthChanged();
    void moveLeavesLinkChanged();
    void openTodayAtStartChanged();
    void sidebarWidthChanged();
    void noteListWidthChanged();
    void sourceModeChanged();
    void readModeChanged();
    void outlineShownChanged();
    void lineNumbersChanged();
    void columnsHiddenChanged();
    void focusChanged();
    void keyboardChanged();
    void lastSeenVersionChanged();
    void syncRemoteChanged();
    void remindersChanged();
    void quickCaptureKeyChanged();
    void globalShortcutsChanged();
    void trashChanged();
    void autosaveChanged();
    void spellcheckChanged();
    void writingChanged();

private:
    QSettings &storeFor(const QString &key);
    const QSettings &storeFor(const QString &key) const;
    void put(const QString &key, const QVariant &value);
    QVariant get(const QString &key, const QVariant &fallback = {}) const;

    QSettings m_store;
    QSettings m_local;
    QString m_vaultPath;
    QString m_theme;
    QString m_noteSort;
    QStringList m_collapsedNotebooks;
    QStringList m_collapsedTags;
    QString m_tasksView = QStringLiteral("today");
    QString m_tasksSort = QStringLiteral("due");
    bool m_tasksSortDescending = false;
    bool m_checkForUpdates = true;
    QString m_noteFont;
    QString m_indent = QStringLiteral("tab");
    int m_textScale = 100;
    int m_noteZoom = 100;
    int m_lineWidth = 120;
    bool m_moveLeavesLink = true;
    bool m_openTodayAtStart = false;
    int m_sidebarWidth = 0;
    int m_noteListWidth = 0;
    bool m_sourceMode = false;
    bool m_readMode = false;
    bool m_outlineShown = false;
    bool m_lineNumbers = false;
    bool m_columnsHidden = false;
    bool m_focusMode = false;
    bool m_typewriter = false;
    bool m_smoothScroll = true;
    int m_viScrollMargin = 20;
    bool m_developerMode = false;
    bool m_verboseLogging = false;
    bool m_viMode = false;
    QString m_leaderKey = QStringLiteral(",");
    int m_leaderTimeout = 5000;
    int m_trashDays = 0;
    bool m_searchTrash = true;
    bool m_autosave = true;
    bool m_spellcheck = true;
    int m_dailyWordGoal = 0;
    bool m_showCounts = true;
    QVariantMap m_keys;
    QString m_lastSeenVersion;
    bool m_keepRunning = true;
    bool m_remindersOn = true;
    bool m_quickCaptureKey = false;
    QStringList m_globalShortcuts;
    QString m_reminderTime = QStringLiteral("09:00");
    QDateTime m_lastReminderCheck;
};

} // namespace jot
