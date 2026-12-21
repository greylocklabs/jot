#include "VaultController.h"

#include "HtmlToMarkdown.h"

#include "jot/Conflicts.h"
#include "jot/Export.h"
#include "jot/FrontMatter.h"
#include "jot/JoplinExport.h"
#include "jot/JoplinImport.h"
#include "jot/JsonSchema.h"
#include "jot/Layout.h"
#include "jot/ListEdit.h"
#include "jot/Logging.h"
#include "jot/Merge.h"
#include "jot/NoteHistory.h"
#include "jot/NoteScan.h"
#include "jot/QuickAdd.h"
#include "jot/Rename.h"
#include "jot/Secrets.h"
#include "jot/Settings.h"
#include "jot/TaskLine.h"
#include "jot/Templates.h"
#include "jot/VaultIgnore.h"

#include <QBuffer>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QLocale>
#include <QMimeData>
#include <QMimeDatabase>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryDir>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

VaultController *s_instance = nullptr;

} // namespace

VaultController::VaultController(Settings &settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_notebooks(settings), m_tagTree(settings)
{
    m_attachmentsTimer.setSingleShot(true);
    m_attachmentsTimer.setInterval(1000);
    connect(&m_attachmentsTimer, &QTimer::timeout, this, &VaultController::findUnlinkedAttachments);
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(m_saveDelay);
    connect(&m_saveTimer, &QTimer::timeout, this, &VaultController::saveNow);
    connect(&settings, &Settings::writingChanged, this, &VaultController::statsChanged);
    connect(&settings, &Settings::lineWidthChanged, this, &VaultController::lineWidthChanged);
    connect(this, &VaultController::openChanged, this, &VaultController::lineWidthChanged);
    connect(&settings, &Settings::autosaveChanged, this, [this] {
        if (m_settings.autosave())
            saveNow();
    });
    connect(this, &VaultController::currentChanged, this, &VaultController::currentTitleChanged);
    connect(this, &VaultController::currentChanged, this, &VaultController::followCurrentInTabs);
    connect(this, &VaultController::currentChanged, this, &VaultController::refreshTarget);
    connect(&m_sync, &SyncController::finished, this, [this](const SyncReport &report) {
        // Starters set aside for a first sync come back when it brought no types, or failed.
        restoreSetAsideTypes(!report.failure.isEmpty());
        seedTypes();
        // A sync that failed sent nothing, so what waited still waits.
        if (!report.failure.isEmpty()) {
            updateSyncPending();
            return;
        }
        m_syncedPaths.clear();
        for (const NoteInfo &note : m_index ? m_index->notesIn({}) : QList<NoteInfo>())
            m_syncedPaths.insert(note.path);
        updateSyncPending();
        // The vault's settings may have come with it, its line width among them.
        Q_EMIT lineWidthChanged();
    });
    // A burst of changes to the types, as when they sync, reads them once.
    m_typesTimer.setSingleShot(true);
    m_typesTimer.setInterval(300);
    connect(&m_typesTimer, &QTimer::timeout, this, &VaultController::readTypes);
    connect(&m_typesWatcher, &QFileSystemWatcher::directoryChanged, &m_typesTimer,
            qOverload<>(&QTimer::start));
    connect(&m_typesWatcher, &QFileSystemWatcher::fileChanged, &m_typesTimer,
            qOverload<>(&QTimer::start));
    // A sync that stops before it starts, as without its key, sets the starters aside too.
    connect(&m_sync, &SyncController::changed, this, [this] {
        if (!m_sync.syncing() && !m_sync.problem().isEmpty()) {
            restoreSetAsideTypes(true);
            seedTypes();
        }
    });
    // Saving changes the list's order and titles; a burst of saves reloads it once.
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(800);
    connect(&m_reloadTimer, &QTimer::timeout, this, &VaultController::reloadDue);
    m_notes.setOrder(settings.noteSort());
    connect(&m_notes, &NoteListModel::scopeChanged, this, &VaultController::applyNoteSort);
    connect(&settings, &Settings::noteSortChanged, this, [this] {
        applyNoteSort();
        m_tagNotes.setOrder(m_settings.noteSort());
    });
    m_tasks.setView(settings.tasksView());
    // A tag's view lists all its open to-dos, whatever Tasks is set to show.
    m_tagTasks.setView(u"all"_s);
    m_tagTasks.setTagOnly(true);
    // The note list's search finds to-dos as well as notes.
    m_searchTasks.setSearchOnly(true);
    const auto searchToDos = [this] { m_searchTasks.setQuery(m_notes.scopedSearch()); };
    connect(&m_notes, &NoteListModel::queryChanged, this, searchToDos);
    connect(&m_notes, &NoteListModel::scopeChanged, this, searchToDos);
    m_tagNotes.setOrder(settings.noteSort());
    connect(&m_tasks, &TaskModel::filterChanged, this,
            [this] { m_settings.setTasksView(m_tasks.view()); });
    connect(&settings, &Settings::tasksViewChanged, this,
            [this] { m_tasks.setView(m_settings.tasksView()); });
    m_tasks.setSort(settings.tasksSort(), settings.tasksSortDescending());
    connect(&settings, &Settings::tasksSortChanged, this,
            [this] { m_tasks.setSort(m_settings.tasksSort(), m_settings.tasksSortDescending()); });
    // Jot keeps running for days in the tray, so the trash is looked at more than at opening.
    m_expireTimer.setInterval(std::chrono::hours(6));
    connect(&m_expireTimer, &QTimer::timeout, this, &VaultController::expireTrash);
    m_expireTimer.start();
    connect(&settings, &Settings::trashChanged, this, &VaultController::expireTrash);
    connect(&settings, &Settings::trashChanged, this, &VaultController::updateTrashHits);
    connect(&m_notes, &NoteListModel::queryChanged, this, &VaultController::updateTrashHits);
    connect(&m_notes, &NoteListModel::scopeChanged, this, &VaultController::updateTrashHits);
}

VaultController::~VaultController()
{
    saveNow();
    // An import under way finishes, so its files are whole; what it did goes unsaid.
    if (m_joplinThread)
        m_joplinThread->wait();
    if (m_todoistThread)
        m_todoistThread->wait();
    if (s_instance == this)
        s_instance = nullptr;
}

VaultController *VaultController::instance()
{
    return s_instance;
}

void VaultController::setInstance(VaultController *controller)
{
    s_instance = controller;
}

VaultController *VaultController::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool VaultController::openLast()
{
    const QString path = m_settings.vaultPath();
    return !path.isEmpty() && QFileInfo(path).isDir() && openPath(path);
}

bool VaultController::openFolder(const QUrl &folder)
{
    return openPath(folder.toLocalFile());
}

bool VaultController::openPath(const QString &path)
{
    if (!readyToLeave([this, path] { openPath(path); }))
        return false;
    // Closing drops the note shown, so edits that cannot be written keep this vault open.
    saveNow();
    if (m_unsaved) {
        fail(tr("The note shown could not be saved, so the folder was not changed."));
        return false;
    }
    QString error;
    const std::optional<Vault> created = Vault::create(QDir(path).absolutePath(), &error);
    if (!created) {
        fail(error);
        return false;
    }
    auto vault = std::make_unique<Vault>(*created);
    auto index = std::make_unique<VaultIndex>(*vault, m_indexPath);
    if (!index->open(&error)) {
        fail(tr("Could not open the index for %1: %2").arg(path, error));
        return false;
    }

    close();
    m_vault = std::move(vault);
    m_index = std::move(index);
    m_vault->removeEmptyAttachmentFolders();
    m_index->refresh();
    m_watcher = std::make_unique<VaultWatcher>(*m_vault);
    connect(m_watcher.get(), &VaultWatcher::changed, this, &VaultController::notesChangedOnDisk);
    connect(m_watcher.get(), &VaultWatcher::foldersChanged, this, &VaultController::reloadModels);
    connect(m_watcher.get(), &VaultWatcher::ignoreChanged, this, &VaultController::readIgnoreAgain);
    m_watcher->start();
    m_settings.setVaultPath(m_vault->root());
    // Named for the computer, to read, and by an id of its own, as two can share a name.
    QString computer = QSysInfo::machineHostName();
    computer.replace(QRegularExpression(u"[^\\w.-]"_s), u"-"_s);
    m_stats = std::make_unique<WritingStats>(m_vault->absolute(u".jot/stats"_s),
                                             (computer.isEmpty() ? u"computer"_s : computer) +
                                                 u'-' + m_settings.computerId());
    Q_EMIT statsChanged();
    qCInfo(lcVault) << "opened" << m_vault->root() << "with" << m_index->noteCount() << "notes";

    if (!m_error.isEmpty()) {
        m_error.clear();
        Q_EMIT errorChanged();
    }
    reloadModels();
    Q_EMIT openChanged();
    Q_EMIT foldedSidebarChanged();
    Q_EMIT recentSearchesChanged();
    // Typing still waiting for Save stays out of the sync.
    m_sync.setVault(m_vault->root(), [this] {
        if (m_settings.autosave())
            saveNow();
        // The starter types give way to those another computer already has, which come in
        // with the first sync; seedTypes() puts them back after it when none do.
        if (m_vault && m_sync.firstSync() && m_setAsideTypes.isEmpty()) {
            m_setAsideTypes = NoteTypes::removeUntouchedStarters(m_vault->root());
            m_keptTypes = NoteTypes::fileIds(m_vault->root());
        }
    });
    // The notes as the vault opens, for what changes before its first sync here.
    m_syncedPaths.clear();
    for (const NoteInfo &note : m_index->notesIn({}))
        m_syncedPaths.insert(note.path);
    updateSyncPending();
    // A vault that syncs is given starter types only after a sync shows it has none of its own.
    if (!m_sync.configured())
        seedTypes();
    readTypes();
    expireTrash();
    reloadTrash();
    return true;
}

void VaultController::close()
{
    saveNow();
    // Starters set aside for this vault's first sync belong to it, not the next one opened.
    m_setAsideTypes.clear();
    m_keptTypes.clear();
    m_frontMatterKeys.reset();
    m_sync.setVault({}, {});
    m_syncedPaths.clear();
    // Clears the editor and any problem with the note, which belonged to this vault.
    m_current.clear();
    readCurrent();
    m_watcher.reset();
    m_index.reset();
    m_vault.reset();
    readTypes();
    m_historyKept.clear();
    m_undo.clear();
    m_redo.clear();
    Q_EMIT historyChanged();
    m_trail.clear();
    Q_EMIT trailChanged();
    m_tabs.clear();
    m_tabIndex = -1;
    Q_EMIT tabsChanged();
    m_stats.reset();
    Q_EMIT statsChanged();
    reloadTrash();
}

void VaultController::fail(const QString &error)
{
    qCWarning(lcVault) << "could not open the vault:" << error;
    m_error = error;
    Q_EMIT errorChanged();
}

void VaultController::notesChangedOnDisk(const QStringList &paths)
{
    // The title comes from the index, which only takes the change below, after the note is read.
    const QString title = currentTitle();
    if (paths.contains(m_current)) {
        if (m_unsaved) {
            QString error;
            if (const std::optional<QString> theirs =
                    notefile::read(m_vault->absolute(m_current), &error))
                takeOutsideEdit(*theirs);
        } else {
            // Unchanged, as when touched or written again as it was, it stays as it is shown,
            // a search in it open.
            QString error;
            const std::optional<QString> theirs =
                notefile::read(m_vault->absolute(m_current), &error);
            if (!theirs || *theirs != m_savedText)
                readCurrent();
        }
    }
    m_index->update(paths);
    if (currentTitle() != title)
        Q_EMIT currentTitleChanged();
    reloadModels();
    // Other notes changing is what changes what links here; saving this one does not.
    m_backlinks.reload(m_vault.get(), m_index.get(), m_current);
}

void VaultController::takeOutsideEdit(const QString &theirs)
{
    const std::optional<QString> merged = mergeText(m_savedText, m_currentText, theirs);
    if (!merged) {
        keepConflict(theirs);
        return;
    }
    qCInfo(lcVault) << m_current << "changed on disk while being edited; merged the two";
    m_savedText = theirs;
    if (*merged == theirs) {
        // The file holds everything typed already.
        m_saveTimer.stop();
        m_currentText = theirs;
        setUnsaved(false);
    } else {
        m_currentText = *merged;
        saveSoon();
    }
    Q_EMIT currentChanged();
}

void VaultController::keepConflict(const QString &theirs)
{
    QString stem = Vault::titleFromPath(m_current);
    if (Vault::isDataFile(m_current))
        stem.truncate(stem.lastIndexOf(u'.'));
    const QString folder = m_current.contains(u'/') ? m_current.section(u'/', 0, -2) : QString();
    const QString title =
        tr("%1 (conflict %2)")
            .arg(stem, QDateTime::currentDateTime().toString(u"yyyy-MM-dd HHmm"_s));
    const QString path = m_vault->freePathLike(m_current, folder, title);
    QString error;
    if (notefile::write(m_vault->absolute(path), theirs, &error))
        qCWarning(lcVault) << m_current
                           << "changed on disk while being edited; kept the other "
                              "version as"
                           << path;
    else
        qCWarning(lcVault) << "could not keep the other version of" << m_current << error;
}

void VaultController::setUnsaved(bool unsaved)
{
    if (m_unsaved == unsaved)
        return;
    m_unsaved = unsaved;
    Q_EMIT unsavedChanged();
}

void VaultController::setProblem(const QString &problem)
{
    if (m_problem == problem)
        return;
    m_problem = problem;
    Q_EMIT problemChanged();
}

void VaultController::edit(const QString &edited)
{
    if (!m_vault || m_current.isEmpty())
        return;
    // The editor gives plain \n lines and drops a byte order mark; the file keeps its own.
    QString text = edited;
    text.replace(u"\r\n"_s, u"\n"_s);
    const QString before =
        m_byteOrderMark ? m_currentText.sliced(m_currentText.startsWith(QChar(0xfeff)) ? 1 : 0)
                        : m_currentText;
    text = keepLineEndings(before, text);
    if (m_byteOrderMark && !text.startsWith(QChar(0xfeff)))
        text.prepend(QChar(0xfeff));
    if (text == m_currentText)
        return;
    m_currentText = text;
    setUnsaved(true);
    saveSoon();
}

void VaultController::saveSoon()
{
    if (m_settings.autosave())
        m_saveTimer.start();
}

void VaultController::discardChanges()
{
    m_saveTimer.stop();
    if (!m_unsaved)
        return;
    m_currentText = m_savedText;
    setUnsaved(false);
    setProblem({});
    Q_EMIT currentChanged();
}

bool VaultController::asksBeforeLeaving() const
{
    return m_unsaved && !m_settings.autosave() && m_vault && !m_current.isEmpty();
}

bool VaultController::readyToLeave(std::function<void()> retry)
{
    if (!asksBeforeLeaving())
        return true;
    m_afterLeaving = std::move(retry);
    Q_EMIT leavingUnsaved();
    return false;
}

void VaultController::answerLeaving(const QString &answer)
{
    std::function<void()> then = std::exchange(m_afterLeaving, {});
    if (answer == u"save")
        saveNow();
    else if (answer == u"discard")
        discardChanges();
    // A save that failed keeps the note shown, as staying does.
    if (answer == u"stay" || m_unsaved || !then)
        return;
    then();
}

void VaultController::moved(const QString &from, const QString &to)
{
    m_trail.moved(from, to);
    const QStringList before = m_tabs;
    for (QString &tab : m_tabs) {
        if (tab == from)
            tab = to;
        else if (tab.startsWith(from + u'/'))
            tab = to + tab.mid(from.size());
    }
    if (m_tabs != before)
        Q_EMIT tabsChanged();
}

int VaultController::wordsToday() const
{
    return m_stats ? m_stats->wordsOn(m_today.isValid() ? m_today : QDate::currentDate()) : 0;
}

int VaultController::streak() const
{
    return m_stats ? m_stats->streak(m_today.isValid() ? m_today : QDate::currentDate(),
                                     m_settings.dailyWordGoal())
                   : 0;
}

void VaultController::followCurrentInTabs()
{
    const QStringList before = m_tabs;
    const int beforeIndex = m_tabIndex;
    // The note shown goes in its own tab, or else in the tab shown, in its place: as when it
    // was opened there, or renamed or moved, which leaves that tab's old path gone.
    if (!m_current.isEmpty() && !m_tabs.contains(m_current) && m_tabIndex >= 0)
        m_tabs[m_tabIndex] = m_current;
    // Where the tab shown was, should its note have gone, as to the trash.
    int gone = -1;
    if (m_vault) {
        const QString shown = m_tabIndex >= 0 ? m_tabs.at(m_tabIndex) : QString();
        const int at = m_tabIndex;
        m_tabs.removeIf([this](const QString &path) {
            return path != m_current && !QFileInfo::exists(m_vault->absolute(path));
        });
        m_tabIndex = int(m_tabs.indexOf(shown));
        if (at >= 0 && m_tabIndex < 0 && m_current.isEmpty())
            gone = at;
    }
    if (!m_current.isEmpty()) {
        if (const qsizetype open = m_tabs.indexOf(m_current); open >= 0) {
            m_tabIndex = int(open);
        } else {
            m_tabs.append(m_current);
            m_tabIndex = int(m_tabs.size()) - 1;
        }
    }
    // With the note shown gone and others open, the tab after it shows, or the one before, as
    // when a tab is closed; once this change is done, as showing a note changes it again.
    if (gone >= 0 && !m_tabs.isEmpty()) {
        const QString next = m_tabs.at(std::min<qsizetype>(gone, m_tabs.size() - 1));
        QMetaObject::invokeMethod(
            this, [this, next] { selectTab(int(m_tabs.indexOf(next))); }, Qt::QueuedConnection);
    } else if (m_tabIndex < 0 && !m_tabs.isEmpty() && !m_current.isEmpty()) {
        m_tabIndex = 0;
    }
    if (m_tabs != before || m_tabIndex != beforeIndex)
        Q_EMIT tabsChanged();
}

void VaultController::openInNewTab(const QString &path)
{
    if (!m_vault || path.isEmpty())
        return;
    if (const qsizetype open = m_tabs.indexOf(path); open >= 0) {
        selectTab(int(open));
        return;
    }
    if (!readyToLeave([this, path] { openInNewTab(path); }))
        return;
    m_tabs.insert(m_tabIndex + 1, path);
    ++m_tabIndex;
    setCurrent(path);
    Q_EMIT tabsChanged();
}

void VaultController::selectTab(int index)
{
    if (index < 0 || index >= m_tabs.size())
        return;
    const QString path = m_tabs.at(index);
    if (m_vault && !QFileInfo::exists(m_vault->absolute(path))) {
        closeTab(index);
        return;
    }
    setCurrent(path);
}

void VaultController::closeTab(int index)
{
    if (index < 0 || index >= m_tabs.size())
        return;
    if (index != m_tabIndex) {
        m_tabs.removeAt(index);
        if (index < m_tabIndex)
            --m_tabIndex;
        Q_EMIT tabsChanged();
        return;
    }
    if (!readyToLeave([this, index] { closeTab(index); }))
        return;
    const QString next = index + 1 < m_tabs.size() ? m_tabs.at(index + 1)
                         : index > 0               ? m_tabs.at(index - 1)
                                                   : QString();
    m_tabs.removeAt(index);
    m_tabIndex = next.isEmpty() ? -1 : int(m_tabs.indexOf(next));
    Q_EMIT tabsChanged();
    setCurrent(next);
}

void VaultController::closeOtherTabs(int index)
{
    if (index < 0 || index >= m_tabs.size() || m_tabs.size() < 2)
        return;
    // Leaving the note shown asks first, as closing its tab does.
    if (index != m_tabIndex && !readyToLeave([this, index] { closeOtherTabs(index); }))
        return;
    const QString kept = m_tabs.at(index);
    const bool moving = index != m_tabIndex;
    m_tabs = {kept};
    m_tabIndex = 0;
    Q_EMIT tabsChanged();
    if (moving)
        setCurrent(kept);
}

void VaultController::closeTabsAfter(int index)
{
    if (index < 0 || index + 1 >= m_tabs.size())
        return;
    const bool moving = m_tabIndex > index;
    if (moving && !readyToLeave([this, index] { closeTabsAfter(index); }))
        return;
    m_tabs.resize(index + 1);
    if (moving)
        m_tabIndex = index;
    Q_EMIT tabsChanged();
    if (moving)
        setCurrent(m_tabs.at(index));
}

void VaultController::stepTab(int by)
{
    if (m_tabs.size() < 2)
        return;
    const int count = int(m_tabs.size());
    selectTab(((m_tabIndex + by) % count + count) % count);
}

void VaultController::quit()
{
    if (readyToLeave([this] { quit(); }))
        QCoreApplication::quit();
}

void VaultController::saveNow()
{
    m_saveTimer.stop();
    if (!m_unsaved || !m_vault || m_current.isEmpty())
        return;
    if (!m_vault->writable()) {
        qCWarning(lcVault) << "not saving" << m_current << "in a vault from a newer Jot";
        return;
    }
    keepHistory(m_current, m_savedText);
    QString error;
    if (m_watcher)
        m_watcher->expectWrite(m_current, m_currentText);
    if (!notefile::write(m_vault->absolute(m_current), m_currentText, &error)) {
        qCWarning(lcVault) << "could not save" << m_current << error;
        setProblem(tr("Not saved: %1. Trying again.").arg(error));
        // Tried again until it works, typing or not.
        m_saveTimer.start(5000);
        return;
    }
    m_saveTimer.setInterval(m_saveDelay);
    if (m_stats && !Vault::isDataFile(m_current)) {
        const int words = countText(splitFrontMatter(m_currentText).body).words -
                          countText(splitFrontMatter(m_savedText).body).words;
        if (!m_stats->add(m_today.isValid() ? m_today : QDate::currentDate(), words, &error))
            qCWarning(lcVault) << "could not count the words written:" << error;
        if (words != 0)
            Q_EMIT statsChanged();
    }
    m_savedText = m_currentText;
    setUnsaved(false);
    setProblem({});
    const QString title = currentTitle();
    const std::optional<NoteInfo> before = m_index->note(m_current);
    m_index->update({m_current});
    if (currentTitle() != title)
        Q_EMIT currentTitleChanged();
    // A note already listed changes only its own rows, and the tags when its own changed.
    const std::optional<NoteInfo> after = m_index->note(m_current);
    if (before && after)
        scheduleNoteReload(m_current, before->tags != after->tags);
    else
        scheduleModelReload();
}

void VaultController::keepHistory(const QString &path, const QString &before, bool now)
{
    const QDateTime time = QDateTime::currentDateTime();
    const auto kept = m_historyKept.constFind(path);
    if (!now && kept != m_historyKept.cend() && kept->msecsTo(time) < m_historyInterval)
        return;
    const QFileInfo file(m_vault->absolute(path));
    QString error;
    if (!NoteHistory(*m_vault).keep(path, before, file.exists() ? file.lastModified() : time,
                                    &error)) {
        qCWarning(lcVault) << "could not keep a version of" << path << error;
        return;
    }
    NoteHistory(*m_vault).prune(path, time);
    m_historyKept.insert(path, time);
}

void VaultController::forgetHistoryKept(const QString &path)
{
    m_historyKept.removeIf([&path](const auto &kept) {
        return kept.key() == path || kept.key().startsWith(path + u'/');
    });
}

QVariantList VaultController::historyOf(const QString &path) const
{
    QVariantList list;
    if (!m_vault)
        return list;
    const QList<NoteHistory::Version> versions = NoteHistory(*m_vault).versions(path);
    const QLocale locale;
    const QDate today = QDate::currentDate();
    // To the minute, or to the second beside a version from the same minute.
    const QString seconds = locale.timeFormat(QLocale::LongFormat).remove(u't').trimmed();
    const auto label = [&](const QDateTime &written, bool toTheSecond) {
        const QDate day = written.date();
        const QString date = day == today ? tr("Today")
                             : day == today.addDays(-1)
                                 ? tr("Yesterday")
                                 : locale.toString(day, QLocale::ShortFormat);
        const QString time = toTheSecond ? locale.toString(written.time(), seconds)
                                         : locale.toString(written.time(), QLocale::ShortFormat);
        return tr("%1, %2").arg(date, time);
    };
    for (qsizetype i = 0; i < versions.size(); ++i) {
        const QString shown = label(versions[i].written, false);
        const bool crowded =
            (i > 0 && label(versions[i - 1].written, false) == shown) ||
            (i + 1 < versions.size() && label(versions[i + 1].written, false) == shown);
        list.append(QVariantMap{{u"path"_s, versions[i].path},
                                {u"written"_s, versions[i].written},
                                {u"label"_s, crowded ? label(versions[i].written, true) : shown}});
    }
    return list;
}

QString VaultController::versionText(const QString &version) const
{
    if (!m_vault || QDir::cleanPath(version) != version ||
        !version.startsWith(Vault::historyFolderFor({})))
        return {};
    QString error;
    return notefile::read(m_vault->absolute(version), &error).value_or(QString());
}

QVariantMap VaultController::compareVersions(const QString &older, const QString &newer) const
{
    // Either side a version's path, or empty for the note as it is now.
    const auto textOf = [this](const QString &version) {
        return version.isEmpty() ? m_currentText : versionText(version);
    };
    const std::optional<QList<DiffLine>> lines = diffLines(textOf(older), textOf(newer));
    if (!lines)
        return {{u"error"_s, tr("The two are too long and different to compare.")}};
    QVariantList rows;
    int changes = 0;
    bool inChange = false;
    for (const DiffLine &line : *lines) {
        const bool same = line.kind == DiffLine::Kind::Same;
        if (!same && !inChange)
            ++changes;
        inChange = !same;
        rows.append(QVariantMap{{u"kind"_s, same                                   ? u"same"_s
                                            : line.kind == DiffLine::Kind::Removed ? u"removed"_s
                                                                                   : u"added"_s},
                                {u"text"_s, line.text}});
    }
    return {{u"lines"_s, rows}, {u"changes"_s, changes}};
}

bool VaultController::restoreVersion(const QString &version)
{
    if (!m_vault || m_current.isEmpty() || !m_vault->writable() ||
        QDir::cleanPath(version) != version ||
        !version.startsWith(Vault::historyFolderFor(m_current) + u'/'))
        return false;
    QString error;
    const std::optional<QString> text = notefile::read(m_vault->absolute(version), &error);
    if (!text) {
        qCWarning(lcVault) << "could not read" << version << error;
        return false;
    }
    return replaceCurrentText(*text);
}

bool VaultController::replaceCurrentText(const QString &text)
{
    if (!m_vault || !m_vault->writable())
        return false;
    saveNow();
    if (m_unsaved)
        return false;
    if (text == m_currentText)
        return true;
    // What is replaced becomes a version too, so this can be undone.
    keepHistory(m_current, m_currentText, true);
    const QString before = m_currentText;
    m_currentText = text;
    setUnsaved(true);
    saveNow();
    if (m_unsaved) {
        // Not written, so the note stays as it is on disk rather than retrying the restore.
        m_saveTimer.stop();
        m_currentText = before;
        setUnsaved(false);
        setProblem({});
        return false;
    }
    Q_EMIT currentChanged();
    reloadModels();
    return true;
}

QVariantList VaultController::currentConflicts() const
{
    if (!m_vault || m_current.isEmpty())
        return {};
    const QString folder = m_current.contains(u'/') ? m_current.section(u'/', 0, -2) : QString();
    QStringList siblings;
    for (const QString &name : QDir(m_vault->absolute(folder)).entryList(QDir::Files))
        siblings.append(folder.isEmpty() ? name : folder + u'/' + name);
    QVariantList copies;
    const QLocale locale;
    for (const QString &path : conflictCopiesOf(m_current, siblings)) {
        const std::optional<ConflictCopy> copy = readConflictCopy(path);
        copies.append(QVariantMap{
            {u"path"_s, path},
            {u"from"_s, copy->from},
            {u"when"_s, copy->when.isValid()
                            ? locale.toString(copy->when, u"MMMM d, "_s) +
                                  locale.toString(copy->when.time(), QLocale::ShortFormat)
                            : QString()}});
    }
    return copies;
}

QVariantMap VaultController::compareWith(const QString &copy) const
{
    if (!m_vault || readConflictCopy(copy).value_or(ConflictCopy{}).original != m_current)
        return {};
    QString error;
    const std::optional<QString> theirs = notefile::read(m_vault->absolute(copy), &error);
    if (!theirs)
        return {{u"error"_s, error}};
    const std::optional<QList<DiffLine>> lines = diffLines(m_currentText, *theirs);
    if (!lines)
        return {{u"error"_s, tr("The two are too long and different to show side by side.")}};
    // Lines taken out and put in at the same place sit side by side as one change.
    QVariantList rows;
    QStringList removed;
    QStringList added;
    const auto flush = [&] {
        for (qsizetype i = 0; i < std::max(removed.size(), added.size()); ++i) {
            const bool mine = i < removed.size();
            const bool other = i < added.size();
            rows.append(QVariantMap{{u"mine"_s, mine ? removed.at(i) : QString()},
                                    {u"theirs"_s, other ? added.at(i) : QString()},
                                    {u"change"_s, mine && other ? u"changed"_s
                                                  : mine        ? u"mine"_s
                                                                : u"theirs"_s}});
        }
        removed.clear();
        added.clear();
    };
    int differences = 0;
    for (const DiffLine &line : *lines) {
        if (line.kind == DiffLine::Kind::Same) {
            flush();
            rows.append(QVariantMap{
                {u"mine"_s, line.text}, {u"theirs"_s, line.text}, {u"change"_s, u"same"_s}});
            continue;
        }
        if (removed.isEmpty() && added.isEmpty())
            ++differences;
        (line.kind == DiffLine::Kind::Removed ? removed : added).append(line.text);
    }
    flush();
    return {{u"rows"_s, rows}, {u"differences"_s, differences}};
}

bool VaultController::keepThisVersion(const QString &copy)
{
    if (!m_vault || !m_vault->writable() ||
        readConflictCopy(copy).value_or(ConflictCopy{}).original != m_current)
        return false;
    const bool trashed = trashNote(copy, true);
    Q_EMIT currentConflictsChanged();
    return trashed;
}

bool VaultController::useOtherVersion(const QString &copy)
{
    if (!m_vault || !m_vault->writable() ||
        readConflictCopy(copy).value_or(ConflictCopy{}).original != m_current)
        return false;
    QString error;
    const std::optional<QString> theirs = notefile::read(m_vault->absolute(copy), &error);
    if (!theirs || !replaceCurrentText(*theirs))
        return false;
    trashNote(copy, true);
    Q_EMIT currentConflictsChanged();
    return true;
}

void VaultController::scheduleModelReload()
{
    m_reloadAll = true;
    m_reloadTimer.start();
}

void VaultController::scheduleNoteReload(const QString &path, bool tagsChanged)
{
    m_savedNotes.insert(path);
    m_savedTags = m_savedTags || tagsChanged;
    m_reloadTimer.start();
}

void VaultController::reloadDue()
{
    const bool all = m_reloadAll || !m_index;
    m_reloadAll = false;
    if (all) {
        m_savedNotes.clear();
        m_savedTags = false;
        reloadModels();
    } else {
        reloadSavedNotes();
    }
}

void VaultController::reloadSavedNotes()
{
    const QSet<QString> saved = std::exchange(m_savedNotes, {});
    const bool tags = std::exchange(m_savedTags, false);
    // A save is a change for the next sync, as any is.
    m_sync.localChanged();
    updateSyncPending();
    if (tags) {
        m_tagTree.reload(m_index->tagCounts());
        if (!m_shownTag.isEmpty())
            m_tagNotes.reload(m_index.get());
    }
    // Titles and the order by last change, row by row.
    for (const QString &path : saved)
        m_notes.reloadNote(m_index.get(), path);
    if (!m_shownTag.isEmpty() && !tags)
        m_tagNotes.reload(m_index.get());
    // Rarely open while typing, so taken in when next asked for.
    m_switcher.reloadLater(m_index.get());
    m_linkSuggestions.reloadLater(m_index.get());
    for (const QString &path : saved) {
        m_tasks.reloadNote(m_index.get(), path);
        m_tagTasks.reloadNote(m_index.get(), path);
        m_searchTasks.reloadNote(m_index.get(), path);
    }
    refreshTarget();
    // A saved link can claim an attachment the broom offers.
    m_attachmentsTimer.start();
    Q_EMIT notesChanged();
}

QString VaultController::newNote(const QString &title)
{
    if (!m_vault || !readyToLeave([this, title] { newNote(title); }))
        return {};
    saveNow();
    // In the notebook shown; a tag or "All notes" puts it at the top of the vault.
    const QString folder = m_notes.tag().isEmpty() ? m_notes.notebook() : QString();
    QString error;
    const std::optional<QString> path = m_vault->createNote(
        folder, title.isEmpty() ? tr("Untitled") : title, QDateTime::currentDateTimeUtc(), &error);
    if (!path) {
        qCWarning(lcVault) << "could not make a note:" << error;
        return {};
    }
    m_index->update({*path});
    reloadModels();
    setCurrent(*path);
    return *path;
}

QVariantList VaultController::templates() const
{
    QVariantList found;
    if (!m_index || !m_vault)
        return found;
    for (const NoteInfo &note : m_index->notesIn(jot::templatesFolder(*m_vault))) {
        if (Vault::isDataFile(note.path))
            continue;
        // Read once for each version of the file, as the editor asks each time `/` is typed.
        QString slash;
        if (const auto known = m_templateSlash.constFind(note.path);
            known != m_templateSlash.cend() && known->first == note.modified) {
            slash = known->second;
        } else {
            QString error;
            const std::optional<QString> text =
                notefile::read(m_vault->absolute(note.path), &error);
            slash = text ? readFrontMatter(splitFrontMatter(*text).frontMatter)
                               .value(u"slash"_s)
                               .toString()
                               .trimmed()
                         : QString();
            m_templateSlash.insert(note.path, {note.modified, slash});
        }
        found << QVariantMap{{u"path"_s, note.path}, {u"title"_s, note.title}, {u"slash"_s, slash}};
    }
    std::ranges::sort(found, [](const QVariant &a, const QVariant &b) {
        return a.toMap()
                   .value(u"title"_s)
                   .toString()
                   .localeAwareCompare(b.toMap().value(u"title"_s).toString()) < 0;
    });
    return found;
}

QString VaultController::templateBody(const QString &path) const
{
    if (!m_vault)
        return {};
    QString error;
    const std::optional<QString> pattern = notefile::read(m_vault->absolute(path), &error);
    if (!pattern)
        return {};
    const QString filled = fillTemplate(*pattern, currentTitle(), QDateTime::currentDateTime());
    // As written, but for the line breaks at its ends.
    QString body = splitFrontMatter(filled).body.toString();
    while (body.startsWith(u'\n') || body.startsWith(u'\r'))
        body.remove(0, 1);
    while (body.endsWith(u'\n') || body.endsWith(u'\r'))
        body.chop(1);
    return body;
}

QString VaultController::dailyNoteLink() const
{
    if (!m_vault || m_current.isEmpty())
        return {};
    const QDate today = m_today.isValid() ? m_today : QDate::currentDate();
    const QString path = dailyNotePath(*m_vault, today);
    return u"[%1](%2)"_s.arg(Vault::titleFromPath(path), Vault::linkTarget(m_current, path));
}

QString VaultController::templatesFolder() const
{
    return m_vault ? jot::templatesFolder(*m_vault) : QString();
}

QString VaultController::newNoteFromTemplate(const QString &path)
{
    if (!m_vault || !readyToLeave([this, path] { newNoteFromTemplate(path); }))
        return {};
    QString error;
    const std::optional<QString> pattern = notefile::read(m_vault->absolute(path), &error);
    if (!pattern) {
        setProblem(tr("Could not read the template: %1").arg(error));
        return {};
    }
    saveNow();
    const QString folder = m_notes.tag().isEmpty() ? m_notes.notebook() : QString();
    const QDateTime now = QDateTime::currentDateTime();
    const std::optional<QString> made =
        m_vault->createNote(folder, tr("Untitled"), now.toUTC(), &error);
    std::optional<QString> text =
        made ? notefile::read(m_vault->absolute(*made), &error) : std::nullopt;
    if (!made || !text ||
        !notefile::write(
            m_vault->absolute(*made),
            noteFromTemplate(*text, fillTemplate(*pattern, Vault::titleFromPath(*made), now)),
            &error)) {
        qCWarning(lcVault) << "could not make a note from" << path << error;
        setProblem(tr("Could not make a note from the template: %1").arg(error));
        return {};
    }
    m_index->update({*made});
    reloadModels();
    setCurrent(*made);
    return *made;
}

QString VaultController::openDailyNote()
{
    if (!m_vault || !readyToLeave([this] { openDailyNote(); }))
        return {};
    const QDate today = m_today.isValid() ? m_today : QDate::currentDate();
    const QString path = dailyNotePath(*m_vault, today);
    if (!QFileInfo::exists(m_vault->absolute(path))) {
        saveNow();
        QString error;
        if (!makeDailyNote(*m_vault, today, QDateTime(today, QTime::currentTime()), &error)) {
            qCWarning(lcVault) << "could not make the daily note" << path << error;
            setProblem(tr("Could not make today's note: %1").arg(error));
            return {};
        }
        m_index->update({path});
        if (m_watcher)
            m_watcher->start();
        reloadModels();
    }
    setCurrent(path);
    return path;
}

QStringList VaultController::foldedSidebar() const
{
    return m_vault ? m_settings.foldedSidebar(m_vault->root()) : QStringList();
}

void VaultController::setFoldedSidebar(const QStringList &sections)
{
    if (!m_vault || sections == foldedSidebar())
        return;
    m_settings.setFoldedSidebar(m_vault->root(), sections);
    Q_EMIT foldedSidebarChanged();
}

QStringList VaultController::recentSearches() const
{
    return m_vault ? m_settings.recentSearches(m_vault->root()) : QStringList();
}

void VaultController::rememberSearch(const QString &search)
{
    constexpr qsizetype kRecentSearches = 8;
    const QString kept = search.trimmed();
    if (!m_vault || kept.isEmpty())
        return;
    QStringList searches = recentSearches();
    searches.removeAll(kept);
    searches.prepend(kept);
    m_settings.setRecentSearches(m_vault->root(), searches.mid(0, kRecentSearches));
    Q_EMIT recentSearchesChanged();
}

void VaultController::forgetSearches()
{
    if (!m_vault || recentSearches().isEmpty())
        return;
    m_settings.setRecentSearches(m_vault->root(), {});
    Q_EMIT recentSearchesChanged();
}

bool VaultController::openLinkedVault(const QString &path)
{
    // A link never makes a vault of a folder, nor changes which is used, unless it is one.
    if (!QFileInfo(QDir(path).filePath(u".jot/vault.yaml"_s)).isFile()) {
        setProblem(tr("A link asked to open %1, which is no Jot vault.").arg(path));
        return false;
    }
    return openPath(path);
}

QString VaultController::notePathFor(const QString &note) const
{
    if (!m_index || note.trimmed().isEmpty())
        return {};
    // Read as a link written at the vault's top: a path, then a name, then an alias.
    const QString target = Vault::escapeLinkPath(note.trimmed());
    for (const QString &raw : {u'/' + target, target}) {
        if (const QString path = m_index->resolve(raw, {}); Vault::isListed(path))
            return path;
    }
    return {};
}

bool VaultController::isDailyNote(const QString &path) const
{
    if (!m_vault)
        return false;
    const QString folder = dailyFolder(*m_vault);
    if (!path.startsWith(folder + u'/') || !path.endsWith(u".md"_s))
        return false;
    const QString name = path.sliced(folder.size() + 1).chopped(3);
    return !name.contains(u'/') && QDate::fromString(name, Qt::ISODate).isValid();
}

bool VaultController::openNextDailyNote(int step)
{
    if (!m_vault || !m_index || !isDailyNote(m_current))
        return false;
    QStringList days;
    for (const NoteInfo &note : m_index->notesIn(dailyFolder(*m_vault))) {
        if (isDailyNote(note.path))
            days.append(note.path);
    }
    // Named by their days, they sort in order.
    std::ranges::sort(days);
    const qsizetype at = days.indexOf(m_current);
    const qsizetype next = at + (step < 0 ? -1 : 1);
    if (at < 0 || next < 0 || next >= days.size())
        return false;
    setCurrent(days.at(next));
    return true;
}

QVariantList VaultController::daySuggestions(const QString &typed) const
{
    QVariantList found;
    if (!m_vault)
        return found;
    const QDate today = m_today.isValid() ? m_today : QDate::currentDate();
    const QString words = typed.trimmed().toLower();
    const auto offer = [&](const QDate &day, const QString &detail) {
        const QString path = dailyNotePath(*m_vault, day);
        for (const QVariant &each : std::as_const(found)) {
            if (each.toMap().value(u"path"_s) == path)
                return;
        }
        found.append(QVariantMap{
            {u"text"_s, Vault::titleFromPath(path)}, {u"detail"_s, detail}, {u"path"_s, path}});
    };
    // The words a link's target starts with, as Today and Tomorrow, before a whole day is said.
    const std::pair<QString, int> named[] = {
        {tr("today"), 0}, {tr("tomorrow"), 1}, {tr("yesterday"), -1}};
    for (const auto &[name, days] : named) {
        if ((words.isEmpty() && days >= 0) || (!words.isEmpty() && name.startsWith(words)))
            offer(today.addDays(days), name.first(1).toUpper() + name.mid(1));
    }
    if (!words.isEmpty()) {
        const QString day = dueNamedAlone(words, QDateTime(today, QTime(12, 0)));
        if (const QDate date = QDate::fromString(day.left(10), Qt::ISODate); date.isValid())
            offer(date, typed.trimmed());
    }
    return found;
}

QVariantList VaultController::exportFormats()
{
    QVariantList formats;
    for (const ExportFormat &format : jot::exportFormats())
        formats << QVariantMap{
            {u"id"_s, format.id}, {u"label"_s, format.label}, {u"extension"_s, format.extension}};
    return formats;
}

bool VaultController::pandocFound() const
{
    return !m_pandoc.isEmpty() ? QFileInfo(m_pandoc).isExecutable()
                               : !QStandardPaths::findExecutable(u"pandoc"_s).isEmpty();
}

QString VaultController::pdfPackagesHint()
{
    return tr("Install pandoc-pdf on Fedora, texlive-latex-recommended and texlive-latex-extra on "
              "Debian and Ubuntu, or texlive-latexextra and texlive-fontsrecommended on Arch. "
              "Typst or WeasyPrint work too, and need no TeX packages.");
}

QStringList VaultController::pdfEnginesFound() const
{
    if (m_pdfEngines)
        return *m_pdfEngines;
    QStringList found;
    for (const QString &engine : pdfEngines()) {
        if (!QStandardPaths::findExecutable(engine).isEmpty())
            found << engine;
    }
    return found;
}

void VaultController::exportNote(const QString &path, const QString &format, const QString &preset,
                                 const QUrl &to)
{
    const auto fail = [this](const QString &why) { Q_EMIT exported(false, why); };
    if (!m_vault || !pandocFound())
        return fail(tr("Export needs Pandoc, which is not installed."));
    const QStringList engines = format == u"pdf"_s ? pdfEnginesFound() : QStringList{QString()};
    if (engines.isEmpty())
        return fail(tr("PDFs need LaTeX, Typst or WeasyPrint, and none is installed. %1")
                        .arg(pdfPackagesHint()));
    if (path == m_current)
        saveNow();
    QString error;
    const std::optional<QString> note = notefile::read(m_vault->absolute(path), &error);
    if (!note)
        return fail(tr("Could not read the note: %1").arg(error));
    auto work = std::make_shared<QTemporaryDir>();
    if (!work->isValid())
        return fail(tr("Could not make a folder to export in."));
    // Pandoc reads the presets as files, not from inside Jot.
    for (const QString &name : QDir(u":/jot/export"_s).entryList(QDir::Files))
        QFile::copy(u":/jot/export/"_s + name, work->filePath(name));
    bool toc = false;
    const QString markdown = exportMarkdown(
        *note, [this, path](const QString &target) { return attachmentPathFrom(path, target); },
        &toc);
    const QString input = work->filePath(u"note.md"_s);
    if (!notefile::write(input, markdown, &error))
        return fail(tr("Could not write the note out for Pandoc: %1").arg(error));
    const QString output = to.toLocalFile();
    const QString title = titleOf(path);
    const QString resources = QFileInfo(m_vault->absolute(path)).path();
    const QString presets = work->path();
    runPandoc(
        [=](const QString &engine) {
            return pandocArguments(format, preset, input, output, title, toc, resources, presets,
                                   engine);
        },
        engines, work, output);
}

void VaultController::runPandoc(const std::function<QStringList(const QString &)> &arguments,
                                QStringList engines, const std::shared_ptr<QTemporaryDir> &work,
                                const QString &output)
{
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for (const QString &variable : pandocEnvironment())
        environment.insert(variable.section(u'=', 0, 0), variable.section(u'=', 1));
    process->setProcessEnvironment(environment);
    // TeX in paranoid mode still reads below the folder it runs in, so that is the throwaway one.
    process->setWorkingDirectory(work->path());
    connect(
        process, &QProcess::finished, this,
        [this, process, arguments, engines, work, output](int code, QProcess::ExitStatus status) {
            process->deleteLater();
            const QString said = QString::fromUtf8(process->readAll()).trimmed();
            if (status == QProcess::NormalExit && code == 0) {
                Q_EMIT exported(true, output);
                return;
            }
            qCWarning(lcVault) << "pandoc failed:" << said;
            const QString missing = missingTexFile(said);
            if (!missing.isEmpty()) {
                const auto other =
                    std::find_if(engines.cbegin() + 1, engines.cend(),
                                 [](const QString &engine) { return !isLatexEngine(engine); });
                if (other != engines.cend()) {
                    runPandoc(arguments, QStringList(other, engines.cend()), work, output);
                    return;
                }
                Q_EMIT exported(false, tr("LaTeX is missing %1, which Pandoc's PDFs need. %2")
                                           .arg(missing, pdfPackagesHint()));
                return;
            }
            Q_EMIT exported(false, said.isEmpty()
                                       ? tr("Pandoc stopped without saying why.")
                                       : tr("Pandoc said: %1").arg(said.section(u'\n', 0, 2)));
        });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        process->deleteLater();
        Q_EMIT exported(false, tr("Pandoc did not start: %1").arg(process->errorString()));
    });
    process->start(m_pandoc.isEmpty() ? u"pandoc"_s : m_pandoc, arguments(engines.first()));
}

QVariantList VaultController::dataKinds()
{
    QVariantList kinds;
    for (const auto &[kind, label] :
         {std::pair{u"json"_s, tr("JSON file")}, std::pair{u"csv"_s, tr("CSV file")},
          std::pair{u"tsv"_s, tr("TSV file")}, std::pair{u"yaml"_s, tr("YAML file")},
          std::pair{u"schema"_s, tr("Schema file")}})
        kinds << QVariantMap{{u"kind"_s, kind}, {u"label"_s, label}};
    return kinds;
}

QString VaultController::newFile(const QString &kind)
{
    if (!m_vault || !readyToLeave([this, kind] { newFile(kind); }))
        return {};
    saveNow();
    const QString folder = m_notes.tag().isEmpty() ? m_notes.notebook() : QString();
    QString error;
    const std::optional<QString> path =
        m_vault->createDataFile(folder, tr("Untitled"), kind, &error);
    if (!path) {
        qCWarning(lcVault) << "could not make a file:" << error;
        setProblem(tr("Could not make a file: %1").arg(error));
        return {};
    }
    m_index->update({*path});
    reloadModels();
    setCurrent(*path);
    return *path;
}

bool VaultController::takesSchema(const QString &path)
{
    return Vault::isDataFile(path) && !path.endsWith(u".schema.json"_s, Qt::CaseInsensitive);
}

QString VaultController::newSchemaFor(const QString &path)
{
    if (!m_vault || !takesSchema(path))
        return {};
    if (!m_vault->writable()) {
        setProblem(tr("This vault is from a newer Jot, so this one only reads it."));
        return {};
    }
    if (path == m_current)
        saveNow();
    QString error;
    const std::optional<QString> text = notefile::read(m_vault->absolute(path), &error);
    const QString kind = QFileInfo(path).suffix().toLower();
    const std::optional<QJsonValue> data = text ? dataAsJson(kind, *text) : std::nullopt;
    const std::optional<QString> schema = data ? schemaTextFor(kind, *text) : std::nullopt;
    if (!schema) {
        setProblem(tr("A schema is made from a file of records, which %1 is not.")
                       .arg(QFileInfo(path).fileName()));
        return {};
    }
    // Its own schema already, named by `$schema` or beside it, is the one to edit.
    if (const QString kept = schemaPathFor(m_vault->absolute(path), *data); !kept.isEmpty()) {
        setProblem(tr("%1 already has a schema, %2.")
                       .arg(QFileInfo(path).fileName(), QFileInfo(kept).fileName()));
        return {};
    }
    const QFileInfo file(path);
    const QString folder = file.path() == u"."_s ? QString() : file.path();
    const QString schemaPath = (folder.isEmpty() ? QString() : folder + u'/') +
                               file.completeBaseName() + u".schema.json"_s;
    if (!notefile::write(m_vault->absolute(schemaPath), *schema, &error)) {
        setProblem(tr("Could not make a schema: %1").arg(error));
        return {};
    }
    m_index->update({schemaPath});
    reloadModels();
    setCurrent(schemaPath);
    return schemaPath;
}

bool VaultController::renameCurrent(const QString &title)
{
    const QString wanted = title.trimmed();
    if (!m_vault || m_current.isEmpty() || wanted.isEmpty() || wanted == currentTitle())
        return false;
    saveNow();
    const QString fromPath = m_current;
    const QString fromText = m_currentText;
    const QString folder = m_current.contains(u'/') ? m_current.section(u'/', 0, -2) : QString();

    // A note with nothing in it yet, named "people.csv", becomes a CSV file. One with words in
    // it stays a note, so nothing it holds is lost.
    const QString typed = QFileInfo(wanted).suffix().toLower();
    if (!Vault::isDataFile(m_current) && Vault::kDataSuffixes.contains(typed)) {
        const NoteParts parts = splitFrontMatter(m_currentText);
        // Read line by line, as a comment or list the front matter reader skips is still kept.
        const QStringList lines = parts.frontMatter.toString().split(u'\n');
        const bool onlyMade = std::ranges::all_of(lines, [](const QString &line) {
            const QString kept = line.trimmed();
            return kept.isEmpty() || kept.startsWith(u"created:"_s) || kept.startsWith(u"title:"_s);
        });
        if (parts.body.trimmed().isEmpty() && onlyMade) {
            const QString base = Vault::fileNameFor(wanted.chopped(typed.size() + 1).trimmed());
            const QString to =
                m_vault->freePath(folder, base.isEmpty() ? tr("Untitled") : base, u'.' + typed);
            QString error;
            const auto expect = [this](const QString &path, const QString &text) {
                if (m_watcher)
                    m_watcher->expectWrite(path, text);
            };
            forgetHistoryKept(m_current);
            if (!renameNote(*m_vault, *m_index, m_current, to, &error, expect)) {
                qCWarning(lcVault) << "could not rename" << m_current << error;
                resyncAfterRename(m_current, to);
                setProblem(tr("Could not rename the note: %1").arg(error));
                return false;
            }
            moved(m_current, to);
            m_current = to;
            readCurrent();
            m_currentText = Vault::starterData(typed);
            // The note it was is not an earlier version of the data file.
            m_savedText.clear();
            setUnsaved(true);
            saveNow();
            m_index->update({m_current});
            reloadModels();
            Q_EMIT currentChanged();
            return true;
        }
    }

    // A data file keeps its kind: a name typed without the extension gets it back.
    const bool data = Vault::isDataFile(m_current);
    const QString suffix = data ? u'.' + QFileInfo(m_current).suffix() : u".md"_s;
    QString name = Vault::fileNameFor(wanted);
    if (data && name.endsWith(suffix, Qt::CaseInsensitive))
        name.chop(suffix.size());
    QString to = (folder.isEmpty() ? QString() : folder + u'/') + name + suffix;
    if (to.compare(m_current, Qt::CaseSensitive) != 0 && QFileInfo::exists(m_vault->absolute(to)))
        to = m_vault->freePathLike(m_current, folder, data ? name : wanted);

    QString error;
    if (to != m_current) {
        const auto expect = [this](const QString &path, const QString &text) {
            if (m_watcher)
                m_watcher->expectWrite(path, text);
        };
        forgetHistoryKept(m_current);
        if (!renameNote(*m_vault, *m_index, m_current, to, &error, expect)) {
            qCWarning(lcVault) << "could not rename" << m_current << error;
            resyncAfterRename(m_current, to);
            setProblem(tr("Could not rename the note: %1").arg(error));
            return false;
        }
        moved(m_current, to);
        m_current = to;
        readCurrent();
    }
    // The title key holds what the file name cannot; when the name can, it goes. A data file
    // has no front matter, so its name is all it has.
    if (!data) {
        const QString text = withTitleFor(m_currentText, to, wanted);
        if (text != m_currentText) {
            m_currentText = text;
            setUnsaved(true);
            saveNow();
            Q_EMIT currentChanged();
        }
    }
    m_index->update({m_current});
    reloadModels();
    Change change;
    change.kind = Change::Kind::Rename;
    change.location = fromPath;
    change.path = m_current;
    change.before = fromText;
    change.after = m_currentText;
    remember(change);
    return true;
}

bool VaultController::moveRenamed(Change &change, bool back, bool *stale)
{
    const QString from = back ? change.path : change.location;
    const QString to = back ? change.location : change.path;
    const QString was = back ? change.after : change.before;
    const QString now = back ? change.before : change.after;
    // Moved, gone or changed since, or its old name taken, it is not this change's to rename.
    QString ignored;
    *stale = !m_vault || !QFileInfo(m_vault->absolute(from)).isFile() ||
             (to != from && QFileInfo::exists(m_vault->absolute(to)));
    if (!*stale && from != m_current)
        *stale = notefile::read(m_vault->absolute(from), &ignored).value_or(QString()) != was;
    if (*stale) {
        setProblem(tr("%1 has moved or changed since, so it was left as it is.")
                       .arg(Vault::titleFromPath(from)));
        return false;
    }
    if (m_current != from)
        setCurrent(from);
    saveNow();
    if (to != from) {
        QString error;
        const auto expect = [this](const QString &path, const QString &text) {
            if (m_watcher)
                m_watcher->expectWrite(path, text);
        };
        forgetHistoryKept(from);
        if (!renameNote(*m_vault, *m_index, from, to, &error, expect)) {
            qCWarning(lcVault) << "could not rename" << from << error;
            resyncAfterRename(from, to);
            setProblem(tr("Could not rename the note: %1").arg(error));
            return false;
        }
        moved(from, to);
        m_current = to;
        readCurrent();
    }
    // The title key it had or lost goes back as it was, unless typed into since.
    if (m_currentText == was && now != was) {
        m_currentText = now;
        setUnsaved(true);
        saveNow();
        Q_EMIT currentChanged();
    }
    m_index->update({m_current});
    reloadModels();
    Q_EMIT currentTitleChanged();
    return true;
}

bool VaultController::undoRenames() const
{
    return !m_undo.isEmpty() && m_undo.last().kind == Change::Kind::Rename &&
           m_undo.last().path == m_current;
}

bool VaultController::redoRenames() const
{
    return !m_redo.isEmpty() && m_redo.last().kind == Change::Kind::Rename &&
           m_redo.last().location == m_current;
}

QString VaultController::newNotebook(const QString &parent)
{
    if (!m_vault)
        return {};
    QString error;
    const std::optional<QString> path = m_vault->createFolder(parent, tr("New notebook"), &error);
    if (!path) {
        qCWarning(lcVault) << "could not make a notebook:" << error;
        setProblem(tr("Could not make a notebook: %1").arg(error));
        return {};
    }
    // Its parent opens, so the new notebook shows.
    QStringList collapsed = m_settings.collapsedNotebooks();
    if (collapsed.removeOne(parent))
        m_settings.setCollapsedNotebooks(collapsed);
    if (m_watcher)
        m_watcher->start();
    reloadModels();
    return *path;
}

bool VaultController::writeFavorite(const QString &path, bool favorite, int at)
{
    if (!m_vault || !m_vault->writable() || path.isEmpty())
        return false;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout) {
        // `at` counts the favorites still there, as favorites() lists them.
        for (const QString &gone : layout->favorites()) {
            if (!QFileInfo(m_vault->absolute(gone)).isFile())
                layout->setFavorite(gone, false);
        }
        layout->setFavorite(path, favorite, at);
    }
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not change the favorites" << path << error;
        setProblem(tr("Could not change the favorites: %1").arg(error));
        return false;
    }
    reloadModels();
    return true;
}

bool VaultController::setFavorite(const QString &path, bool favorite)
{
    if (isFavorite(path) == favorite)
        return false;
    const int place = favorite ? int(m_favorites.size()) : int(m_favorites.indexOf(path));
    if (!writeFavorite(path, favorite, place))
        return false;
    Change change;
    change.kind = Change::Kind::Favorite;
    change.path = path;
    change.trashed = favorite;
    change.place = place;
    remember(change);
    return true;
}

QStringList VaultController::foldsOf(const QString &path) const
{
    if (!m_vault || path.isEmpty())
        return {};
    const std::optional<Layout> layout = Layout::read(*m_vault);
    return layout ? layout->folded(path) : QStringList();
}

bool VaultController::setFolds(const QString &path, const QStringList &headings)
{
    if (!m_vault || !m_vault->writable() || path.isEmpty())
        return false;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout && layout->folded(path) == headings)
        return true;
    if (layout)
        layout->setFolded(path, headings);
    // Folds are only how the note is shown, so failing to keep them is not worth a problem.
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not keep the folds of" << path << error;
        return false;
    }
    return true;
}

bool VaultController::writeHidden(const QString &path, bool hidden)
{
    if (!m_vault || !m_vault->writable() || path.isEmpty())
        return false;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout)
        layout->setHidden(path, hidden);
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not hide" << path << error;
        setProblem(tr("Could not hide it: %1").arg(error));
        return false;
    }
    reloadModels();
    return true;
}

QStringList VaultController::hiddenUnder(const QString &path) const
{
    QStringList found;
    for (const QString &hidden : m_hidden) {
        if (hidden == path || hidden.startsWith(path + u'/'))
            found.append(hidden.mid(path.size()));
    }
    return found;
}

void VaultController::hideAgain(const QString &path, const QStringList &hidden)
{
    if (hidden.isEmpty() || !m_vault)
        return;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout) {
        for (const QString &rest : hidden)
            layout->setHidden(path + rest, true);
    }
    if (!layout || !layout->write(*m_vault, &error))
        qCWarning(lcVault) << "could not hide" << path << "again" << error;
    reloadModels();
}

bool VaultController::setHidden(const QString &path, bool hidden)
{
    if (m_hidden.contains(path) == hidden)
        return false;
    if (!writeHidden(path, hidden))
        return false;
    Change change;
    change.kind = Change::Kind::Hide;
    change.path = path;
    change.trashed = hidden;
    remember(change);
    return true;
}

bool VaultController::moveFavorite(const QString &path, int at)
{
    if (!isFavorite(path) || m_favorites.indexOf(path) == at)
        return false;
    return writeFavorite(path, true, at);
}

bool VaultController::setNotebookEmoji(const QString &path, const QString &emoji)
{
    if (!m_vault || !m_vault->writable() || path.isEmpty())
        return false;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout)
        layout->setEmoji(path, emoji);
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not set the emoji of" << path << error;
        setProblem(tr("Could not change the notebook's emoji: %1").arg(error));
        return false;
    }
    reloadModels();
    return true;
}

QString VaultController::notebookSort() const
{
    // One Jot does not know, as from a newer Jot or a typo, is no sort of its own.
    const QString own = m_notebookSorts.value(m_notes.notebook());
    return m_notes.notebook().isEmpty() || !Settings::isNoteSort(own) ? QString() : own;
}

void VaultController::applyNoteSort()
{
    const QString own = notebookSort();
    m_notes.setOrder(own.isEmpty() ? m_settings.noteSort() : own);
    Q_EMIT noteSortChanged();
}

void VaultController::chooseSort(const QString &sort)
{
    const QString notebook = m_notes.notebook();
    if (notebook.isEmpty() || !m_vault || !m_vault->writable()) {
        if (!sort.isEmpty())
            m_settings.setNoteSort(sort);
        return;
    }
    if (!sort.isEmpty() && !Settings::isNoteSort(sort))
        return;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout)
        layout->setSort(notebook, sort);
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not set the sort of" << notebook << error;
        setProblem(tr("Could not keep the notebook's sort: %1").arg(error));
        return;
    }
    if (sort.isEmpty())
        m_notebookSorts.remove(notebook);
    else
        m_notebookSorts.insert(notebook, sort);
    applyNoteSort();
}

QVariantMap VaultController::notebookTarget(const QString &path) const
{
    QString error;
    const std::optional<Layout> layout = m_vault ? Layout::read(*m_vault, &error) : std::nullopt;
    const Layout::Target target = layout ? layout->target(path) : Layout::Target();
    return {{u"words"_s, target.words},
            {u"deadline"_s,
             target.deadline.isValid() ? target.deadline.toString(Qt::ISODate) : QString()}};
}

bool VaultController::setNotebookTarget(const QString &path, int words, const QString &deadline)
{
    if (!m_vault || !m_vault->writable() || path.isEmpty())
        return false;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout)
        layout->setTarget(path, {std::max(0, words), QDate::fromString(deadline, Qt::ISODate)});
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not set the word target of" << path << error;
        setProblem(tr("Could not change the notebook's word target: %1").arg(error));
        return false;
    }
    reloadModels();
    return true;
}

void VaultController::refreshTarget()
{
    QVariantMap found;
    QString error;
    const std::optional<Layout> layout =
        m_vault && m_index && !m_current.isEmpty() ? Layout::read(*m_vault, &error) : std::nullopt;
    // The nearest notebook around the note with a target.
    QString folder = m_current.section(u'/', 0, -2);
    for (; layout && !folder.isEmpty(); folder = folder.section(u'/', 0, -2)) {
        const Layout::Target target = layout->target(folder);
        if (target.words <= 0)
            continue;
        int others = 0;
        for (const NoteInfo &note : m_index->notesIn(folder)) {
            if (note.path == m_current || !note.path.endsWith(u".md"_s))
                continue;
            const QString file = m_vault->absolute(note.path);
            const QDateTime changed = QFileInfo(file).lastModified();
            const auto known = m_noteWords.constFind(file);
            if (known != m_noteWords.cend() && known->first == changed) {
                others += known->second;
                continue;
            }
            const std::optional<QString> text = notefile::read(file, &error);
            const int words = text ? countText(splitFrontMatter(*text).body).words : 0;
            m_noteWords.insert(file, {changed, words});
            others += words;
        }
        found = {{u"path"_s, folder},
                 {u"name"_s, folder.section(u'/', -1)},
                 {u"words"_s, target.words},
                 {u"deadline"_s,
                  target.deadline.isValid() ? target.deadline.toString(Qt::ISODate) : QString()},
                 {u"others"_s, others}};
        break;
    }
    if (found != m_currentTarget) {
        m_currentTarget = found;
        Q_EMIT currentTargetChanged();
    }
}

QString VaultController::targetProgress(int noteWords) const
{
    const int goal = m_currentTarget.value(u"words"_s).toInt();
    if (goal <= 0)
        return {};
    const QLocale locale;
    const int total = m_currentTarget.value(u"others"_s).toInt() + std::max(0, noteWords);
    QString text = tr("%1: %2 of %3")
                       .arg(m_currentTarget.value(u"name"_s).toString(), locale.toString(total),
                            locale.toString(goal));
    const QDate deadline =
        QDate::fromString(m_currentTarget.value(u"deadline"_s).toString(), Qt::ISODate);
    if (!deadline.isValid() || total >= goal)
        return text;
    const qint64 days = QDate::currentDate().daysTo(deadline) + 1;
    const QString when = locale.toString(deadline, u"MMM d"_s);
    return text + u", "_s +
           (days > 0 ? tr("%1 a day to make %2")
                           .arg(locale.toString((goal - total + days - 1) / days), when)
                     : tr("due %1").arg(when));
}

bool VaultController::setViewEmoji(const QString &view, const QString &emoji)
{
    if (!m_vault || !m_vault->writable() || !Layout::kViews.contains(view))
        return false;
    QString error;
    std::optional<Layout> layout = Layout::read(*m_vault, &error);
    if (layout)
        layout->setViewEmoji(view, emoji);
    if (!layout || !layout->write(*m_vault, &error)) {
        qCWarning(lcVault) << "could not set the emoji of" << view << error;
        setProblem(tr("Could not change the emoji: %1").arg(error));
        return false;
    }
    reloadModels();
    return true;
}

bool VaultController::renameNotebook(const QString &path, const QString &name)
{
    const QString base = Vault::fileNameFor(name.trimmed()).remove(u'/');
    if (base.isEmpty() || base.startsWith(u'.'))
        return false;
    const QString parent = path.contains(u'/') ? path.section(u'/', 0, -2) : QString();
    return relocateNotebook(path, parent.isEmpty() ? base : parent + u'/' + base);
}

bool VaultController::moveNotebook(const QString &path, const QString &parent)
{
    // Where it is already, or into itself, is nothing to do rather than a problem.
    const QString current = path.contains(u'/') ? path.section(u'/', 0, -2) : QString();
    if (parent == current || parent == path || parent.startsWith(path + u'/'))
        return false;
    const QString name = path.section(u'/', -1);
    return relocateNotebook(path, parent.isEmpty() ? name : parent + u'/' + name);
}

bool VaultController::relocateNotebook(const QString &from, const QString &to)
{
    if (!m_vault || !m_index || from.isEmpty() || to == from)
        return false;
    saveNow();
    QString error;
    const auto expect = [this](const QString &path, const QString &text) {
        if (m_watcher)
            m_watcher->expectWrite(path, text);
    };
    forgetHistoryKept(from);
    const std::optional<QStringList> written =
        jot::moveNotebook(*m_vault, *m_index, from, to, &error, expect);
    if (!written) {
        qCWarning(lcVault) << "could not move" << from << "to" << to << error;
        // A failure after the folder moved leaves it moved, so everything follows it there
        // and the index is read again, rather than the editor saving to where it was.
        const bool movedAnyway =
            !QFileInfo::exists(m_vault->absolute(from)) && QFileInfo::exists(m_vault->absolute(to));
        if (movedAnyway) {
            m_index->refresh();
            followNotebook(from, to, {});
        } else {
            if (m_watcher)
                m_watcher->start();
            reloadModels();
        }
        // After following, which reads the note shown again and so clears any problem.
        setProblem(tr("Could not move the notebook: %1").arg(error));
        return false;
    }
    followNotebook(from, to, *written);
    Change change;
    change.kind = Change::Kind::MoveNotebook;
    change.path = to;
    change.location = from;
    remember(change);
    return true;
}

void VaultController::followNotebook(const QString &from, const QString &to,
                                     const QStringList &written)
{
    // Whatever named a path inside it now names the same place in its new spot.
    const auto follow = [&](const QString &path) {
        return path == from || path.startsWith(from + u'/') ? to + path.mid(from.size()) : path;
    };
    QStringList collapsed;
    for (const QString &folded : m_settings.collapsedNotebooks())
        collapsed.append(follow(folded));
    collapsed.sort();
    m_settings.setCollapsedNotebooks(collapsed);
    m_notes.setNotebook(follow(m_notes.notebook()));
    moved(from, to);
    if (m_watcher)
        m_watcher->start();
    afterMove(follow(m_current), written);
}

bool VaultController::moveNoteTo(const QString &path, const QString &notebook)
{
    if (!m_vault || !m_index || path.isEmpty())
        return false;
    const QString folder = path.contains(u'/') ? path.section(u'/', 0, -2) : QString();
    if (folder == notebook)
        return false;
    saveNow();
    const QString to = m_vault->freePathLike(path, notebook, Vault::titleFromPath(path));
    if (!relocateNote(path, to))
        return false;
    Change change;
    change.kind = Change::Kind::Move;
    change.path = to;
    change.location = path;
    remember(change);
    return true;
}

bool VaultController::relocateNote(const QString &path, const QString &to)
{
    QString error;
    const auto expect = [this](const QString &note, const QString &text) {
        if (m_watcher)
            m_watcher->expectWrite(note, text);
    };
    forgetHistoryKept(path);
    const std::optional<QStringList> written =
        renameNote(*m_vault, *m_index, path, to, &error, expect);
    if (!written) {
        qCWarning(lcVault) << "could not move" << path << "to" << to << error;
        resyncAfterRename(path, to);
        setProblem(tr("Could not move the note: %1").arg(error));
        return false;
    }
    moved(path, to);
    afterMove(m_current == path ? to : m_current, *written);
    return true;
}

void VaultController::afterMove(const QString &current, const QStringList &written)
{
    if (current != m_current || written.contains(current)) {
        m_current = current;
        readCurrent();
    }
    reloadModels();
}

QString VaultController::pasteImage()
{
    if (!m_vault || m_current.isEmpty())
        return {};
    const QImage image = QGuiApplication::clipboard()->image();
    if (image.isNull())
        return {};
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    const QString name =
        tr("Pasted %1").arg(QDateTime::currentDateTime().toString(u"yyyy-MM-dd HHmmss"_s)) +
        u".png"_s;
    QString error;
    const std::optional<QString> path = m_vault->addAttachment(m_current, name, png, &error);
    if (!path) {
        setProblem(tr("Could not keep the pasted image: %1").arg(error));
        return {};
    }
    return u"![](%1)"_s.arg(Vault::linkTarget(m_current, *path));
}

QVariantMap VaultController::pasteText(const QString &selected) const
{
    const QMimeData *data = QGuiApplication::clipboard()->mimeData();
    if (!data)
        return {};
    const QString plain = data->text();
    if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator) &&
        !selected.contains(u'\n') && isWebAddress(plain))
        return {{u"text"_s, u"[%1](%2)"_s.arg(selected, plain.trimmed())}};
    if (data->hasHtml()) {
        if (const QString markdown = htmlToMarkdown(data->html()); !markdown.isEmpty())
            return {{u"text"_s, markdown}};
    }
    return {};
}

QVariantMap VaultController::moveTextTo(const QString &text, const QString &target,
                                        const QString &title)
{
    if (!m_vault || !m_index || m_current.isEmpty() || target == m_current ||
        text.trimmed().isEmpty())
        return {};
    QString path = target;
    if (path.isEmpty()) {
        QString error;
        const qsizetype slash = m_current.lastIndexOf(u'/');
        const std::optional<QString> made =
            m_vault->createNote(slash < 0 ? QString() : m_current.left(slash),
                                title.trimmed().isEmpty() ? tr("Untitled") : title.trimmed(),
                                QDateTime::currentDateTimeUtc(), &error);
        if (!made) {
            setProblem(tr("Could not make the note to move the text to: %1").arg(error));
            return {};
        }
        path = *made;
        m_index->update({path});
        reloadModels();
    }
    // As selected, but for the line breaks at its ends, which the note's own spacing takes.
    QString moved = linksMovedTo(*m_index, text, m_current, path);
    while (moved.startsWith(u'\n') || moved.startsWith(u'\r'))
        moved.remove(0, 1);
    while (moved.endsWith(u'\n') || moved.endsWith(u'\r'))
        moved.chop(1);
    const bool added = rewriteNote(path, [&moved](const QString &note) -> std::optional<QString> {
        const QString newline = note.contains(u"\r\n"_s) ? u"\r\n"_s : u"\n"_s;
        QString changed = note;
        if (!changed.trimmed().isEmpty()) {
            if (!changed.endsWith(u'\n'))
                changed += newline;
            changed += newline;
        }
        QString block = moved;
        if (newline != u"\n")
            block.replace(u'\n', newline);
        return changed + block + newline;
    });
    if (!added) {
        setProblem(tr("Could not add the text to %1, so it stays here.").arg(path));
        // A note made for it is not left behind empty.
        if (target.isEmpty()) {
            QFile::remove(m_vault->absolute(path));
            m_index->update({path});
            reloadModels();
        }
        return {};
    }
    const std::optional<NoteInfo> info = m_index->note(path);
    QString name = info ? info->title : QFileInfo(path).completeBaseName();
    name.replace(u'[', u"\\["_s).replace(u']', u"\\]"_s);
    return {{u"path"_s, path},
            {u"link"_s, u"[%1](%2)"_s.arg(name, Vault::linkTarget(m_current, path))}};
}

bool VaultController::attachToNoteEnd(const QString &note, const QUrl &file)
{
    // A note gone since gets no attachments folder of its own.
    if (!m_vault || note.isEmpty() || !QFileInfo::exists(m_vault->absolute(note)))
        return false;
    const QString markdown = attachFilesTo(note, {file});
    if (markdown.isEmpty())
        return false;
    return rewriteNote(note, [&markdown](const QString &text) -> std::optional<QString> {
        const QString newline = text.contains(u"\r\n"_s) ? u"\r\n"_s : u"\n"_s;
        QString changed = text;
        if (!changed.isEmpty() && !changed.endsWith(u'\n'))
            changed += newline;
        return changed + newline + markdown + newline;
    });
}

QString VaultController::attachFilesTo(const QString &note, const QList<QUrl> &files)
{
    if (!m_vault || note.isEmpty())
        return {};
    QStringList lines;
    QStringList refused;
    for (const QUrl &url : files) {
        QString error;
        const std::optional<QString> path =
            url.isLocalFile() ? m_vault->copyAttachment(note, url.toLocalFile(), &error)
                              : std::nullopt;
        if (!path) {
            refused.append(
                url.isLocalFile()
                    ? error
                    : tr("%1 is not a file on this computer").arg(url.toDisplayString()));
            continue;
        }
        // Sounds and videos are embedded like pictures, to play where they are.
        const bool image = !QImageReader::imageFormat(m_vault->absolute(*path)).isEmpty() ||
                           Vault::isAudioFile(*path) || Vault::isVideoFile(*path);
        const QString target = Vault::linkTarget(note, *path);
        lines.append(image ? u"![](%1)"_s.arg(target)
                           : u"[%1](%2)"_s.arg(QFileInfo(*path).fileName(), target));
    }
    if (!refused.isEmpty())
        setProblem(tr("Not attached: %1").arg(refused.join(u"; "_s)));
    return lines.join(u'\n');
}

QVariantMap VaultController::placeBlock(const QString &text, int position,
                                        const QString &markdown) const
{
    position = std::clamp(position, 0, int(text.size()));
    const QString before = position > 0 && text.at(position - 1) != u'\n' ? u"\n"_s : QString();
    const QString after =
        position < text.size() && text.at(position) == u'\n' ? QString() : u"\n"_s;
    const QString inserted = before + markdown + after;
    return {{u"position"_s, position},
            {u"text"_s, inserted},
            {u"cursor"_s, position + int(inserted.size())}};
}

QString VaultController::scheduledFromWords(const QString &text) const
{
    return jot::scheduledFromWords(text, QDateTime::currentDateTime()).value_or(QString());
}

QVariantMap VaultController::taskWordsAt(const QString &text, int position) const
{
    const std::optional<TaskWords> at = jot::taskWordsAt(text, position);
    if (!at)
        return {};
    return {{u"start"_s, int(at->start)},
            {u"end"_s, int(at->end)},
            {u"words"_s, text.sliced(at->start, at->end - at->start)}};
}

QString VaultController::scheduledAs(const QString &text, const QString &when) const
{
    return jot::scheduledAs(text, when, QDateTime::currentDateTime()).value_or(QString());
}

QString VaultController::scheduleWords(const QString &text) const
{
    const TaskLine line = readTaskLine(text);
    return QStringList{QString(line.due).replace(u'T', u' '), line.repeat}
        .filter(QRegularExpression(u"\\S"_s))
        .join(u' ');
}

QDateTime VaultController::dayNamed(const QString &words) const
{
    const QDate day = QDate::fromString(
        jot::dueNamedAlone(words, QDateTime::currentDateTime()).left(10), Qt::ISODate);
    return day.isValid() ? QDateTime(day, QTime(0, 0)) : QDateTime();
}

QVariantMap VaultController::readQuickTask(const QString &typed) const
{
    const QuickTask task = jot::readQuickTask(typed, QDateTime::currentDateTime());
    const QLocale locale;
    QString when;
    if (!task.due.isEmpty()) {
        const QDate day = QDate::fromString(task.due.left(10), Qt::ISODate);
        const QDate today = QDate::currentDate();
        when = day == today              ? tr("Today")
               : day == today.addDays(1) ? tr("Tomorrow")
                                         : locale.toString(day, u"dddd, MMMM d"_s);
        const QTime time = QTime::fromString(task.due.mid(11, 5), u"HH:mm"_s);
        if (time.isValid())
            when += u", "_s + locale.toString(time, QLocale::ShortFormat);
    }
    return {{u"title"_s, task.title},
            {u"due"_s, task.due},
            {u"when"_s, when},
            {u"repeat"_s, task.repeat},
            {u"priority"_s, task.priority > 0 ? priorityName(task.priority) : QString()},
            {u"line"_s, task.line}};
}

QVariantMap VaultController::tickedLineAt(const QString &text, int position) const
{
    const TickEdit edit = jot::tickedLineAt(text, position, QDate::currentDate());
    return {{u"start"_s, int(edit.start)}, {u"end"_s, int(edit.end)}, {u"text"_s, edit.text}};
}

QVariantMap VaultController::openedLineAt(const QString &text, int position) const
{
    const std::optional<TickEdit> edit = jot::openedLineAt(text, position);
    if (!edit)
        return {};
    return {{u"start"_s, int(edit->start)}, {u"end"_s, int(edit->end)}, {u"text"_s, edit->text}};
}

QVariantMap VaultController::cycledLineAt(const QString &text, int position) const
{
    const std::optional<TickEdit> edit = jot::cycledLineAt(text, position, QDate::currentDate());
    if (!edit)
        return {};
    return {{u"start"_s, int(edit->start)}, {u"end"_s, int(edit->end)}, {u"text"_s, edit->text}};
}

QVariantMap VaultController::cancelledLineAt(const QString &text, int position) const
{
    const std::optional<TickEdit> edit = jot::cancelledLineAt(text, position, QDate::currentDate());
    if (!edit)
        return {};
    return {{u"start"_s, int(edit->start)}, {u"end"_s, int(edit->end)}, {u"text"_s, edit->text}};
}

bool VaultController::addQuickTask(const QString &typed)
{
    if (!m_vault || !m_vault->writable())
        return false;
    const QuickTask task = jot::readQuickTask(typed, QDateTime::currentDateTime());
    if (task.title.isEmpty())
        return false;
    const QString path = inboxPath(*m_vault);
    if (QFileInfo::exists(m_vault->absolute(path))) {
        const bool added = rewriteNote(path, [&task](const QString &note) {
            return std::optional(withTaskAdded(note, task.line));
        });
        if (!added)
            setProblem(tr("Could not add the to-do to %1.").arg(path));
        return added;
    }
    QString error;
    const QString file = m_vault->absolute(path);
    if (!QDir().mkpath(QFileInfo(file).path()) ||
        !notefile::write(file, withTaskAdded({}, task.line), &error)) {
        qCWarning(lcVault) << "could not add a to-do to" << path << error;
        setProblem(tr("Could not add the to-do: %1").arg(error));
        return false;
    }
    if (m_watcher)
        m_watcher->start();
    m_index->update({path});
    reloadModels();
    return true;
}

int VaultController::movedCursor(const QString &shown, int cursor) const
{
    // The editor has plain \n lines and no byte order mark, which the note's text may have.
    QString now = m_currentText;
    if (now.startsWith(QChar(0xfeff)))
        now.remove(0, 1);
    now.replace(u"\r\n"_s, u"\n"_s);
    return movedPosition(shown, now, cursor);
}

QString VaultController::attachmentPathFrom(const QString &from, const QString &target) const
{
    if (!m_vault || !m_index || from.isEmpty() || target.contains(u':'))
        return {};
    // A path written in a Markdown link names the file outright, so the disk answers it.
    if (!target.startsWith(u'/')) {
        const QString folder = from.contains(u'/') ? from.section(u'/', 0, -2) : QString();
        const QString decoded = QUrl::fromPercentEncoding(target.section(u'#', 0, 0).toUtf8());
        const QString path = QDir::cleanPath(folder.isEmpty() ? decoded : folder + u'/' + decoded);
        if (!path.startsWith(u"../"_s) && !Vault::isListed(path) &&
            QFileInfo(m_vault->absolute(path)).isFile())
            return m_vault->absolute(path);
    }
    const QString path = m_index->resolve(target, from);
    // Notes and data files open in Jot; anything else is an attachment.
    if (path.isEmpty() || Vault::isListed(path))
        return {};
    const QString file = m_vault->absolute(path);
    return QFileInfo(file).isFile() ? file : QString();
}

QVariantMap VaultController::preview(const QString &target) const
{
    if (!m_index || m_current.isEmpty())
        return {};
    const QString path = m_index->resolve(target, m_current);
    const std::optional<NoteInfo> info = Vault::isListed(path) ? m_index->note(path) : std::nullopt;
    if (!info)
        return {};
    QString error;
    const QString text = notefile::read(m_vault->absolute(path), &error).value_or(QString());
    // Enough to recognize the note by, cut at a line so no Markdown is left half open.
    QString body =
        Vault::isDataFile(path) ? text.trimmed() : splitFrontMatter(text).body.toString().trimmed();
    constexpr qsizetype kLength = 600;
    if (body.size() > kLength) {
        const qsizetype cut = body.lastIndexOf(u'\n', kLength);
        body = body.left(cut > kLength / 2 ? cut : kLength) + u"\n..."_s;
    }
    return {{u"path"_s, path}, {u"title"_s, info->title}, {u"text"_s, body}};
}

void VaultController::setShownTag(const QString &tag)
{
    if (m_shownTag == tag)
        return;
    const bool going = !tag.isEmpty() && m_shownTag.isEmpty();
    const bool leaving = tag.isEmpty();
    if (going) {
        m_tasksBeforeTag = m_showingTasks;
        m_trashBeforeTag = m_showingTrash;
    }
    m_shownTag = tag;
    m_tagNotes.setTag(tag);
    // Not kept up while no tag is shown, so taken in now.
    if (!tag.isEmpty())
        m_tagNotes.reload(m_index.get());
    m_tagTasks.setTag(tag);
    Q_EMIT shownTagChanged();
    if (leaving) {
        setShowingTasks(m_tasksBeforeTag);
        setShowingTrash(m_trashBeforeTag);
    } else {
        setShowingTasks(false);
        setShowingTrash(false);
    }
}

QString VaultController::notebookEmojiFor(const QString &path) const
{
    for (QString folder = path.section(u'/', 0, -2); !folder.isEmpty() && folder != path;
         folder = folder.contains(u'/') ? folder.section(u'/', 0, -2) : QString()) {
        if (const QString own = m_notebookEmoji.value(folder).toString(); !own.isEmpty())
            return own;
    }
    return {};
}

void VaultController::findUnlinkedAttachments()
{
    QVariantList found;
    if (m_vault && m_index) {
        for (const QString &path : m_index->unlinkedAttachments()) {
            // One the note being written names, as a picture pasted and not yet saved, is linked.
            if (m_currentText.contains(path.section(u'/', -1)) ||
                m_currentText.contains(
                    QString::fromUtf8(QUrl::toPercentEncoding(path.section(u'/', -1), "/"))))
                continue;
            const QString folder = path.left(path.indexOf(u".assets/"_s));
            found.append(QVariantMap{{u"path"_s, path},
                                     {u"note"_s, folder + u".md"_s},
                                     {u"size"_s, QFileInfo(m_vault->absolute(path)).size()}});
        }
    }
    if (found == m_unlinked)
        return;
    m_unlinked = found;
    Q_EMIT unlinkedAttachmentsChanged();
}

QString VaultController::sizeText(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

int VaultController::trashAttachments(const QStringList &paths)
{
    if (!m_vault || !m_vault->writable())
        return 0;
    // Found again now, so one a note came to link since the list was made stays.
    saveNow();
    findUnlinkedAttachments();
    QSet<QString> unlinked;
    for (const QVariant &each : std::as_const(m_unlinked))
        unlinked.insert(each.toMap().value(u"path"_s).toString());
    const QString stamp = QDateTime::currentDateTime().toString(u"yyyyMMdd-HHmmss"_s);
    int moved = 0;
    beginBatch();
    for (const QString &path : paths) {
        if (!unlinked.contains(path) || !QFileInfo(m_vault->absolute(path)).isFile())
            continue;
        const std::optional<QString> went = m_vault->moveToTrash(path, stamp);
        if (!went) {
            setProblem(tr("Could not move %1 to the trash.").arg(path.section(u'/', -1)));
            continue;
        }
        Change change;
        change.kind = Change::Kind::Attachment;
        change.path = path;
        change.location = *went;
        remember(change);
        ++moved;
    }
    endBatch();
    findUnlinkedAttachments();
    return moved;
}

void VaultController::revealCurrent()
{
    // A file the list never holds, as a note type's, leaves it as it is.
    if (m_current.isEmpty() || m_showingTasks || m_showingTrash || !Vault::isListed(m_current) ||
        m_current.startsWith(u'.'))
        return;
    // Shown in the list, or in the tag's view, it is in view already.
    if (m_notes.rowOf(m_current) >= 0 ||
        (!m_shownTag.isEmpty() && m_tagNotes.rowOf(m_current) >= 0))
        return;
    const QString folder = m_current.contains(u'/') ? m_current.section(u'/', 0, -2) : QString();
    // Each notebook above it unfolds, so its row shows.
    QStringList collapsed = m_settings.collapsedNotebooks();
    const qsizetype before = collapsed.size();
    collapsed.removeIf([&folder](const QString &folded) {
        return folder == folded || folder.startsWith(folded + u'/');
    });
    if (collapsed.size() != before) {
        m_settings.setCollapsedNotebooks(collapsed);
        m_notebooks.rebuild();
    }
    dropTag();
    m_notes.setFavorites(false);
    m_notes.setQuery({});
    m_notes.setNotebook(folder);
}

void VaultController::dropTag()
{
    if (m_shownTag.isEmpty())
        return;
    m_shownTag.clear();
    m_tagNotes.setTag({});
    m_tagTasks.setTag({});
    Q_EMIT shownTagChanged();
}

void VaultController::setShowingTasks(bool showing)
{
    // Another view chosen leaves the tag's, without going back to what was before it.
    if (showing)
        dropTag();
    // Clicking Tasks, open or not, shows today's Today, however long the app has been open.
    if (showing)
        m_tasks.catchUp();
    if (m_showingTasks == showing)
        return;
    m_showingTasks = showing;
    Q_EMIT showingTasksChanged();
    if (showing)
        setShowingTrash(false);
}

void VaultController::setShowingTrash(bool showing)
{
    if (showing)
        dropTag();
    if (showing)
        reloadTrash();
    if (m_showingTrash == showing)
        return;
    m_showingTrash = showing;
    Q_EMIT showingTrashChanged();
    if (showing)
        setShowingTasks(false);
}

void VaultController::reloadTrash()
{
    QList<TrashedNote> trashed = m_vault ? VaultTrash(*m_vault).list() : QList<TrashedNote>();
    // Read once here, keeping what was read before, so searching never reads the files.
    VaultTrash::readText(trashed, m_trashed);
    m_trashed = trashed;
    m_trash.setItems(m_trashed);
    if (!m_trash.contains(m_chosenTrashed))
        setChosenTrashed({});
    updateTrashHits();
}

void VaultController::updateTrashHits()
{
    // Within the notebook searched, as the notes found are; a tag's search has none there.
    const QString query = m_notes.query().trimmed();
    QList<TrashedNote> scope;
    if (m_settings.searchTrash() && !query.isEmpty() && m_notes.tag().isEmpty()) {
        const QString notebook = m_notes.notebook();
        for (const TrashedNote &note : std::as_const(m_trashed)) {
            if (notebook.isEmpty() || note.path.startsWith(notebook + u'/'))
                scope << note;
        }
    }
    m_trashHits.setItems(scope, query);
}

void VaultController::setChosenTrashed(const QString &location)
{
    if (m_chosenTrashed == location)
        return;
    m_chosenTrashed = location;
    Q_EMIT chosenTrashedChanged();
}

void VaultController::showTrashed(const QString &location)
{
    setShowingTrash(true);
    setChosenTrashed(m_trash.contains(location) ? location : QString());
}

QString VaultController::restoreTrashed(const QString &location)
{
    bool gone = false;
    const std::optional<TrashedNote> item = m_trash.item(location);
    const std::optional<QString> path = bringBack(location, &gone);
    if (!path)
        return {};
    // An attachment goes back beside its note, and Trash stays open for the rest.
    if (item && item->attachment) {
        findUnlinkedAttachments();
        return *path;
    }
    setShowingTrash(false);
    setCurrent(*path);
    Change change;
    change.kind = Change::Kind::Trash;
    change.path = *path;
    change.trashed = false;
    remember(change);
    return *path;
}

std::optional<QString> VaultController::bringBack(const QString &location, bool *gone)
{
    const std::optional<TrashedNote> item = m_trash.item(location);
    *gone = !item;
    if (!m_vault || !m_index || !item) {
        if (*gone)
            setProblem(tr("That note is not in the trash any more."));
        return std::nullopt;
    }
    QString error;
    const std::optional<QString> path = VaultTrash(*m_vault).restore(*item, &error);
    if (!path) {
        qCWarning(lcVault) << "could not restore" << item->path << error;
        setProblem(tr("Could not bring the note back: %1").arg(error));
        reloadTrash();
        return std::nullopt;
    }
    if (!item->attachment)
        m_index->update({*path});
    reloadModels();
    reloadTrash();
    // Back, though without what it says here.
    if (!error.isEmpty())
        setProblem(error);
    return path;
}

bool VaultController::deleteTrashed(const QString &location)
{
    const std::optional<TrashedNote> item = m_trash.item(location);
    if (!m_vault || !item)
        return false;
    QString error;
    const bool deleted = VaultTrash(*m_vault).remove(*item, &error);
    if (!deleted) {
        qCWarning(lcVault) << "could not delete" << item->path << error;
        setProblem(tr("Could not delete the note: %1").arg(error));
    }
    reloadTrash();
    return deleted;
}

bool VaultController::emptyTrash()
{
    if (!m_vault)
        return false;
    QString error;
    const bool emptied = VaultTrash(*m_vault).empty(&error);
    if (!emptied) {
        qCWarning(lcVault) << "could not empty the trash" << error;
        setProblem(tr("Could not empty the trash: %1").arg(error));
    }
    reloadTrash();
    return emptied;
}

void VaultController::expireTrash()
{
    if (!m_vault || m_settings.trashDays() <= 0)
        return;
    const int moved = VaultTrash(*m_vault).expire(QDateTime::currentDateTime(),
                                                  m_settings.trashDays(), m_discard);
    if (moved > 0) {
        qCInfo(lcVault) << "moved" << moved << "notes from the trash to the desktop's";
        reloadTrash();
    }
}

QString VaultController::trashedText(const QString &location) const
{
    const std::optional<TrashedNote> item = m_trash.item(location);
    if (!item || item->attachment)
        return {};
    QString error;
    return notefile::read(location, &error).value_or(QString());
}

QVariantMap VaultController::trashedAttachment(const QString &location) const
{
    const std::optional<TrashedNote> item = m_trash.item(location);
    if (!item || !item->attachment)
        return {};
    static const QStringList pictures = {u"png"_s,  u"jpg"_s, u"jpeg"_s, u"gif"_s,
                                         u"webp"_s, u"svg"_s, u"bmp"_s};
    const QFileInfo file(location);
    return {{u"size"_s, sizeText(file.size())},
            {u"picture"_s, pictures.contains(file.suffix().toLower())
                               ? QUrl::fromLocalFile(location).toString()
                               : QString()}};
}

QString VaultController::trashedTitle(const QString &location) const
{
    const std::optional<TrashedNote> item = m_trash.item(location);
    return item ? Vault::titleFromPath(item->path) : QString();
}

bool VaultController::rewriteNote(
    const QString &path, const std::function<std::optional<QString>(const QString &)> &change,
    bool undoable)
{
    if (!m_vault || !m_vault->writable())
        return false;
    const auto record = [this, &path, undoable](const QString &before, const QString &after) {
        if (!undoable || before == after)
            return;
        Change text;
        text.path = path;
        text.before = before;
        text.after = after;
        remember(text);
    };
    if (path == m_current) {
        const std::optional<QString> changed = change(m_currentText);
        if (!changed)
            return false;
        const QString before = m_currentText;
        m_currentText = *changed;
        setUnsaved(true);
        saveNow();
        // The smallest edit that makes the change, in the editor's text, which has plain \n lines.
        const auto shown = [](QString text) { return text.replace(u"\r\n"_s, u"\n"_s); };
        const QString from = shown(before);
        const QString to = shown(*changed);
        qsizetype start = 0;
        while (start < from.size() && start < to.size() && from[start] == to[start])
            ++start;
        qsizetype end = 0;
        while (end < from.size() - start && end < to.size() - start &&
               from[from.size() - 1 - end] == to[to.size() - 1 - end])
            ++end;
        Q_EMIT currentPatched(int(start), int(from.size() - start - end),
                              to.mid(start, to.size() - start - end));
        Q_EMIT currentChanged();
        reloadModels();
        record(before, *changed);
        return true;
    }
    QString error;
    const std::optional<QString> text = notefile::read(m_vault->absolute(path), &error);
    const std::optional<QString> changed = text ? change(*text) : std::nullopt;
    if (!changed)
        return false;
    keepHistory(path, *text);
    if (m_watcher)
        m_watcher->expectWrite(path, *changed);
    if (!notefile::write(m_vault->absolute(path), *changed, &error)) {
        qCWarning(lcVault) << "could not change" << path << error;
        return false;
    }
    m_index->update({path});
    reloadModels();
    // Another note changing can change what links here, as a to-do ticked from this note's list.
    m_backlinks.reload(m_vault.get(), m_index.get(), m_current);
    record(*text, *changed);
    return true;
}

bool VaultController::setTaskDone(const QString &path, int line, bool done, const QString &task)
{
    return rewriteNote(
        path,
        [line, done, task](const QString &text) {
            return jot::setTaskDone(text, line, done, task);
        },
        true);
}

bool VaultController::cycleTask(const QString &path, int line, const QString &task)
{
    return rewriteNote(
        path,
        [line, task](const QString &text) {
            return jot::setTaskCycled(text, line, task, QDate::currentDate());
        },
        true);
}

bool VaultController::setTaskCancelled(const QString &path, int line, const QString &task)
{
    return rewriteNote(
        path,
        [line, task](const QString &text) {
            return jot::setTaskCancelled(text, line, task, QDate::currentDate());
        },
        true);
}

bool VaultController::setTaskText(const QString &path, int line, const QString &text,
                                  const QString &now)
{
    return rewriteNote(
        path,
        [line, text, now](const QString &note) { return jot::setTaskText(note, line, text, now); },
        true);
}

bool VaultController::setTaskPriority(const QString &path, int line, const QString &text,
                                      int priority)
{
    return rewriteNote(
        path,
        [line, text, priority](const QString &note) {
            return jot::setTaskPriority(note, line, text, priority);
        },
        true);
}

bool VaultController::deleteTask(const QString &path, int line, const QString &text)
{
    return rewriteNote(
        path, [line, text](const QString &note) { return jot::removeTask(note, line, text); },
        true);
}

bool VaultController::undo()
{
    return step(true);
}

bool VaultController::redo()
{
    return step(false);
}

bool VaultController::step(bool back)
{
    QList<Change> &from = back ? m_undo : m_redo;
    QList<Change> &to = back ? m_redo : m_undo;
    if (from.isEmpty())
        return false;
    Change change = from.takeLast();
    bool stale = false;
    std::optional<Change> partly;
    m_applying = true;
    const bool done = apply(change, back, &stale, &partly);
    m_applying = false;
    if (partly)
        to.append(*partly);
    if (done)
        to.append(change);
    else if (!stale)
        from.append(change);
    Q_EMIT historyChanged();
    return done;
}

namespace {

// Whether undoing (`back`) or redoing `trashed` would move the note to the trash.
bool trashes(bool trashed, bool back)
{
    return trashed != back;
}

// Whether a change of `kind` moves a note or notebook to and from the trash.
template<typename Kind>
bool movesToTrash(Kind kind)
{
    return kind == Kind::Trash || kind == Kind::Notebook;
}

} // namespace

QString VaultController::trashedBy(const Change &change, bool back) const
{
    if (change.kind == Change::Kind::Group) {
        QStringList names;
        for (const Change &part : change.parts) {
            if (const QString name = trashedBy(part, back); !name.isEmpty())
                names.append(name);
        }
        if (names.size() <= 1)
            return names.value(0);
        return tr("%n notes and notebooks", "", int(names.size()));
    }
    if (!movesToTrash(change.kind) || !trashes(change.trashed, back))
        return {};
    return Vault::titleFromPath(change.path);
}

QString VaultController::undoTrashes() const
{
    return m_undo.isEmpty() ? QString() : trashedBy(m_undo.last(), true);
}

QString VaultController::redoTrashes() const
{
    return m_redo.isEmpty() ? QString() : trashedBy(m_redo.last(), false);
}

bool VaultController::apply(Change &change, bool back, bool *stale, std::optional<Change> *partly)
{
    if (change.kind == Change::Kind::Text) {
        return back ? replaceTaskText(change.path, change.after, change.before, stale)
                    : replaceTaskText(change.path, change.before, change.after, stale);
    }
    if (change.kind == Change::Kind::Rename)
        return moveRenamed(change, back, stale);
    if (change.kind == Change::Kind::Group) {
        // Taken back last first, done again in order. A part moved or gone since is dropped, as
        // a change on its own would be; one that fails otherwise stops the rest, kept to retry.
        const qsizetype count = change.parts.size();
        QList<bool> done(count, false);
        QList<bool> dropped(count, false);
        bool failed = false;
        for (qsizetype i = 0; i < count && !failed; ++i) {
            const qsizetype at = back ? count - 1 - i : i;
            bool partStale = false;
            done[at] = apply(change.parts[at], back, &partStale);
            dropped[at] = !done[at] && partStale;
            failed = !done[at] && !partStale;
        }
        QList<Change> applied;
        QList<Change> left;
        for (qsizetype at = 0; at < count; ++at) {
            if (done[at])
                applied.append(change.parts[at]);
            else if (!dropped[at])
                left.append(change.parts[at]);
        }
        const auto group = [&change](QList<Change> parts) {
            Change made = change;
            made.path = parts.first().path;
            made.parts = std::move(parts);
            return made;
        };
        if (!failed) {
            *stale = applied.isEmpty();
            if (*stale)
                return false;
            change = group(std::move(applied));
            return true;
        }
        if (!applied.isEmpty() && partly)
            *partly = group(std::move(applied));
        change = group(std::move(left));
        return false;
    }
    if (change.kind == Change::Kind::Attachment) {
        // Back from the trash to where it was, or to the trash again; gone or its place taken
        // since, it is not this change's to move.
        const QString file = m_vault ? m_vault->absolute(change.path) : QString();
        *stale = !m_vault || (back ? !QFileInfo::exists(change.location) || QFileInfo::exists(file)
                                   : !QFileInfo::exists(file));
        if (*stale)
            return false;
        if (back) {
            QDir().mkpath(QFileInfo(file).path());
            if (!QFile::rename(change.location, file))
                return false;
        } else {
            const std::optional<QString> went = m_vault->moveToTrash(
                change.path, QDateTime::currentDateTime().toString(u"yyyyMMdd-HHmmss"_s));
            if (!went)
                return false;
            change.location = *went;
        }
        findUnlinkedAttachments();
        return true;
    }
    if (change.kind == Change::Kind::Move || change.kind == Change::Kind::MoveNotebook) {
        const QString from = back ? change.path : change.location;
        const QString to = back ? change.location : change.path;
        const bool notebook = change.kind == Change::Kind::MoveNotebook;
        // Moved or gone since, or its old place taken, it is not this change's to move.
        *stale = !m_vault ||
                 !(notebook ? QFileInfo(m_vault->absolute(from)).isDir()
                            : QFileInfo(m_vault->absolute(from)).isFile()) ||
                 QFileInfo::exists(m_vault->absolute(to));
        if (*stale) {
            setProblem(tr("%1 has moved or gone since, so it was left as it is.")
                           .arg(Vault::titleFromPath(from)));
            return false;
        }
        saveNow();
        return notebook ? relocateNotebook(from, to) : relocateNote(from, to);
    }
    if (change.kind == Change::Kind::Favorite) {
        // Gone since, it is no favorite to change.
        *stale = !m_vault || !QFileInfo(m_vault->absolute(change.path)).isFile();
        return !*stale && writeFavorite(change.path, change.trashed != back, change.place);
    }
    if (change.kind == Change::Kind::Hide) {
        // Moved or gone since, it is not this change's to hide or show.
        *stale = !m_vault || !QFileInfo::exists(m_vault->absolute(change.path));
        if (*stale) {
            setProblem(tr("%1 has moved or gone since, so it was left as it is.")
                           .arg(Vault::titleFromPath(change.path)));
            return false;
        }
        return writeHidden(change.path, change.trashed != back);
    }
    if (change.kind == Change::Kind::Notebook) {
        if (trashes(change.trashed, back)) {
            *stale = !m_vault || !QFileInfo(m_vault->absolute(change.path)).isDir();
            if (*stale) {
                setProblem(tr("%1 has moved or gone since, so it was left as it is.")
                               .arg(Vault::titleFromPath(change.path)));
                return false;
            }
            change.hidden = hiddenUnder(change.path);
            const std::optional<QString> location = moveNotebookToTrash(change.path);
            if (location)
                change.location = *location;
            return location.has_value();
        }
        const std::optional<QString> path = bringNotebookBack(change.location, change.path, stale);
        if (path) {
            change.path = *path;
            hideAgain(*path, change.hidden);
        }
        return path.has_value();
    }
    if (trashes(change.trashed, back)) {
        // Gone or moved since, it is not this change's to trash.
        *stale = !m_vault || !QFileInfo::exists(m_vault->absolute(change.path));
        if (*stale) {
            setProblem(tr("%1 has moved or gone since, so it was left as it is.")
                           .arg(Vault::titleFromPath(change.path)));
            return false;
        }
        change.hidden = hiddenUnder(change.path);
        const std::optional<QString> location =
            moveNoteToTrash(change.path, change.keepAttachments);
        if (location)
            change.location = *location;
        return location.has_value();
    }
    const std::optional<QString> path = bringBack(change.location, stale);
    if (path) {
        change.path = *path;
        hideAgain(*path, change.hidden);
    }
    return path.has_value();
}

void VaultController::remember(const Change &change)
{
    if (m_applying)
        return;
    if (m_batch) {
        m_batch->append(change);
        return;
    }
    m_undo.append(change);
    m_redo.clear();
    Q_EMIT historyChanged();
}

void VaultController::beginBatch()
{
    m_batch = QList<Change>();
}

void VaultController::endBatch()
{
    if (!m_batch)
        return;
    QList<Change> parts = *std::exchange(m_batch, std::nullopt);
    if (parts.size() == 1) {
        remember(parts.first());
    } else if (parts.size() > 1) {
        Change group;
        group.kind = Change::Kind::Group;
        group.path = parts.first().path;
        group.parts = std::move(parts);
        remember(group);
    }
}

int VaultController::moveAll(const QStringList &paths, const QString &notebook)
{
    if (!m_vault)
        return 0;
    // A note or notebook inside another one moved goes with it, so only the outermost move.
    const auto inside = [&paths](const QString &path) {
        return std::ranges::any_of(paths, [&path](const QString &other) {
            return other != path && path.startsWith(other + u'/');
        });
    };
    int moved = 0;
    beginBatch();
    for (const QString &path : paths) {
        if (inside(path))
            continue;
        const bool folder = QFileInfo(m_vault->absolute(path)).isDir();
        // Never into itself or a notebook inside it.
        if (folder && (notebook == path || notebook.startsWith(path + u'/')))
            continue;
        if (folder ? moveNotebook(path, notebook) : moveNoteTo(path, notebook))
            ++moved;
    }
    endBatch();
    return moved;
}

int VaultController::trashAll(const QStringList &paths)
{
    if (!m_vault)
        return 0;
    const auto inside = [&paths](const QString &path) {
        return std::ranges::any_of(paths, [&path](const QString &other) {
            return other != path && path.startsWith(other + u'/');
        });
    };
    int trashed = 0;
    beginBatch();
    for (const QString &path : paths) {
        if (inside(path))
            continue;
        const bool folder = QFileInfo(m_vault->absolute(path)).isDir();
        if (folder ? trashNotebook(path) : trashNote(path, !notesUsingAttachments(path).isEmpty()))
            ++trashed;
    }
    endBatch();
    return trashed;
}

int VaultController::setHiddenAll(const QStringList &paths, bool hidden)
{
    int changed = 0;
    beginBatch();
    for (const QString &path : paths)
        changed += setHidden(path, hidden) ? 1 : 0;
    endBatch();
    return changed;
}

int VaultController::setFavoriteAll(const QStringList &paths, bool favorite)
{
    if (!m_vault)
        return 0;
    int changed = 0;
    beginBatch();
    for (const QString &path : paths) {
        if (QFileInfo(m_vault->absolute(path)).isFile())
            changed += setFavorite(path, favorite) ? 1 : 0;
    }
    endBatch();
    return changed;
}

QStringList VaultController::removableTags(const QStringList &paths) const
{
    if (!m_vault)
        return {};
    QStringList found;
    for (const QString &path : paths) {
        if (Vault::isDataFile(path))
            continue;
        QString error;
        const std::optional<QString> text = notefile::read(m_vault->absolute(path), &error);
        if (!text)
            continue;
        // Read as tagAll() reads them: `tags`, else `tag`, each without one leading `#`.
        const QVariantMap meta = readFrontMatter(splitFrontMatter(*text).frontMatter);
        const QVariant written = meta.value(meta.contains(u"tags"_s) ? u"tags"_s : u"tag"_s);
        const QStringList tags = written.typeId() == QMetaType::QStringList ||
                                         written.typeId() == QMetaType::QVariantList
                                     ? written.toStringList()
                                     : written.toString().split(u',', Qt::SkipEmptyParts);
        for (QString tag : tags) {
            tag = tag.trimmed();
            if (tag.startsWith(u'#'))
                tag.remove(0, 1);
            if (!tag.isEmpty() && !found.contains(tag, Qt::CaseInsensitive))
                found.append(tag);
        }
    }
    found.sort(Qt::CaseInsensitive);
    return found;
}

int VaultController::tagAll(const QStringList &paths, const QString &tag, bool add)
{
    QString name = tag.trimmed();
    while (name.startsWith(u'#'))
        name.remove(0, 1);
    if (!m_vault || name.isEmpty())
        return 0;
    int changed = 0;
    beginBatch();
    for (const QString &path : paths) {
        if (!QFileInfo(m_vault->absolute(path)).isFile() || Vault::isDataFile(path))
            continue;
        const bool done = rewriteNote(
            path,
            [&name, add](const QString &text) -> std::optional<QString> {
                // `tag` is read as `tags` when there is no `tags`, so it is the key to change.
                const QVariantMap meta = readFrontMatter(splitFrontMatter(text).frontMatter);
                const QString key =
                    !meta.contains(u"tags"_s) && meta.contains(u"tag"_s) ? u"tag"_s : u"tags"_s;
                const QVariant written = meta.value(key);
                QStringList tags = written.typeId() == QMetaType::QStringList ||
                                           written.typeId() == QMetaType::QVariantList
                                       ? written.toStringList()
                                       : written.toString().split(u',', Qt::SkipEmptyParts);
                // As the index reads them: `#rope` in front matter is the tag rope.
                for (QString &each : tags) {
                    each = each.trimmed();
                    if (each.startsWith(u'#'))
                        each.remove(0, 1);
                }
                const bool has = tags.contains(name, Qt::CaseInsensitive);
                if (has == add)
                    return std::nullopt;
                if (add)
                    tags.append(name);
                else
                    tags.removeIf([&name](const QString &each) {
                        return each.compare(name, Qt::CaseInsensitive) == 0;
                    });
                return setFrontMatterKey(text, key, tags.isEmpty() ? QVariant() : QVariant(tags));
            },
            true);
        changed += done ? 1 : 0;
    }
    endBatch();
    return changed;
}

bool VaultController::replaceTaskText(const QString &path, const QString &from, const QString &to,
                                      bool *stale)
{
    // A note that cannot be read, as when it was renamed or deleted, has changed for good.
    *stale = true;
    const bool done = rewriteNote(path, [&from, &to, stale](const QString &text) {
        *stale = text != from;
        return *stale ? std::nullopt : std::optional(to);
    });
    if (done)
        return true;
    setProblem(*stale ? tr("That note has changed since, so the to-do was left as it is.")
                      : tr("Could not change %1.").arg(path));
    return false;
}

void VaultController::openAt(const QString &path, int line)
{
    setCurrent(path);
    if (line <= 0)
        return;
    QString text = m_currentText;
    text.remove(u'\r');
    if (text.startsWith(QChar(0xfeff)))
        text.remove(0, 1);
    Q_EMIT revealPosition(int(lineStart(text, line)));
}

void VaultController::resyncAfterRename(const QString &from, const QString &to)
{
    if (!QFileInfo::exists(m_vault->absolute(from)) && QFileInfo::exists(m_vault->absolute(to))) {
        moved(from, to);
        m_current = to;
        readCurrent();
    }
    m_index->update({from, to});
    reloadModels();
}

bool VaultController::trashCurrent()
{
    return trashNote(m_current, false);
}

QStringList VaultController::notesUsingAttachments(const QString &path) const
{
    if (!m_index || path.isEmpty())
        return {};
    QStringList notes = m_index->sourcesLinkingInto(Vault::assetsFolderFor(path));
    notes.removeAll(path);
    notes.sort();
    return notes;
}

bool VaultController::trashNote(const QString &path, bool keepAttachments)
{
    const QStringList hidden = hiddenUnder(path);
    const std::optional<QString> location = moveNoteToTrash(path, keepAttachments);
    if (!location)
        return false;
    Change change;
    change.kind = Change::Kind::Trash;
    change.path = path;
    change.location = *location;
    change.keepAttachments = keepAttachments;
    change.hidden = hidden;
    remember(change);
    return true;
}

std::optional<QString> VaultController::moveNoteToTrash(const QString &path, bool keepAttachments)
{
    if (!m_vault || !m_index || path.isEmpty())
        return std::nullopt;
    if (path == m_current)
        saveNow();
    QString error;
    QString location;
    if (!m_vault->trashNote(path, &error, keepAttachments, &location)) {
        qCWarning(lcVault) << "could not move" << path << "to the trash:" << error;
        setProblem(tr("Could not move the note to the trash: %1").arg(error));
        return std::nullopt;
    }
    forgetHistoryKept(path);
    m_index->update({path});
    if (path == m_current)
        setCurrent({});
    reloadModels();
    reloadTrash();
    return location;
}

bool VaultController::trashNotebook(const QString &path)
{
    const QStringList hidden = hiddenUnder(path);
    const std::optional<QString> location = moveNotebookToTrash(path);
    if (!location)
        return false;
    Change change;
    change.kind = Change::Kind::Notebook;
    change.path = path;
    change.location = *location;
    change.hidden = hidden;
    remember(change);
    return true;
}

std::optional<QString> VaultController::moveNotebookToTrash(const QString &path)
{
    if (!m_vault || !m_index || path.isEmpty())
        return std::nullopt;
    const auto inside = [&path](const QString &other) {
        return other == path || other.startsWith(path + u'/');
    };
    if (inside(m_current))
        saveNow();
    QStringList notes;
    for (const NoteInfo &note : m_index->notesIn(path))
        notes.append(note.path);
    QString error;
    QString location;
    if (!m_vault->trashFolder(path, &error, &location)) {
        qCWarning(lcVault) << "could not move" << path << "to the trash:" << error;
        setProblem(tr("Could not move the notebook to the trash: %1").arg(error));
        return std::nullopt;
    }
    forgetHistoryKept(path);
    m_index->update(notes);
    // Nothing goes on naming what is gone: the note shown, the list's notebook, the folds.
    if (inside(m_current))
        setCurrent({});
    if (inside(m_notes.notebook()))
        m_notes.setNotebook({});
    QStringList collapsed = m_settings.collapsedNotebooks();
    collapsed.removeIf(inside);
    m_settings.setCollapsedNotebooks(collapsed);
    if (m_watcher)
        m_watcher->start();
    reloadModels();
    reloadTrash();
    return location;
}

std::optional<QString> VaultController::bringNotebookBack(const QString &location,
                                                          const QString &path, bool *gone)
{
    *gone = !QFileInfo(location).isDir();
    if (!m_vault || !m_index || *gone) {
        if (*gone)
            setProblem(tr("That notebook is not in the trash any more."));
        return std::nullopt;
    }
    QString error;
    const std::optional<QString> back = VaultTrash(*m_vault).restoreFolder(location, path, &error);
    if (!back) {
        qCWarning(lcVault) << "could not restore" << path << error;
        setProblem(tr("Could not bring the notebook back: %1").arg(error));
        return std::nullopt;
    }
    // The notes in it as the vault lists them, which leaves out files in attachment folders.
    QStringList notes = m_vault->notes();
    notes.removeIf([&back](const QString &note) { return !note.startsWith(*back + u'/'); });
    m_index->update(notes);
    if (m_watcher)
        m_watcher->start();
    reloadModels();
    reloadTrash();
    return back;
}

int VaultController::notesInNotebook(const QString &path) const
{
    return m_index ? int(m_index->notesIn(path).size()) : 0;
}

QString VaultController::titleOf(const QString &path) const
{
    const std::optional<NoteInfo> info = m_index ? m_index->note(path) : std::nullopt;
    return info ? info->title : Vault::titleFromPath(path);
}

QString VaultController::linkTo(const QString &path) const
{
    if (!m_index || path.isEmpty())
        return {};
    QString title = titleOf(path);
    title.replace(u'[', u"\\["_s).replace(u']', u"\\]"_s);
    // From the vault's root, as GitHub and other editors read a leading slash, so the link
    // works pasted into a note in any folder.
    return u"[%1](%2)"_s.arg(title, u'/' + Vault::linkTarget({}, path));
}

QString VaultController::linkTargetTo(const QString &path) const
{
    return path.isEmpty() ? QString() : Vault::linkTarget(m_current, path);
}

bool VaultController::openWithDesktop(const QString &path) const
{
    // Only the vault's own files, as a card shows nothing else.
    return m_vault && !m_vault->relative(path).isEmpty() && QFileInfo(path).isFile() &&
           QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

QVariantMap VaultController::attachmentCard(const QString &path)
{
    const QFileInfo file(path);
    return {{u"name"_s, file.fileName()},
            {u"type"_s, QMimeDatabase().mimeTypeForFile(file).comment()},
            {u"size"_s, QLocale().formattedDataSize(file.size())}};
}

void VaultController::showInFiles(const QString &path) const
{
    if (!m_vault)
        return;
    const QString folder = Vault::isListed(path) ? Vault::notebookOf(path) : path;
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_vault->absolute(folder)));
}

QStringList VaultController::notebookPaths() const
{
    QStringList paths;
    if (m_vault) {
        for (const VaultEntry &entry : m_vault->entries()) {
            if (entry.folder)
                paths.append(entry.path);
        }
    }
    return paths;
}

bool VaultController::follow(const QString &target)
{
    if (!m_vault)
        return false;
    static const QRegularExpression scheme(u"^[A-Za-z][A-Za-z0-9+.-]*:"_s);
    if (scheme.match(target).hasMatch())
        return QDesktopServices::openUrl(QUrl(target));
    // One that fits two notes equally well is asked about rather than guessed.
    if (const QStringList choices = m_index->ambiguousTargets(target, m_current);
        !choices.isEmpty()) {
        Q_EMIT linkAmbiguous(target, choices);
        return true;
    }
    const QString path = m_index->resolve(target, m_current);
    if (Vault::isListed(path)) {
        setCurrent(path);
        return true;
    }
    if (!path.isEmpty())
        return QDesktopServices::openUrl(QUrl::fromLocalFile(m_vault->absolute(path)));
    // A link to a note that is not there yet makes it, where the link says, inside the vault; one
    // that is there but not a note Jot lists makes nothing.
    const std::optional<QString> wanted = Vault::notePathForLink(target, m_current);
    if (!wanted || QFileInfo::exists(m_vault->absolute(*wanted)))
        return false;
    const QString name = Vault::titleFromPath(*wanted);
    const QString folder = wanted->contains(u'/') ? wanted->section(u'/', 0, -2) : QString();
    if (!readyToLeave([this, target] { follow(target); }))
        return true;
    saveNow();
    QString error;
    // A day's daily note, as a day link names it, is made as Today's note is, from its template.
    const QDate day = QDate::fromString(name, Qt::ISODate);
    const std::optional<QString> created =
        isDailyNote(*wanted) && *wanted == dailyNotePath(*m_vault, day)
            ? makeDailyNote(*m_vault, day, QDateTime(day, QTime::currentTime()), &error)
            : m_vault->createNote(folder, name, QDateTime::currentDateTimeUtc(), &error);
    if (!created)
        return false;
    m_index->update({*created});
    reloadModels();
    setCurrent(*created);
    return true;
}

QStringList VaultController::ambiguousTargets(const QString &target) const
{
    return m_index ? m_index->ambiguousTargets(target, m_current) : QStringList();
}

QString VaultController::linkTargetFor(const QString &target, const QString &path) const
{
    return retarget(target, m_current, path);
}

QUrl VaultController::joplinProfile() const
{
    const QString database = joplinProfileDatabase();
    return database.isEmpty() ? QUrl() : QUrl::fromLocalFile(database);
}

namespace {

QVariantMap importFailed(const QString &why)
{
    return {{u"ok"_s, false}, {u"error"_s, why}};
}

std::optional<JoplinImport> runJoplinImport(const Vault &vault, const QString &file,
                                            const QString &folder, bool dryRun, QString *error,
                                            const std::function<void(int, int)> &progress = {})
{
    const std::optional<JoplinExport> from = readJoplin(file, error);
    if (!from)
        return std::nullopt;
    return jot::importJoplin(vault, *from, folder, dryRun, error, progress);
}

} // namespace

std::optional<QVariantMap> VaultController::importCannotStart(bool dryRun)
{
    if (!m_vault)
        return importFailed(tr("No notes folder is open."));
    // What is typed so far is saved first, so the import cannot pass it by; if it cannot be
    // saved, nothing is imported, as reading the note again afterwards would lose it.
    if (!dryRun) {
        saveNow();
        if (m_unsaved)
            return importFailed(
                tr("Could not save the note being edited, so nothing was imported."));
    }
    return std::nullopt;
}

QVariantList VaultController::frontMatterSuggestions(const QString &kind, const QString &key,
                                                     const QString &typed)
{
    QList<std::pair<QString, QString>> offered;
    // The note's own type, whose keys and values come first.
    const NoteParts parts = splitFrontMatter(m_currentText);
    const NoteType *type =
        parts.hasFrontMatter
            ? m_types.find(readFrontMatter(parts.frontMatter).value(u"type"_s).toString())
            : nullptr;
    const TypeProperty *property = type && kind != u"key" ? type->property(key) : nullptr;
    if (kind == u"key" && type) {
        for (const TypeProperty &each : type->properties)
            offered.append({each.key, tr("%1, a %2").arg(type->name, kindName(each.kind))});
    }
    if (property && property->kind == TypeProperty::Kind::Link)
        return typedLinkSuggestions(property->linkType, typed);
    if (property && property->kind == TypeProperty::Kind::Choice) {
        for (const QString &choice : property->choices)
            offered.append({choice, {}});
    } else if (property && property->kind == TypeProperty::Kind::Checkbox) {
        offered = {{u"true"_s, {}}, {u"false"_s, {}}};
    } else if (property && property->kind == TypeProperty::Kind::Date) {
        offered = {{QDate::currentDate().toString(Qt::ISODate), tr("Today")}};
    } else if (kind == u"key") {
        offered += {{u"title"_s, tr("Title, when the file name cannot hold it")},
                    {u"tags"_s, tr("Tags, as a list")},
                    {u"aliases"_s, tr("Other names links can use")},
                    {u"created"_s, tr("When the note was made")},
                    {u"type"_s, tr("The note's type")},
                    {u"target"_s, tr("Words the note is to reach")},
                    {u"lang"_s, tr("The language spelling is checked in")},
                    {u"tasks"_s, tr("off keeps its checkboxes out of Tasks")}};
        if (!m_frontMatterKeys && m_vault && m_index) {
            QHash<QString, int> uses;
            for (const NoteInfo &note : m_index->notesIn({})) {
                QString ignored;
                const std::optional<QString> text =
                    notefile::read(m_vault->absolute(note.path), &ignored);
                if (!text)
                    continue;
                const NoteParts parts = splitFrontMatter(*text);
                if (parts.hasFrontMatter) {
                    for (const QString &each : readFrontMatter(parts.frontMatter).keys())
                        ++uses[each];
                }
            }
            QStringList keys = uses.keys();
            std::ranges::sort(keys, [&uses](const QString &a, const QString &b) {
                return uses[a] != uses[b] ? uses[a] > uses[b] : a < b;
            });
            m_frontMatterKeys = keys;
        }
        for (const QString &each : m_frontMatterKeys.value_or(QStringList())) {
            if (std::ranges::none_of(offered,
                                     [&each](const auto &known) { return known.first == each; }))
                offered.append({each, tr("Used in other notes")});
        }
    } else if (key == u"tags" || key == u"tag") {
        for (const QString &tag : m_index ? m_index->tags() : QStringList())
            offered.append({tag, {}});
    } else if (key == u"type") {
        // The vault's types, then any other type notes name.
        for (const NoteType &each : m_types.all())
            offered.append({each.name, tr("A type of the vault's")});
        QStringList types;
        for (const NoteInfo &note : m_index ? m_index->notesIn({}) : QList<NoteInfo>()) {
            if (!note.type.isEmpty() && !m_types.find(note.type) &&
                !types.contains(note.type, Qt::CaseInsensitive))
                types.append(note.type);
        }
        types.sort(Qt::CaseInsensitive);
        for (const QString &each : std::as_const(types))
            offered.append({each, tr("Used in other notes")});
    } else if (key == u"tasks") {
        offered = {{u"off"_s, tr("Keep its checkboxes out of Tasks")},
                   // What a note without the key does.
                   {u"on"_s, tr("List its checkboxes in Tasks (default)")}};
    } else if (key == u"created") {
        const QDateTime now = QDateTime::currentDateTime();
        offered = {{now.date().toString(Qt::ISODate), tr("Today")},
                   {now.toOffsetFromUtc(now.offsetFromUtc()).toString(Qt::ISODate), tr("Now")}};
    }
    QVariantList found;
    QVariantList inside;
    for (const auto &[text, detail] : std::as_const(offered)) {
        if (text.compare(typed, Qt::CaseInsensitive) == 0)
            continue;
        const QVariantMap item{{u"text"_s, text}, {u"detail"_s, detail}};
        if (text.startsWith(typed, Qt::CaseInsensitive))
            found.append(item);
        else if (typed.size() > 1 && text.contains(typed, Qt::CaseInsensitive))
            inside.append(item);
    }
    found.append(inside);
    return found.mid(0, 8);
}

QVariantList VaultController::typedLinkSuggestions(const QString &type, const QString &typed) const
{
    // What is typed may start the link already, as "[[Ma.
    QString words = typed;
    words.remove(QRegularExpression(u"^[\"']?(\\[\\[)?"_s));
    QVariantList found;
    QVariantList inside;
    for (const NoteInfo &note : m_index ? m_index->shownIn({}) : QList<NoteInfo>()) {
        if (note.path == m_current || (!type.isEmpty() && !m_types.isA(note.type, type)))
            continue;
        const QVariantMap item{{u"text"_s, u"\"[[%1]]\""_s.arg(note.title)},
                               {u"detail"_s, note.type},
                               {u"type"_s, note.type}};
        if (note.title.startsWith(words, Qt::CaseInsensitive))
            found.append(item);
        else if (words.size() > 1 && note.title.contains(words, Qt::CaseInsensitive))
            inside.append(item);
    }
    found.append(inside);
    return found.mid(0, 8);
}

QVariantMap VaultController::importJoplin(const QUrl &file, const QString &folder, bool dryRun)
{
    if (const std::optional<QVariantMap> failed = importCannotStart(dryRun))
        return *failed;
    QString error;
    const std::optional<JoplinImport> done =
        runJoplinImport(*m_vault, file.toLocalFile(), folder, dryRun, &error);
    return joplinFinished(file.toLocalFile(), dryRun, true, done, error);
}

void VaultController::startJoplinImport(const QUrl &file, const QString &folder, bool dryRun)
{
    if (m_joplinThread)
        return;
    if (const std::optional<QVariantMap> failed = importCannotStart(dryRun)) {
        Q_EMIT joplinImportFinished(*failed);
        return;
    }
    m_joplinDone = 0;
    m_joplinTotal = 0;
    const Vault vault = *m_vault;
    const QString path = file.toLocalFile();
    m_joplinThread = QThread::create([this, vault, path, folder, dryRun] {
        const auto progress = [this](int done, int total) {
            QMetaObject::invokeMethod(
                this,
                [this, done, total] {
                    m_joplinDone = done;
                    m_joplinTotal = total;
                    Q_EMIT joplinImportChanged();
                },
                Qt::QueuedConnection);
        };
        QString error;
        const std::optional<JoplinImport> done =
            runJoplinImport(vault, path, folder, dryRun, &error, progress);
        QMetaObject::invokeMethod(
            this,
            [this, root = vault.root(), path, dryRun, done, error] {
                m_joplinThread->wait();
                m_joplinThread = nullptr;
                const bool sameVault = m_vault && m_vault->root() == root;
                const QVariantMap summary = joplinFinished(path, dryRun, sameVault, done, error);
                Q_EMIT joplinImportChanged();
                Q_EMIT joplinImportFinished(summary);
            },
            Qt::QueuedConnection);
    });
    connect(m_joplinThread, &QThread::finished, m_joplinThread, &QObject::deleteLater);
    m_joplinThread->start(QThread::LowPriority);
    Q_EMIT joplinImportChanged();
}

QVariantMap VaultController::joplinFinished(const QString &file, bool dryRun, bool sameVault,
                                            const std::optional<JoplinImport> &done,
                                            const QString &error)
{
    // Even a failed import may have written some notes, which the lists should show.
    if (!dryRun && sameVault)
        takeImportedFiles();
    if (!done) {
        qCWarning(lcVault) << "could not import" << file << error;
        return importFailed(error);
    }
    QStringList keptEdits;
    QStringList notBroughtBack;
    for (const auto &note : done->notes) {
        if (note.outcome == JoplinImport::Outcome::ChangedInJot)
            keptEdits.append(note.path);
        else if (note.outcome == JoplinImport::Outcome::Removed)
            notBroughtBack.append(note.path);
    }
    const QString source = file == joplinProfileDatabase()
                               ? tr("From the Joplin app on this computer")
                               : tr("From %1").arg(QFileInfo(file).fileName());
    return {{u"ok"_s, true},
            {u"source"_s, source},
            {u"created"_s, done->count(JoplinImport::Outcome::Created)},
            {u"updated"_s, done->count(JoplinImport::Outcome::Updated)},
            {u"unchanged"_s, done->count(JoplinImport::Outcome::Unchanged)},
            {u"notebooks"_s, int(done->notebooks.size())},
            {u"attachments"_s, done->attachments},
            {u"versions"_s, done->versions},
            {u"keptEdits"_s, keptEdits},
            {u"notBroughtBack"_s, notBroughtBack},
            {u"skipped"_s, done->skipped}};
}

void VaultController::takeImportedFiles()
{
    m_index->refresh();
    if (m_watcher)
        m_watcher->start();
    reloadModels();
    // The watcher was restarted, so it will not report what the import wrote, even one that
    // failed partway: if it changed the note shown, that is taken in as any outside edit is,
    // merging with what was typed while it ran, or the next keystroke would save over it.
    if (!m_current.isEmpty()) {
        QString ignored;
        if (const std::optional<QString> theirs =
                notefile::read(m_vault->absolute(m_current), &ignored);
            theirs && *theirs != m_savedText) {
            if (m_unsaved)
                takeOutsideEdit(*theirs);
            else
                readCurrent();
        }
    }
}

void VaultController::startTodoistImport(const QString &token, bool dryRun)
{
    if (m_todoistThread)
        return;
    if (const std::optional<QVariantMap> failed = importCannotStart(dryRun)) {
        Q_EMIT todoistImportFinished(*failed);
        return;
    }
    const Vault vault = *m_vault;
    // The keyring and Todoist are both waited on here, off the window's thread.
    m_todoistThread = QThread::create([this, vault, token = token.trimmed(), dryRun] {
        QVariantMap summary;
        QString error;
        QString use = token;
        if (use.isEmpty())
            use = secrets::read(kTodoistTokenKey, &error).value_or(QString());
        bool refused = false;
        // Whether the token is in the keyring now: one read from it is, one pasted once kept.
        bool kept = token.isEmpty();
        std::optional<TodoistImport> done;
        if (use.isEmpty()) {
            summary = importFailed(tr("Paste your Todoist API token to import."));
            summary.insert(u"needsToken"_s, true);
        } else if (const std::optional<QByteArray> reply =
                       fetchTodoistSync(use, &error, kTodoistSyncUrl, &refused);
                   !reply) {
            summary = importFailed(error);
            summary.insert(u"needsToken"_s, refused);
        } else {
            // Kept once Todoist has taken it, so a mistyped one is never kept.
            if (!token.isEmpty()) {
                QString why;
                kept = secrets::write(kTodoistTokenKey, token, &why);
                if (!kept)
                    qCWarning(lcVault) << "could not keep the Todoist token:" << why;
            }
            if (const std::optional<TodoistData> from = readTodoistSync(*reply, &error))
                done = importTodoist(vault, *from, dryRun, &error);
            if (!done)
                summary = importFailed(error);
        }
        QMetaObject::invokeMethod(
            this,
            [this, root = vault.root(), dryRun, done, summary, kept]() mutable {
                m_todoistThread->wait();
                m_todoistThread = nullptr;
                const bool sameVault = m_vault && m_vault->root() == root;
                if (!dryRun && sameVault && done)
                    takeImportedFiles();
                if (done) {
                    using Outcome = TodoistImport::Outcome;
                    QStringList keptEdits;
                    QStringList notBroughtBack;
                    int tasks = 0;
                    for (const auto &note : done->notes) {
                        tasks += note.tasks;
                        if (note.outcome == Outcome::ChangedInJot)
                            keptEdits.append(note.path);
                        else if (note.outcome == Outcome::Removed)
                            notBroughtBack.append(note.path);
                    }
                    summary = {{u"ok"_s, true},
                               {u"created"_s, done->count(Outcome::Created)},
                               {u"updated"_s, done->count(Outcome::Updated)},
                               {u"unchanged"_s, done->count(Outcome::Unchanged)},
                               {u"notebooks"_s, int(done->notebooks.size())},
                               {u"tasks"_s, tasks},
                               {u"inboxTasks"_s, done->inboxTasks},
                               {u"inboxPath"_s, done->inboxPath},
                               {u"keptEdits"_s, keptEdits},
                               {u"notBroughtBack"_s, notBroughtBack},
                               {u"skipped"_s, done->skipped},
                               {u"tokenKept"_s, kept}};
                } else {
                    qCWarning(lcVault)
                        << "could not import from Todoist" << summary.value(u"error"_s).toString();
                }
                Q_EMIT todoistImportChanged();
                Q_EMIT todoistImportFinished(summary);
            },
            Qt::QueuedConnection);
    });
    connect(m_todoistThread, &QThread::finished, m_todoistThread, &QObject::deleteLater);
    m_todoistThread->start(QThread::LowPriority);
    Q_EMIT todoistImportChanged();
}

bool VaultController::forgetTodoistToken()
{
    QString why;
    if (secrets::remove(kTodoistTokenKey, &why))
        return true;
    qCWarning(lcVault) << "could not forget the Todoist token:" << why;
    return false;
}

void VaultController::updateSyncPending()
{
    // Before a sync here, what changed since the vault opened adds to what had before it.
    const std::optional<LocalChanges> &before = m_sync.changedBefore();
    const bool syncedHere = m_sync.syncedFrom().isValid();
    const QDateTime since = syncedHere ? m_sync.syncedFrom() : m_sync.openedAt();
    if (!m_index || (!syncedHere && !before)) {
        m_sync.setWaiting({});
        return;
    }
    // Changed after the last sync began, other than by it, so the next sends it.
    const qint64 after = since.toMSecsSinceEpoch() * 1000000;
    const QStringList written = m_sync.written();
    const QList<NoteInfo> notes = m_index->notesIn({});
    // The notes there should be, had nothing been made, moved or deleted here: those there when
    // it ended, with what it wrote as the files have it now, as the index may catch up later.
    QSet<QString> expected = m_syncedPaths;
    for (const QString &path : written) {
        if (QFileInfo(m_vault->absolute(path)).isFile())
            expected.insert(path);
        else
            expected.remove(path);
    }
    QSet<QString> now;
    for (const NoteInfo &note : notes)
        now.insert(note.path);
    // One the sync wrote counts once changed after it ended.
    const qint64 ended = m_sync.lastSynced().toMSecsSinceEpoch() * 1000000;
    QStringList waiting;
    for (const NoteInfo &note : notes) {
        if (!expected.contains(note.path) ||
            note.modified > (written.contains(note.path) ? ended : after))
            waiting.append(note.path);
    }
    QSet<QString> gone = expected - now;
    if (!syncedHere) {
        for (const QString &path : before->changed) {
            if (now.contains(path) && !waiting.contains(path))
                waiting.append(path);
        }
        for (const QString &path : before->deleted) {
            if (Vault::isListed(path) && !now.contains(path))
                gone.insert(path);
        }
    }
    for (const QString &path : std::as_const(gone))
        waiting.append(tr("%1 (deleted)").arg(path));
    waiting.sort(Qt::CaseInsensitive);
    m_sync.setWaiting(waiting);
}

void VaultController::restoreSetAsideTypes(bool failed)
{
    if (!m_vault || m_setAsideTypes.isEmpty())
        return;
    // Types that came in with the sync are another computer's set, which stands as it is; with
    // none, or no sync, the starters set aside go back.
    QStringList arrived = NoteTypes::fileIds(m_vault->root());
    for (const QString &kept : std::as_const(m_keptTypes))
        arrived.removeAll(kept);
    if (failed || arrived.isEmpty()) {
        QDir().mkpath(m_vault->absolute(NoteTypes::kFolder));
        for (const QString &id : std::as_const(m_setAsideTypes)) {
            const QString path = m_vault->absolute(NoteTypes::kFolder + u'/' + id + u".yaml"_s);
            QSaveFile file(path);
            if (!QFileInfo::exists(path) && file.open(QIODevice::WriteOnly)) {
                file.write(NoteTypes::starterText(id).toUtf8());
                file.commit();
            }
        }
    }
    m_setAsideTypes.clear();
    m_keptTypes.clear();
    readTypes();
}

void VaultController::seedTypes()
{
    if (!m_vault || !m_vault->writable() ||
        QFileInfo::exists(m_vault->absolute(NoteTypes::kFolder)))
        return;
    if (QString why; !NoteTypes::writeStartersIfMissing(m_vault->root(), &why))
        qCWarning(lcVault) << "could not write the starter types:" << why;
    readTypes();
}

void VaultController::readTypes()
{
    if (const QStringList watched = m_typesWatcher.files() + m_typesWatcher.directories();
        !watched.isEmpty())
        m_typesWatcher.removePaths(watched);
    m_types = m_vault ? NoteTypes::read(m_vault->root()) : NoteTypes();
    if (m_vault) {
        // The folder for files coming and going, and the files for edits to them.
        const QString folder = m_vault->absolute(NoteTypes::kFolder);
        if (QFileInfo::exists(folder)) {
            m_typesWatcher.addPath(folder);
            const QStringList files = QDir(folder).entryList({u"*.yaml"_s}, QDir::Files);
            for (const QString &file : files)
                m_typesWatcher.addPath(folder + u'/' + file);
        } else {
            m_typesWatcher.addPath(m_vault->absolute(u".jot"_s));
        }
    }
    Q_EMIT typesChanged();
}

QVariantMap VaultController::searchWordAt(const QString &text, int cursor)
{
    const SearchWordAt at = jot::searchWordAt(text, cursor);
    return {{u"key"_s, at.key},
            {u"typed"_s, at.typed},
            {u"start"_s, int(at.start)},
            {u"end"_s, int(at.end)}};
}

QVariantMap VaultController::searchWithWord(const QString &text, int cursor, const QString &word)
{
    const SearchWordAt at = jot::searchWordAt(text, cursor);
    return {{u"search"_s, text.left(at.start) + word + text.mid(at.end)},
            {u"cursor"_s, int(at.start + word.size())}};
}

QVariantList VaultController::searchSuggestions(const QString &text, int cursor) const
{
    if (!m_index)
        return {};
    SearchVocabulary words;
    words.keys = m_index->propertyKeys();
    words.tags = m_index->tags();
    words.notebooks = m_index->noteCounts().keys();
    words.notebooks.sort(Qt::CaseInsensitive);
    for (const NoteType &type : m_types.all())
        words.types << type.name;
    words.values = [this](const QString &key) {
        QStringList values;
        for (const QStringList &each : m_index->propertyValues(key)) {
            for (const QString &value : each) {
                if (!values.contains(value, Qt::CaseInsensitive))
                    values << value;
            }
        }
        values.sort(Qt::CaseInsensitive);
        return values;
    };
    QVariantList found;
    for (const SearchSuggestion &each : jot::searchSuggestions(text, cursor, words))
        found.append(QVariantMap{{u"text"_s, each.text},
                                 {u"detail"_s, each.detail},
                                 {u"search"_s, each.appliedTo(text)},
                                 {u"cursor"_s, each.cursorAfter()}});
    return found;
}

QVariantMap VaultController::typeLooks() const
{
    QVariantMap looks;
    for (const NoteType &type : m_types.all()) {
        const QVariantMap look{
            {u"name"_s, type.name}, {u"icon"_s, type.icon}, {u"color"_s, type.color}};
        looks.insert(type.id.toLower(), look);
        looks.insert(type.name.toLower(), look);
    }
    return looks;
}

QVariantList VaultController::noteTypeList() const
{
    QVariantList list;
    for (const NoteType &type : m_types.all()) {
        list.append(QVariantMap{{u"id"_s, type.id},
                                {u"name"_s, type.name},
                                {u"icon"_s, type.icon},
                                {u"color"_s, type.color},
                                {u"problems"_s, m_types.problems(type.id).size()}});
    }
    return list;
}

QVariantMap VaultController::typeUse() const
{
    QHash<QString, std::pair<int, int>> use;
    for (const NoteInfo &note : m_index ? m_index->notesIn({}) : QList<NoteInfo>()) {
        const NoteType *type = m_types.find(note.type);
        if (!type)
            continue;
        ++use[type->id].first;
        QString ignored;
        const std::optional<QString> text = notefile::read(m_vault->absolute(note.path), &ignored);
        const auto typeOf = [this, &note](const QString &target) -> std::optional<QString> {
            const QString path = m_index->resolve(target, note.path);
            const std::optional<NoteInfo> linked =
                path.isEmpty() ? std::nullopt : m_index->note(path);
            return linked ? std::optional(linked->type) : std::nullopt;
        };
        if (text && !noteTypeProblems(*text, m_types, typeOf).isEmpty())
            ++use[type->id].second;
    }
    QVariantMap counts;
    for (auto it = use.cbegin(); it != use.cend(); ++it) {
        counts.insert(it.key(), QVariantMap{{u"notes"_s, it.value().first},
                                            {u"breaking"_s, it.value().second}});
    }
    return counts;
}

namespace {

/// The template of `type` with its variables filled in for a note titled `title`, or nothing
/// when it has none that can be read.
std::optional<QString> typeTemplate(const Vault &vault, const NoteType &type, const QString &title)
{
    if (type.templatePath.isEmpty())
        return std::nullopt;
    // Only a note in the vault, so a type file never reads text from elsewhere on the computer.
    // Both resolved, so a vault reached through a link still holds its own templates.
    const QString path =
        QFileInfo(vault.absolute(QDir::cleanPath(type.templatePath))).canonicalFilePath();
    const QString root = QFileInfo(vault.root()).canonicalFilePath();
    if (path.isEmpty() || root.isEmpty() || !path.startsWith(root + u'/'))
        return std::nullopt;
    QString ignored;
    const std::optional<QString> pattern = notefile::read(path, &ignored);
    if (!pattern)
        return std::nullopt;
    return fillTemplate(*pattern, title, QDateTime::currentDateTime());
}

/// Whether `text` holds nothing but white space.
bool blank(QStringView text)
{
    return std::ranges::all_of(text, [](QChar c) { return c.isSpace(); });
}

/// `note` with `body` after its text, a blank line between.
QString withBody(QString note, QStringView body)
{
    while (!body.isEmpty() && (body.front() == u'\n' || body.front() == u'\r'))
        body = body.sliced(1);
    if (blank(splitFrontMatter(note).body)) {
        while (note.endsWith(u'\n') && !note.endsWith(u"---\n"))
            note.chop(1);
        if (!note.endsWith(u'\n') && !note.isEmpty())
            note += u'\n';
        return note + body.toString();
    }
    while (note.endsWith(u'\n'))
        note.chop(1);
    return note + u"\n\n"_s + body.toString();
}

} // namespace

QVariantMap VaultController::setType(const QString &name)
{
    if (!m_vault || m_current.isEmpty())
        return {};
    const NoteType *type = m_types.find(name);
    const QString written = type ? type->name : name.trimmed();
    QString text = setFrontMatterKey(m_currentText, u"type"_s,
                                     written.isEmpty() ? QVariant() : QVariant(written));
    bool offer = false;
    if (const std::optional<QString> filled =
            type ? typeTemplate(*m_vault, *type, currentTitle()) : std::nullopt) {
        const NoteParts pattern = splitFrontMatter(*filled);
        text = withTemplateKeys(text, *filled, {u"type"_s, u"title"_s, u"created"_s});
        if (!blank(pattern.body)) {
            if (blank(splitFrontMatter(text).body))
                text = withBody(text, pattern.body);
            else
                offer = true;
        }
    }
    // As an edit the editor takes in place, so its own undo keeps working.
    rewriteNote(m_current, [&text](const QString &) { return std::optional(text); }, true);
    return {{u"offerTemplate"_s, offer}, {u"type"_s, written}};
}

void VaultController::setNoteProperty(const QString &key, const QVariant &value)
{
    if (!m_vault || m_current.isEmpty() || key.trimmed().isEmpty())
        return;
    const QVariantMap keys = readFrontMatter(splitFrontMatter(m_currentText).frontMatter);
    const NoteType *type = m_types.find(keys.value(u"type"_s).toString());
    const TypeProperty *property = type ? type->property(key) : nullptr;
    const bool link = property && property->kind == TypeProperty::Kind::Link;
    QVariant written;
    if (value.typeId() == QMetaType::Bool) {
        written = value;
    } else if (property ? property->list : keys.value(key).typeId() == QMetaType::QStringList) {
        QStringList items;
        for (const QString &item : listItems(value.toString()))
            items.append(link ? linkValue(item) : item);
        if (!items.isEmpty())
            written = items;
    } else if (const QString text = value.toString().trimmed(); !text.isEmpty()) {
        written = link ? linkValue(text) : text;
        // A key no type names keeps true or false as YAML reads them, not as quoted words.
        if (!property && (text == u"true" || text == u"false"))
            written = text == u"true";
    }
    const QString text = setFrontMatterKey(m_currentText, key.trimmed(), written);
    rewriteNote(m_current, [&text](const QString &) { return std::optional(text); }, true);
}

bool VaultController::changeBody(const std::function<QString(const QString &, int)> &change)
{
    if (!m_vault || !m_vault->writable() || m_current.isEmpty() || Vault::isDataFile(m_current))
        return false;
    const NoteParts parts = splitFrontMatter(m_currentText);
    const int offset = int(parts.body.data() - m_currentText.constData());
    const QString body = parts.body.toString();
    // The cursor is in the editor's text, which has plain \n lines and no byte order mark.
    int cursor = m_currentText.startsWith(QChar(0xfeff)) ? 1 : 0;
    for (int left = m_cursorPosition; left > 0 && cursor < m_currentText.size(); --left)
        cursor += m_currentText.at(cursor) == u'\r' && cursor + 1 < m_currentText.size() &&
                          m_currentText.at(cursor + 1) == u'\n'
                      ? 2
                      : 1;
    const QString changed = change(body, std::max(0, cursor - offset));
    if (changed == body)
        return false;
    const QString text = m_currentText.first(offset) + changed;
    return rewriteNote(m_current, [&text](const QString &) { return std::optional(text); }, true);
}

bool VaultController::moveTicked()
{
    return changeBody([](const QString &body, int) { return moveTickedToEnd(body); });
}

bool VaultController::removeTickedToDos()
{
    return changeBody([](const QString &body, int) { return removeTicked(body); });
}

bool VaultController::untickAllToDos()
{
    return changeBody([](const QString &body, int) { return untickAll(body); });
}

bool VaultController::sortListAtCursor()
{
    return changeBody([](const QString &body, int at) { return sortList(body, at); });
}

void VaultController::applyTypeTemplate()
{
    const NoteParts parts = splitFrontMatter(m_currentText);
    const NoteType *type =
        parts.hasFrontMatter
            ? m_types.find(readFrontMatter(parts.frontMatter).value(u"type"_s).toString())
            : nullptr;
    if (!m_vault || !type)
        return;
    if (const std::optional<QString> filled = typeTemplate(*m_vault, *type, currentTitle())) {
        const QString text = withBody(m_currentText, splitFrontMatter(*filled).body);
        rewriteNote(m_current, [&text](const QString &) { return std::optional(text); }, true);
    }
}

QString VaultController::newNoteOfType(const QString &name)
{
    const NoteType *type = m_types.find(name);
    if (!m_vault || !type || !readyToLeave([this, name] { newNoteOfType(name); }))
        return {};
    saveNow();
    QString error;
    const QString folder = m_notes.tag().isEmpty() ? m_notes.notebook() : QString();
    const std::optional<QString> made =
        m_vault->createNote(folder, tr("Untitled"), QDateTime::currentDateTimeUtc(), &error);
    std::optional<QString> text =
        made ? notefile::read(m_vault->absolute(*made), &error) : std::nullopt;
    if (text) {
        if (const std::optional<QString> filled =
                typeTemplate(*m_vault, *type, Vault::titleFromPath(*made)))
            text = noteFromTemplate(*text, *filled);
        text = setFrontMatterKey(*text, u"type"_s, type->name);
    }
    if (!made || !text || !notefile::write(m_vault->absolute(*made), *text, &error)) {
        qCWarning(lcVault) << "could not make a note of type" << name << error;
        setProblem(tr("Could not make the note: %1").arg(error));
        return {};
    }
    m_index->update({*made});
    reloadModels();
    setCurrent(*made);
    return *made;
}

QString VaultController::newType(const QString &name)
{
    const QString wanted = name.trimmed();
    if (!m_vault || !m_vault->writable() || wanted.isEmpty())
        return {};
    if (const NoteType *existing = m_types.find(wanted))
        return NoteTypes::kFolder + u'/' + existing->id + u".yaml"_s;
    QString id = wanted.toLower();
    id.replace(QRegularExpression(u"[^\\w]+"_s), u"-"_s);
    id.remove(QRegularExpression(u"^-+|-+$"_s));
    if (id.isEmpty())
        id = u"type"_s;
    const QString folder = m_vault->absolute(NoteTypes::kFolder);
    QDir().mkpath(folder);
    QString path = NoteTypes::kFolder + u'/' + id + u".yaml"_s;
    for (int n = 2; QFileInfo::exists(m_vault->absolute(path)); ++n)
        path = NoteTypes::kFolder + u'/' + id + u'-' + QString::number(n) + u".yaml"_s;
    NoteType fresh;
    fresh.name = wanted;
    QSaveFile file(m_vault->absolute(path));
    if (!file.open(QIODevice::WriteOnly) || file.write(NoteTypes::fileText(fresh).toUtf8()) < 0 ||
        !file.commit()) {
        setProblem(tr("Could not make the type: %1").arg(file.errorString()));
        return {};
    }
    readTypes();
    return path;
}

void VaultController::openType(const QString &id)
{
    if (m_vault && !id.isEmpty())
        setCurrent(NoteTypes::kFolder + u'/' + id + u".yaml"_s);
}

bool VaultController::deleteType(const QString &id)
{
    if (!m_vault || !m_vault->writable() || id.isEmpty())
        return false;
    const QString path = NoteTypes::kFolder + u'/' + id + u".yaml"_s;
    if (m_current == path)
        setCurrent({});
    QFile file(m_vault->absolute(path));
    const bool removed = file.remove();
    if (!removed)
        setProblem(tr("Could not delete the type: %1").arg(file.errorString()));
    readTypes();
    return removed;
}

QVariantMap VaultController::typeForm(const QString &id) const
{
    const QString text = typeFileText(id);
    const NoteType type = NoteTypes::readFile(id, text);
    QVariantList properties;
    for (const TypeProperty &property : type.properties) {
        properties.append(QVariantMap{{u"key"_s, property.key},
                                      {u"kind"_s, kindName(property.kind)},
                                      {u"list"_s, property.list},
                                      {u"choices"_s, property.choices.join(u", "_s)},
                                      {u"linkType"_s, property.linkType}});
    }
    return {{u"id"_s, id},
            {u"name"_s, type.name},
            {u"icon"_s, type.icon},
            {u"color"_s, type.color},
            {u"extends"_s, type.extends},
            {u"template"_s, type.templatePath},
            {u"properties"_s, properties},
            // Written back from the form, the file would lose anything it does not show, such
            // as a comment or a line it cannot read, so then only its YAML is edited.
            {u"editable"_s, NoteTypes::fileText(type) == text},
            // What the form was read from, so a save after the file changed is refused.
            {u"basis"_s, text}};
}

bool VaultController::saveTypeForm(const QString &id, const QVariantMap &form)
{
    if (!m_vault || !m_vault->writable() || id.isEmpty())
        return false;
    // The file open in the editor is saved first, so what was typed there counts as a change.
    if (m_current == NoteTypes::kFolder + u'/' + id + u".yaml"_s)
        saveNow();
    if (form.contains(u"basis"_s) && form.value(u"basis"_s).toString() != typeFileText(id)) {
        setProblem(
            tr("The type %1 changed since the form showed it, so look at it again.").arg(id));
        return false;
    }
    if (!typeForm(id).value(u"editable"_s).toBool()) {
        setProblem(tr("The type %1 has more in its file than the form shows, so edit it as YAML.")
                       .arg(id));
        return false;
    }
    NoteType type;
    type.id = id;
    type.name = form.value(u"name"_s).toString().trimmed();
    type.icon = form.value(u"icon"_s).toString();
    type.color = form.value(u"color"_s).toString();
    type.extends = form.value(u"extends"_s).toString();
    type.templatePath = form.value(u"template"_s).toString();
    const QStringList kinds = propertyKinds();
    for (const QVariant &each : form.value(u"properties"_s).toList()) {
        const QVariantMap row = each.toMap();
        TypeProperty property;
        property.key = row.value(u"key"_s).toString().trimmed();
        if (property.key.isEmpty())
            continue;
        property.kind = TypeProperty::Kind(
            std::max<qsizetype>(0, kinds.indexOf(row.value(u"kind"_s).toString())));
        property.list = row.value(u"list"_s).toBool();
        property.linkType = row.value(u"linkType"_s).toString().trimmed();
        for (const QString &choice : row.value(u"choices"_s).toString().split(u',')) {
            if (!choice.trimmed().isEmpty())
                property.choices.append(choice.trimmed());
        }
        type.properties.append(property);
    }
    // Two types by one name could not be told apart, nor the notes of each.
    if (const NoteType *other = m_types.find(type.name); other && other->id != id) {
        setProblem(tr("Another type is already called %1.").arg(type.name));
        return false;
    }
    const NoteType *before = m_types.find(id);
    const QString oldName = before ? before->name : QString();
    if (!writeTypeFile(id, NoteTypes::fileText(type)))
        return false;
    // The type's notes say its name, so they follow it to the new one.
    if (!oldName.isEmpty() && !type.name.isEmpty() &&
        oldName.compare(type.name, Qt::CaseInsensitive) != 0 && m_index) {
        QStringList missed;
        for (const NoteInfo &note : m_index->notesIn({})) {
            if (note.type.trimmed().compare(oldName, Qt::CaseInsensitive) != 0)
                continue;
            const QString name = type.name;
            if (!rewriteNote(
                    note.path,
                    [&name](const QString &text) {
                        return std::optional(setFrontMatterKey(text, u"type"_s, name));
                    },
                    false))
                missed.append(note.title);
        }
        // Those that could not be written still name the old type, which is said, not hidden.
        if (!missed.isEmpty())
            setProblem(tr("Could not give %1 the type's new name, so they still say %2.")
                           .arg(missed.join(u", "_s), oldName));
        renameInOtherTypes(id, oldName, type.name);
    }
    return true;
}

void VaultController::renameInOtherTypes(const QString &id, const QString &from, const QString &to)
{
    const auto names = [&from, &id](const QString &name) {
        return name.trimmed().compare(from, Qt::CaseInsensitive) == 0 &&
               name.trimmed().compare(id, Qt::CaseInsensitive) != 0;
    };
    QStringList stuck;
    for (const NoteType &other : m_types.all()) {
        if (other.id == id)
            continue;
        const QString text = typeFileText(other.id);
        NoteType own = NoteTypes::readFile(other.id, text);
        bool changed = false;
        if (names(own.extends)) {
            own.extends = to;
            changed = true;
        }
        for (TypeProperty &property : own.properties) {
            if (names(property.linkType)) {
                property.linkType = to;
                changed = true;
            }
        }
        if (!changed)
            continue;
        // A file the form could not write back as it is is left for its YAML.
        if (NoteTypes::fileText(NoteTypes::readFile(other.id, text)) == text)
            writeTypeFile(other.id, NoteTypes::fileText(own));
        else
            stuck.append(other.name);
    }
    if (!stuck.isEmpty())
        setProblem(tr("%1 still name %2 in their files, so change them as YAML.")
                       .arg(stuck.join(u", "_s), from));
}

QString VaultController::typeFileText(const QString &id) const
{
    if (!m_vault || id.isEmpty())
        return {};
    QFile file(m_vault->absolute(NoteTypes::kFolder + u'/' + id + u".yaml"_s));
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

bool VaultController::writeTypeFile(const QString &id, const QString &text)
{
    if (!m_vault || !m_vault->writable() || id.isEmpty())
        return false;
    // The file open in the editor keeps what was typed into it until now, then shows this.
    const QString path = NoteTypes::kFolder + u'/' + id + u".yaml"_s;
    const bool shown = m_current == path;
    if (shown)
        saveNow();
    QDir().mkpath(m_vault->absolute(NoteTypes::kFolder));
    QSaveFile file(m_vault->absolute(path));
    if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0 || !file.commit()) {
        setProblem(tr("Could not write the type: %1").arg(file.errorString()));
        return false;
    }
    readTypes();
    if (shown)
        readCurrent();
    return true;
}

QStringList VaultController::propertyKinds()
{
    QStringList kinds;
    for (int kind = 0; kind <= int(TypeProperty::Kind::Image); ++kind)
        kinds.append(kindName(TypeProperty::Kind(kind)));
    return kinds;
}

QStringList VaultController::defaultTypesToRestore() const
{
    QStringList names;
    for (const QString &id :
         m_vault ? NoteTypes::startersToRestore(m_vault->root()) : QStringList()) {
        const NoteType starter =
            NoteTypes::fromFiles({{id, NoteTypes::starterText(id)}}).all().value(0);
        names.append(starter.name.isEmpty() ? id : starter.name);
    }
    return names;
}

bool VaultController::restoreDefaultTypes()
{
    if (!m_vault || !m_vault->writable())
        return false;
    // A type file shown with edits not yet saved keeps them, as the file it was.
    saveNow();
    QString error;
    if (!m_vault || !NoteTypes::restoreStarters(m_vault->root(), &error)) {
        setProblem(tr("Could not restore the types: %1").arg(error));
        return false;
    }
    readTypes();
    // The file shown may be one just written back.
    if (isNoteTypeFile(m_current))
        readCurrent();
    return true;
}

std::optional<QString> VaultController::typeOfLink(const QString &target) const
{
    if (!m_index)
        return std::nullopt;
    const QString path = m_index->resolve(target, m_current);
    const std::optional<NoteInfo> note = path.isEmpty() ? std::nullopt : m_index->note(path);
    if (!note)
        return std::nullopt;
    return note->type;
}

void VaultController::reloadModels()
{
    // Whatever changed the lists may have changed the files, so a sync follows, and a conflict
    // copy may have come or gone.
    m_sync.localChanged();
    updateSyncPending();
    Q_EMIT currentConflictsChanged();
    m_attachmentsTimer.start();
    m_notebookEmoji.clear();
    m_favorites.clear();
    m_hidden.clear();
    if (m_vault) {
        QString error;
        const std::optional<Layout> layout = Layout::read(*m_vault, &error);
        if (!layout)
            qCWarning(lcVault) << error;
        const QHash<QString, QString> emojis =
            layout ? layout->emojis() : QHash<QString, QString>();
        for (auto it = emojis.cbegin(); it != emojis.cend(); ++it)
            m_notebookEmoji.insert(it.key(), it.value());
        m_favorites = layout ? layout->favorites() : QStringList();
        // Those gone since are no favorites, though the file names them until it is written.
        m_favorites.removeIf(
            [this](const QString &path) { return !QFileInfo(m_vault->absolute(path)).isFile(); });
        m_notebookSorts = layout ? layout->sorts() : QHash<QString, QString>();
        m_hidden = layout ? layout->hidden() : QStringList();
        for (const QString &view : Layout::kViews)
            m_viewEmoji.insert(view, layout ? layout->viewEmoji(view) : Layout::defaultEmoji(view));
    } else {
        m_notebookSorts.clear();
    }
    applyNoteSort();
    if (m_index) {
        m_index->setHidden(m_hidden);
        // A hidden notebook is no place to list notes from, nor to make them in.
        if (!m_notes.notebook().isEmpty() && m_index->isHidden(m_notes.notebook()))
            m_notes.setNotebook({});
        m_notebooks.reload(m_vault.get(), m_index->noteCounts(), m_index->noteCount(),
                           [this](const QString &path) { return m_index->isHidden(path); });
        m_tagTree.reload(m_index->tagCounts());
        m_notes.reload(m_index.get(), m_favorites);
        // Those not on screen are taken in when next asked for, or when a tag is shown.
        m_switcher.reloadLater(m_index.get());
        m_linkSuggestions.reloadLater(m_index.get());
        m_tasks.reload(m_index.get());
        if (!m_shownTag.isEmpty())
            m_tagNotes.reload(m_index.get());
        m_tagTasks.reload(m_index.get());
        m_searchTasks.reload(m_index.get());
    } else {
        m_notebooks.reload(nullptr, {}, 0);
        m_tagTree.reload({});
        m_notes.reload(nullptr);
        m_switcher.reload(nullptr);
        m_linkSuggestions.reload(nullptr);
        m_backlinks.reload(nullptr, nullptr, {});
        m_tasks.reload(nullptr);
        m_tagNotes.reload(nullptr);
        m_tagTasks.reload(nullptr);
        m_searchTasks.reload(nullptr);
    }
    refreshTarget();
    Q_EMIT notesChanged();
}

QString VaultController::root() const
{
    return m_vault ? m_vault->root() : QString();
}

QString VaultController::name() const
{
    return m_vault ? QFileInfo(m_vault->root()).fileName() : QString();
}

bool VaultController::writable() const
{
    return m_vault && m_vault->writable();
}

int VaultController::noteCount() const
{
    return m_index ? m_index->noteCount() : 0;
}

QStringList VaultController::tags() const
{
    return m_index ? m_index->tags() : QStringList();
}

void VaultController::setCurrent(const QString &path)
{
    if (m_current == path || !readyToLeave([this, path] { setCurrent(path); }))
        return;
    saveNow();
    if (!m_travelling) {
        m_trail.visit(path, m_cursorPosition);
        m_openingCursor = 0;
        Q_EMIT trailChanged();
    }
    m_current = path;
    // Its attachments may have been deleted elsewhere since; an empty folder for them goes.
    if (m_vault && !path.isEmpty())
        m_vault->removeEmptyAttachmentFolder(path);
    Q_EMIT opening();
    readCurrent();
}

bool VaultController::goBack()
{
    return travel(-1);
}

bool VaultController::goForward()
{
    return travel(1);
}

bool VaultController::goBy(int steps)
{
    return steps != 0 && travel(steps);
}

QVariantList VaultController::trailBehind() const
{
    return trailEntries(-1);
}

QVariantList VaultController::trailAhead() const
{
    return trailEntries(1);
}

QVariantList VaultController::trailEntries(int direction) const
{
    QVariantList entries;
    if (!m_vault)
        return entries;
    const auto exists = [this](const QString &path) {
        return QFileInfo::exists(m_vault->absolute(path));
    };
    const QList<NoteTrail::Visit> visits =
        direction < 0 ? m_trail.behind(exists) : m_trail.ahead(exists);
    for (const NoteTrail::Visit &visit : visits.first(std::min<qsizetype>(visits.size(), 15)))
        entries.append(QVariantMap{{u"path"_s, visit.path}, {u"title"_s, titleOf(visit.path)}});
    return entries;
}

bool VaultController::travel(int by)
{
    if (!m_vault || !readyToLeave([this, by] { travel(by); }))
        return false;
    const auto exists = [this](const QString &path) {
        return QFileInfo::exists(m_vault->absolute(path));
    };
    const std::optional<NoteTrail::Visit> to = m_trail.go(by, m_cursorPosition, exists);
    Q_EMIT trailChanged();
    if (!to)
        return false;
    m_openingCursor = to->cursor;
    m_travelling = true;
    setCurrent(to->path);
    m_travelling = false;
    return true;
}

QString VaultController::currentKind() const
{
    if (!Vault::isDataFile(m_current))
        return u"markdown"_s;
    const QString suffix = QFileInfo(m_current).suffix().toLower();
    return suffix == u"yml" ? u"yaml"_s : suffix;
}

QString VaultController::currentTitle() const
{
    if (!m_index || m_current.isEmpty())
        return {};
    const std::optional<NoteInfo> info = m_index->note(m_current);
    return info ? info->title : Vault::titleFromPath(m_current);
}

void VaultController::readCurrent()
{
    m_saveTimer.stop();
    m_saveTimer.setInterval(m_saveDelay);
    setUnsaved(false);
    setProblem({});
    m_currentText.clear();
    if (m_vault && !m_current.isEmpty()) {
        QString error;
        if (const std::optional<QString> text =
                notefile::read(m_vault->absolute(m_current), &error))
            m_currentText = *text;
        else
            setProblem(tr("Could not read the note: %1").arg(error));
    }
    m_backlinks.reload(m_vault.get(), m_index.get(), m_current);
    m_savedText = m_currentText;
    m_byteOrderMark = m_currentText.startsWith(QChar(0xfeff));
    Q_EMIT currentChanged();
    Q_EMIT currentConflictsChanged();
}

bool VaultController::setVaultSetting(const QString &key, const QVariant &value)
{
    if (!m_vault || !m_vault->writable())
        return false;
    const bool none =
        !value.isValid() || value.isNull() ||
        (value.typeId() == QMetaType::QString && value.toString().trimmed().isEmpty());
    QString error;
    if (!m_vault->setSetting(key, none ? QVariant() : value, &error)) {
        qCWarning(lcVault) << "could not set" << key << "in the vault's settings" << error;
        setProblem(tr("Could not change the vault's settings: %1").arg(error));
        return false;
    }
    if (key.startsWith(u"git"_s) || key == u"syncEvery")
        m_sync.reloadOptions();
    if (key == u"lineWidth")
        Q_EMIT lineWidthChanged();
    return true;
}

int VaultController::lineWidth() const
{
    // `fill`, or a number of characters, as the vault says for everyone who opens it.
    const QString own = m_vault ? m_vault->setting(u"lineWidth"_s).trimmed() : QString();
    if (own.compare(u"fill"_s, Qt::CaseInsensitive) == 0)
        return 0;
    bool number = false;
    const int characters = own.toInt(&number);
    return number && characters >= 0 ? characters : m_settings.lineWidth();
}

QStringList VaultController::ignorePatterns() const
{
    return m_vault ? VaultIgnore::patternsOf(*m_vault) : QStringList();
}

bool VaultController::respectsGitignore() const
{
    return !m_vault || VaultIgnore::respectsGitignore(*m_vault);
}

bool VaultController::setIgnore(const QStringList &patterns, bool gitignore)
{
    if (!m_vault || !m_vault->writable())
        return false;
    QStringList kept;
    for (const QString &pattern : patterns) {
        if (!pattern.trimmed().isEmpty())
            kept.append(pattern.trimmed());
    }
    QString error;
    // Respecting .gitignore is the default, so only turning it off is written down.
    if (!m_vault->setSetting(u"ignore"_s, kept.isEmpty() ? QVariant() : QVariant(kept), &error) ||
        !m_vault->setSetting(u"gitignore"_s, gitignore ? QVariant() : QVariant(false), &error)) {
        qCWarning(lcVault) << "could not set what the vault ignores" << error;
        setProblem(tr("Could not set what the vault ignores: %1").arg(error));
        return false;
    }
    readIgnoreAgain();
    return true;
}

bool VaultController::ignoreNotebook(const QString &path)
{
    if (path.isEmpty())
        return false;
    QStringList patterns = ignorePatterns();
    const QString pattern = VaultIgnore::literal(path, true);
    if (!patterns.contains(pattern))
        patterns.append(pattern);
    return setIgnore(patterns, respectsGitignore());
}

bool VaultController::ignoreNote(const QString &path)
{
    if (path.isEmpty())
        return false;
    QStringList patterns = ignorePatterns();
    const QString pattern = VaultIgnore::literal(path, false);
    if (!patterns.contains(pattern))
        patterns.append(pattern);
    // Ignored, it is no note to show: what was typed is saved first, so it goes without the
    // question about unsaved typing that leaving it would ask, and that could keep it open.
    if (path == m_current) {
        saveNow();
        if (m_unsaved)
            return false;
        setCurrent({});
    }
    return setIgnore(patterns, respectsGitignore());
}

void VaultController::readIgnoreAgain()
{
    if (!m_vault)
        return;
    qCInfo(lcVault) << "what the vault ignores changed; reading it again";
    m_index->refresh();
    if (m_watcher)
        m_watcher->start();
    reloadModels();
}

} // namespace jot
