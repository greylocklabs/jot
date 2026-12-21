#include "VaultController.h"

#include "JexBuilder.h"
#include "TaskModel.h"

#include "jot/DataTable.h"
#include "jot/GitSync.h"
#include "jot/JsonSchema.h"
#include "jot/NoteHistory.h"
#include "jot/Settings.h"

#include <QClipboard>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <unistd.h>

using namespace jot;
using namespace Qt::StringLiterals;

class TestVaultController : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aSaveUpdatesTheListsRowByRow();
    void tasksCatchUpWithTheDay();
    void aSaveMovesARowAsAFullReloadWould();
    void savesWithoutStallingTyping();
    void syncsTheStartersInTheVaultsOwnRepository();
    void init();
    void cleanup();

    void startsClosed();
    void readsTheVaultsTypes();
    void takesTheTypesASyncedVaultHas();
    void setsANotesType();
    void takesTheVaultsLineWidth();
    void makesNotesAndTypes();
    void leavesTheTypesOfAVaultItOnlyReads();
    void saysWhichNotesARenameCouldNotChange();
    void countsEachTypesNotes();
    void suggestsATypesKeysAndValues();
    void tidiesTheNotesLists();
    void setsPropertiesAsTheirKindsWriteThem();
    void opensAFolderAndRemembersIt();
    void leavesOutWhatTheVaultIgnores();
    void showsATagsNotesAndToDosTogether();
    void refusesWhatIsNotAFolder();
    void switchesToAnotherFolder();
    void staysWhenTheNoteShownCannotBeSaved();
    void listsNotebooksThatFold();
    void listsTagsThatFold();
    void listsNotesByNotebookTagAndSearch();
    void ordersNotesAsAsked();
    void followsTheOrderInSettings();
    void listsFavoritesInTheirOrder();
    void hidesNotesAndNotebooksFromView();
    void switcherFindsByTitleAliasAndPath();
    void makesRenamesAndMovesNotebooks();
    void givesNotebooksAnEmoji();
    void countsTowardsANotebooksTarget();
    void movesANoteToAnotherNotebook();
    void followsANotebookThatMovedThoughALinkCouldNotBeRewritten();
    void actsOnNotesThatAreNotShown();
    void trashesANotebook();
    void suggestsLinksThatResolve();
    void showsTheCurrentNote();
    void followsChangesOnDisk();
    void savesShortlyAfterTypingStops();
    void savesBeforeSwitchingNotes();
    void savesOnlyWhenAskedWithAutosaveOff();
    void asksBeforeLeavingUnsavedChanges();
    void closesOtherTabsAndThoseAfter();
    void keepsNotesOpenInTabs();
    void makesNotesFromTemplates();
    void opensTodaysNote();
    void countsTheWordsWrittenToday();
    void attachesARecordingToTheNoteItBeganIn();
    void exportsThroughPandoc();
    void keepsPastVersionsWhileEditing();
    void restoresAPastVersion();
    void saysWhenEachVersionIsFrom();
    void aRestoreThatCannotBeSavedChangesNothing();
    void keepsTheOtherVersionWhenBothChanged();
    void keepsTheOtherVersionOfADataFileAsOne();
    void mergesOutsideEditsToOtherLines();
    void mergesKeepingLineEndingsAndTheByteOrderMark();
    void makesNewNotesInTheNotebookShown();
    void makesDataFilesThatOpenAsTables();
    void makesASchemaForADataFile();
    void namesAnEmptyNoteIntoADataFile();
    void renamingRewritesLinksAndKeepsTheTitle();
    void trashesTheNoteShown();
    void keepsAttachmentsOtherNotesUse();
    void removesAttachmentFoldersLeftEmpty();
    void deletesForGoodAndExpiresTheTrash();
    void searchFindsNotesInTheTrash();
    void undoesTrashingAndRestoring();
    void followsLinksAndMakesMissingNotes();
    void opensAndRenamesDataFiles();
    void keepsLineEndingsAndTheByteOrderMark();
    void aRenameThatFailsHalfwayShowsWhereTheNoteIs();
    void aFailedSaveIsShownAndRetried();
    void attachesDroppedFilesAndPastedImages();
    void listsBacklinksAndMentions();
    void listsOpenToDosThatLinkHere();
    void stepsThroughDailyNotes();
    void findsANoteByPathOrTitle();
    void changesSeveralAtOnceAsOneStep();
    void previewsWhatALinkLeadsTo();
    void suggestsFrontMatterKeysAndValues();
    void listsAndTicksWhatIsLeftToDo();
    void headsToDosByDay();
    void undoesAndRedoesTicks();
    void goesBackAndForwardThroughNotesOpened();
    void syncsWithAFolder();
    void syncsWithAGitRepository();
    void resolvesAConflictCopy();
    void showsToDoWordsAsTheyRead();
    void showsToDoTagsApartFromTheirWords();
    void cleansUpUnlinkedAttachments();
    void listsAndReopensDoneToDos();
    void keepsAnUndoStepThatCouldNotBeWritten();
    void addsToDosToTheInbox();
    void importsFromJoplinAfterSayingWhatItWouldDo();
    void importsFromJoplinInTheBackground();
    void typingWhileImportingIsKept();
    void anImportShowsWhatItWroteToTheNoteOpen();
    void anImportThatFailsPartwayStillShowsWhatItWrote();
    void nothingIsImportedOverTypingThatCannotBeSaved();

private:
    QStringList column(const QAbstractItemModel &model, const QByteArray &role) const;

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Settings> m_settings;
    std::unique_ptr<VaultController> m_vault;
    QString m_root;
};

namespace {

QString readFile(const QString &path)
{
    QString error;
    return notefile::read(path, &error).value_or(error);
}

} // namespace

void TestVaultController::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    // Sync keeps its base in the state folder, which must never be the real one.
    qputenv("XDG_STATE_HOME", m_dir->filePath(u"state"_s).toUtf8());
    m_root = m_dir->filePath(u"Notes"_s);
    const QString sample = QStringLiteral(JOT_SAMPLE_VAULT);
    QDirIterator files(sample, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString from = files.next();
        const QString to = m_root + from.mid(sample.size());
        QVERIFY(QDir().mkpath(QFileInfo(to).path()));
        QVERIFY(QFile::copy(from, to));
    }
    // Its settings too, as the folder has them, but none of the history or stats kept beside.
    QVERIFY(QDir().mkpath(m_root + u"/.jot"_s));
    QVERIFY(QFile::copy(sample + u"/.jot/vault.yaml"_s, m_root + u"/.jot/vault.yaml"_s));
    m_settings = std::make_unique<Settings>(m_dir->filePath(u"settings.ini"_s));
    m_vault = std::make_unique<VaultController>(*m_settings);
    m_vault->setIndexPath(m_dir->filePath(u"index.sqlite"_s));
}

void TestVaultController::cleanup()
{
    m_vault.reset();
}

QStringList TestVaultController::column(const QAbstractItemModel &model,
                                        const QByteArray &role) const
{
    const int id = model.roleNames().key(role);
    QStringList values;
    for (int row = 0; row < model.rowCount(); ++row)
        values.append(model.data(model.index(row, 0), id).toString());
    return values;
}

void TestVaultController::startsClosed()
{
    QVERIFY(!m_vault->isOpen());
    QVERIFY(!m_vault->openLast());
    QCOMPARE(m_vault->notebooks()->rowCount(), 0);
    QCOMPARE(m_vault->notes()->rowCount(), 0);
}

void TestVaultController::opensAFolderAndRemembersIt()
{
    QSignalSpy opened(m_vault.get(), &VaultController::openChanged);
    QVERIFY(m_vault->openFolder(QUrl::fromLocalFile(m_root)));
    QCOMPARE(opened.size(), 1);
    QVERIFY(m_vault->isOpen());
    QCOMPARE(m_vault->name(), u"Notes"_s);
    QCOMPARE(m_vault->noteCount(), 15);
    QCOMPARE(m_settings->vaultPath(), m_root);

    VaultController again(*m_settings);
    again.setIndexPath(m_dir->filePath(u"index.sqlite"_s));
    m_vault.reset();
    QVERIFY(again.openLast());
    QCOMPARE(again.noteCount(), 15);
}

void TestVaultController::leavesOutWhatTheVaultIgnores()
{
    QVERIFY(QDir().mkpath(m_root + u"/node_modules/pkg"_s));
    QFile readme(m_root + u"/node_modules/pkg/README.md"_s);
    QVERIFY(readme.open(QIODevice::WriteOnly));
    readme.write("# pkg\n");
    readme.close();
    QVERIFY(m_vault->openFolder(QUrl::fromLocalFile(m_root)));
    QCOMPARE(m_vault->noteCount(), 16);
    QVERIFY(m_vault->respectsGitignore());

    // The sample already leaves its Scratch folder out.
    QCOMPARE(m_vault->ignorePatterns(), QStringList{u"Scratch/"_s});
    QVERIFY(m_vault->setIgnore({u"Scratch/"_s, u"node_modules/"_s, u" "_s}, true));
    QCOMPARE(m_vault->noteCount(), 15);
    QCOMPARE(m_vault->ignorePatterns(), (QStringList{u"Scratch/"_s, u"node_modules/"_s}));

    const QString notebook = u"Recipes"_s;
    QVERIFY(m_vault->ignoreNotebook(notebook));
    QCOMPARE(m_vault->ignorePatterns(),
             (QStringList{u"Scratch/"_s, u"node_modules/"_s, u'/' + notebook + u'/'}));
    QVERIFY(!column(*m_vault->notebooks(), "path").contains(notebook));

    // A note too, which, open, is put away, what was typed saved first even with saving by hand.
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    m_settings->setAutosave(false);
    m_vault->edit(m_vault->currentText() + u"- [ ] eggs\n"_s);
    QVERIFY(m_vault->ignoreNote(u"Inbox/Groceries.md"_s));
    m_settings->setAutosave(true);
    QVERIFY(readFile(m_root + u"/Inbox/Groceries.md"_s).contains(u"eggs"_s));
    QVERIFY(m_vault->ignorePatterns().contains(u"/Inbox/Groceries.md"_s));
    QVERIFY(!m_vault->index()->note(u"Inbox/Groceries.md"_s));
    QVERIFY(m_vault->current().isEmpty());

    // With nothing ignored, the scratch note and the package's README are notes too.
    QVERIFY(m_vault->setIgnore({}, false));
    QVERIFY(!m_vault->respectsGitignore());
    QCOMPARE(m_vault->noteCount(), 17);
    QCOMPARE(Vault(m_root).setting(u"gitignore"_s), u"false"_s);
}

void TestVaultController::showsATagsNotesAndToDosTogether()
{
    QVERIFY(QDir().mkpath(m_root + u"/Crossings"_s));
    for (const auto &[path, text] :
         {std::pair{u"/Crossings/Plan.md"_s, "# Plan\n\nThe dawn run. #harbor\n"_ba},
          std::pair{u"/Chores.md"_s, "- [ ] mend the rope #harbor/rigging\n- [ ] sweep\n"_ba}}) {
        QFile file(m_root + path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    QVERIFY(m_vault->openFolder(QUrl::fromLocalFile(m_root)));
    m_vault->setShowingTasks(true);

    // A tag shows its notes and its to-dos, nested tags with it, in place of the view before.
    m_vault->setShownTag(u"harbor"_s);
    QCOMPARE(m_vault->shownTag(), u"harbor"_s);
    QVERIFY(!m_vault->showingTasks());
    QVERIFY(!m_vault->showingTrash());
    QCOMPARE(column(*m_vault->tagNotes(), "path"),
             (QStringList{u"Chores.md"_s, u"Crossings/Plan.md"_s}));
    QCOMPARE(column(*m_vault->tagTasks(), "title"), QStringList{u"mend the rope"_s});
    // Its notes follow the notes' order.
    m_settings->setNoteSort(u"title"_s);
    QCOMPARE(m_vault->tagNotes()->order(), u"title"_s);
    // Neither Tasks nor the notes list is narrowed by it.
    QVERIFY(m_vault->tasks()->tag().isEmpty());
    QVERIFY(m_vault->notes()->tag().isEmpty());

    // Leaving it goes back to Tasks, where it came from.
    m_vault->setShownTag({});
    QVERIFY(m_vault->showingTasks());
    QVERIFY(m_vault->tagNotes()->tag().isEmpty());
    // With no tag shown, its to-dos are none, rather than all of them gathered for nothing.
    QCOMPARE(m_vault->tagTasks()->rowCount({}), 0);
    QVERIFY(m_vault->tasks()->rowCount({}) > 0);

    // Another view chosen leaves it without going back.
    m_vault->setShownTag(u"harbor"_s);
    m_vault->setShowingTrash(true);
    QVERIFY(m_vault->shownTag().isEmpty());
    QVERIFY(m_vault->showingTrash());
    QVERIFY(!m_vault->showingTasks());
}

void TestVaultController::refusesWhatIsNotAFolder()
{
    QFile file(m_dir->filePath(u"file"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"could not open the vault.*"_s));
    QVERIFY(!m_vault->openPath(file.fileName()));
    QVERIFY(!m_vault->isOpen());
    QVERIFY(!m_vault->error().isEmpty());
}

void TestVaultController::readsTheVaultsTypes()
{
    QVERIFY(m_vault->openPath(m_root));
    // A vault without types is given the starters.
    QVERIFY(m_vault->types().find(u"Character"_s));
    QCOMPARE(QDir(m_root + u"/.jot/types"_s).entryList(QDir::Files).size(),
             NoteTypes::starterIds().size());

    // A type written, or one deleted, as by a sync, is read again.
    QSignalSpy changed(m_vault.get(), &VaultController::typesChanged);
    QFile spell(m_root + u"/.jot/types/spell.yaml"_s);
    QVERIFY(spell.open(QIODevice::WriteOnly));
    spell.write("name: Spell\n");
    spell.close();
    QTRY_VERIFY(m_vault->types().find(u"spell"_s));
    QVERIFY(QFile::remove(m_root + u"/.jot/types/item.yaml"_s));
    QTRY_VERIFY(!m_vault->types().find(u"item"_s));
    QVERIFY(changed.count() >= 2);

    // An edit to a type's file counts too.
    QVERIFY(spell.open(QIODevice::WriteOnly));
    spell.write("name: Charm\n");
    spell.close();
    QTRY_VERIFY(m_vault->types().find(u"charm"_s));

    // What a link leads to has the type its note says.
    QFile note(m_root + u"/Mara.md"_s);
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("---\ntype: Character\n---\nMara.\n");
    note.close();
    QTRY_VERIFY(m_vault->typeOfLink(u"Mara"_s) == u"Character"_s);
    QCOMPARE(m_vault->typeOfLink(u"Nobody"_s), std::nullopt);
}

void TestVaultController::takesTheTypesASyncedVaultHas()
{
    // Another computer's vault, with its own Character and its Item deleted.
    const QString nas = m_dir->filePath(u"nas"_s);
    QVERIFY(QDir().mkpath(nas + u"/.jot/types"_s));
    QFile hero(nas + u"/.jot/types/character.yaml"_s);
    QVERIFY(hero.open(QIODevice::WriteOnly));
    hero.write("name: Character\nicon: flag\n");
    hero.close();
    QFile place(nas + u"/.jot/types/location.yaml"_s);
    QVERIFY(place.open(QIODevice::WriteOnly));
    place.write(NoteTypes::starterText(u"location"_s).toUtf8());
    place.close();

    // A new vault here is given the starters, then set to sync with it.
    const QString root = m_dir->filePath(u"Fresh"_s);
    QVERIFY(QDir().mkpath(root));
    QVERIFY(m_vault->openPath(root));
    QVERIFY(m_vault->types().find(u"item"_s));
    QSignalSpy finished(m_vault->sync(), &SyncController::finished);
    QVERIFY(m_vault->sync()->syncWithFolder(QUrl::fromLocalFile(nas)));
    QVERIFY(finished.wait(10000));

    // Its types are the other computer's: no starter in their place, none brought back, and no
    // conflict copies.
    QTRY_COMPARE(readFile(root + u"/.jot/types/character.yaml"_s),
                 u"name: Character\nicon: flag\n"_s);
    QVERIFY(!QFileInfo::exists(root + u"/.jot/types/item.yaml"_s));
    QCOMPARE(QDir(root + u"/.jot/types"_s).entryList(QDir::Files).size(), 2);
    QCOMPARE(QDir(nas + u"/.jot/types"_s).entryList(QDir::Files).size(), 2);
    QTRY_COMPARE(m_vault->types().find(u"character"_s)->icon, u"flag"_s);

    // A vault that syncs with a place that has no types is given the starters after the sync.
    const QString empty = m_dir->filePath(u"empty"_s);
    const QString other = m_dir->filePath(u"Other"_s);
    QVERIFY(QDir().mkpath(empty));
    QVERIFY(QDir().mkpath(other));
    QVERIFY(m_vault->openPath(other));
    QVERIFY(QDir(other + u"/.jot/types"_s).exists());
    finished.clear();
    QVERIFY(m_vault->sync()->syncWithFolder(QUrl::fromLocalFile(empty)));
    QVERIFY(finished.wait(10000));
    QTRY_COMPARE(QDir(other + u"/.jot/types"_s).entryList(QDir::Files).size(),
                 NoteTypes::starterIds().size());
    QTRY_VERIFY(m_vault->types().find(u"item"_s));

    // A vault whose first sync fails still has the starters after it.
    const QString third = m_dir->filePath(u"Third"_s);
    QVERIFY(QDir().mkpath(third));
    m_settings->setSyncRemote(third, u"folder:"_s + m_dir->filePath(u"gone"_s));
    QVERIFY(m_vault->openPath(third));
    QVERIFY(m_vault->sync()->configured());
    finished.clear();
    m_vault->sync()->syncNow();
    QVERIFY(finished.wait(10000));
    QTRY_COMPARE(QDir(third + u"/.jot/types"_s).entryList(QDir::Files).size(),
                 NoteTypes::starterIds().size());

    // A vault with a starter of its own changed, syncing with a place with no types, keeps that
    // change and has the other starters back.
    const QString fourth = m_dir->filePath(u"Fourth"_s);
    const QString bare = m_dir->filePath(u"bare"_s);
    QVERIFY(QDir().mkpath(fourth));
    QVERIFY(QDir().mkpath(bare));
    QVERIFY(m_vault->openPath(fourth));
    QFile mine(fourth + u"/.jot/types/character.yaml"_s);
    QVERIFY(mine.open(QIODevice::WriteOnly));
    mine.write("name: Character\nicon: bell\n");
    mine.close();
    finished.clear();
    QVERIFY(m_vault->sync()->syncWithFolder(QUrl::fromLocalFile(bare)));
    QVERIFY(finished.wait(10000));
    QTRY_COMPARE(QDir(fourth + u"/.jot/types"_s).entryList(QDir::Files).size(),
                 NoteTypes::starterIds().size());
    QCOMPARE(readFile(fourth + u"/.jot/types/character.yaml"_s),
             u"name: Character\nicon: bell\n"_s);
}

namespace {

void writeFile(const QString &path, const QByteArray &text)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
}

} // namespace

void TestVaultController::syncsTheStartersInTheVaultsOwnRepository()
{
    if (QStandardPaths::findExecutable(u"git"_s).isEmpty())
        QSKIP("git is not installed");
    // A vault that is its own git repository keeps nothing of its sync in Jot's state folder.
    const QString bare = m_dir->filePath(u"own.git"_s);
    QCOMPARE(
        QProcess::execute(u"git"_s, {u"init"_s, u"-q"_s, u"--bare"_s, u"-b"_s, u"main"_s, bare}),
        0);
    const QString root = m_dir->filePath(u"Own"_s);
    QVERIFY(QDir().mkpath(root));
    const auto run = [&root](const QStringList &arguments) {
        QProcess git;
        git.setWorkingDirectory(root);
        git.start(u"git"_s, arguments);
        git.waitForFinished();
        return QString::fromUtf8(git.readAllStandardOutput());
    };
    run({u"init"_s, u"-q"_s, u"-b"_s, u"main"_s});
    run({u"config"_s, u"user.name"_s, u"Mara"_s});
    run({u"config"_s, u"user.email"_s, u"mara@example.org"_s});
    run({u"remote"_s, u"add"_s, u"origin"_s, bare});
    writeFile(root + u"/Note.md"_s, "A note.\n");
    QVERIFY(m_vault->openPath(root));
    QVERIFY(QFileInfo::exists(root + u"/.jot/types"_s));
    SyncController *sync = m_vault->sync();
    QSignalSpy finished(sync, &SyncController::finished);
    sync->connectGit(bare, {});
    QVERIFY(finished.wait(30000));
    QVERIFY2(sync->problem().isEmpty(), qPrintable(sync->problem()));

    // Only its first sync sets the starters aside; the next one sends them.
    QTRY_VERIFY(QFileInfo::exists(root + u"/.jot/types/character.yaml"_s));
    finished.clear();
    sync->syncNow();
    QVERIFY(finished.wait(30000));
    QVERIFY(run({u"ls-files"_s, u".jot/types"_s}).contains(u".jot/types/character.yaml"_s));
}

void TestVaultController::savesWithoutStallingTyping()
{
    // A timing, so only when asked for: JOT_BENCHMARK=1. The UI thread's longest gap, ticking
    // every millisecond, from saving one note in a vault of 3,000 notes with a to-do each.
    if (!qEnvironmentVariableIsSet("JOT_BENCHMARK"))
        QSKIP("a benchmark; set JOT_BENCHMARK=1 to run it");
    const QString root = m_dir->filePath(u"Big"_s);
    QVERIFY(QDir().mkpath(root + u"/Notebook"_s));
    for (int i = 0; i < 3000; ++i) {
        QFile note(root + u"/Notebook/Note %1.md"_s.arg(i));
        QVERIFY(note.open(QIODevice::WriteOnly));
        note.write("# Note " + QByteArray::number(i) + "\n\nSome words #tag" +
                   QByteArray::number(i % 40) + ".\n\n- [ ] a to-do @due 2026-12-01\n");
    }
    QVERIFY(m_vault->openPath(root));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->notesIn({}).size() >= 3000, 60000);
    m_vault->setCurrent(u"Notebook/Note 1.md"_s);
    QTest::qWait(1500);
    qint64 worst = 0;
    for (int round = 0; round < 3; ++round) {
        m_vault->edit(m_vault->currentText() + u"More.\n"_s);
        QElapsedTimer clock;
        qint64 last = 0;
        QTimer tick;
        tick.setInterval(1);
        clock.start();
        connect(&tick, &QTimer::timeout, [&] {
            const qint64 now = clock.elapsed();
            worst = std::max(worst, now - last);
            last = now;
        });
        tick.start();
        m_vault->saveNow();
        QTest::qWait(2500);
        tick.stop();
    }
    qInfo() << "longest stall from a save, ms:" << worst;
    QVERIFY2(worst <= 30, qPrintable(u"a save stalled the UI for %1 ms"_s.arg(worst)));
}

void TestVaultController::tasksCatchUpWithTheDay()
{
    QVERIFY(m_vault->openPath(m_root));
    QDate today(2026, 3, 2);
    m_vault->tasks()->setClock([&today] { return today; });
    m_vault->setShowingTasks(true);
    m_vault->tasks()->setView(u"all"_s);
    QString path;
    for (int row = 0; row < m_vault->notes()->rowCount(); ++row) {
        if (m_vault->notes()->pathAt(row).endsWith(u".md"_s))
            path = m_vault->notes()->pathAt(row);
    }
    m_vault->setCurrent(path);
    m_vault->edit(u"- [ ] call the ferry @due 2026-03-03\n"_s);
    m_vault->saveNow();
    const auto group = [this] {
        const QStringList titles = column(*m_vault->tasks(), "title");
        const QStringList groups = column(*m_vault->tasks(), "group");
        return groups.value(titles.indexOf(u"call the ferry"_s));
    };
    QTRY_COMPARE(group(), u"Tomorrow"_s);

    // The same day, catching up changes nothing; a new day relists, as after a night asleep.
    m_vault->tasks()->catchUp();
    QCOMPARE(group(), u"Tomorrow"_s);
    today = today.addDays(1);
    m_vault->tasks()->catchUp();
    QCOMPARE(group(), u"Today"_s);
    // Clicking Tasks, though it is open already, catches up too.
    today = today.addDays(1);
    m_vault->setShowingTasks(true);
    QCOMPARE(group(), u"Overdue"_s);
}

void TestVaultController::aSaveUpdatesTheListsRowByRow()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setShowingTasks(true);
    m_vault->tasks()->setView(u"all"_s);
    // The last note in the list, not a data file, which has no to-dos.
    QString path;
    for (int row = 0; row < m_vault->notes()->rowCount(); ++row) {
        if (m_vault->notes()->pathAt(row).endsWith(u".md"_s))
            path = m_vault->notes()->pathAt(row);
    }
    QVERIFY(!path.isEmpty());
    m_vault->setCurrent(path);
    m_vault->edit(u"- [ ] a to-do from before\n"_s);
    m_vault->saveNow();
    QTRY_VERIFY(column(*m_vault->tasks(), "title").contains(u"a to-do from before"_s));
    const int before = m_vault->tasks()->rowCount();
    // Saved, the note goes to the top of the list by last change, and its to-do joins the
    // to-dos, though nothing else is gathered again.
    m_vault->edit(u"---\naliases: [Harbor ledger]\n---\n- [ ] a to-do from the save\n"_s);
    m_vault->saveNow();
    QTRY_COMPARE(m_vault->notes()->pathAt(0), path);
    QTRY_VERIFY(column(*m_vault->tasks(), "title").contains(u"a to-do from the save"_s));
    // The note's own to-dos are replaced, not added to: the one it had before is gone.
    QVERIFY(!column(*m_vault->tasks(), "title").contains(u"a to-do from before"_s));
    QCOMPARE(m_vault->tasks()->rowCount(), before);
    // In the order a full gather gives, not last.
    TaskModel fresh;
    fresh.setView(u"all"_s);
    fresh.reload(m_vault->index());
    QCOMPARE(column(*m_vault->tasks(), "title"), column(fresh, "title"));
    // And the switcher knows its new alias when next asked.
    m_vault->switcher()->setQuery(u"harbor ledger"_s);
    QCOMPARE(m_vault->switcher()->pathAt(0), path);
}

void TestVaultController::aSaveMovesARowAsAFullReloadWould()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->chooseSort(u"title"_s);
    NoteListModel &notes = *m_vault->notes();
    QCOMPARE(notes.order(), u"title"_s);
    QVERIFY(notes.rowCount() > 3);
    const auto paths = [](const NoteListModel &model) {
        QStringList found;
        for (int row = 0; row < model.rowCount(); ++row)
            found << model.pathAt(row);
        return found;
    };
    const auto reloaded = [&] {
        NoteListModel fresh;
        fresh.setOrder(u"title"_s);
        fresh.reload(m_vault->index());
        return paths(fresh);
    };
    // The notes, not data files, which take no title.
    const auto markdown = [&] {
        QStringList found = paths(notes);
        found.removeIf([](const QString &path) { return !path.endsWith(u".md"_s); });
        return found;
    };
    // A note retitled to sort last moves down, and one retitled to sort first moves up, each
    // to where a list made again would put it.
    const QString first = markdown().first();
    m_vault->setCurrent(first);
    m_vault->edit(u"---\ntitle: Zz last of all\n---\n"_s);
    m_vault->saveNow();
    QTRY_COMPARE(notes.pathAt(notes.rowCount() - 1), first);
    QCOMPARE(paths(notes), reloaded());

    const QString middle = markdown().at(markdown().size() / 2);
    m_vault->setCurrent(middle);
    m_vault->edit(u"---\ntitle: Aa first of all\n---\n"_s);
    m_vault->saveNow();
    QTRY_COMPARE(notes.pathAt(0), middle);
    QCOMPARE(paths(notes), reloaded());

    // Two notes titled the same keep their places when one is saved.
    for (const QString &twin : {markdown().at(1), markdown().at(2)}) {
        m_vault->setCurrent(twin);
        m_vault->edit(u"---\ntitle: Twin\n---\n"_s);
        m_vault->saveNow();
        QTRY_COMPARE(
            notes.data(notes.index(int(paths(notes).indexOf(twin)), 0), NoteListModel::TitleRole)
                .toString(),
            u"Twin"_s);
    }
    const QStringList twins = paths(notes);
    QString later;
    for (const QString &path : twins) {
        if (notes.data(notes.index(int(twins.indexOf(path)), 0), NoteListModel::TitleRole)
                .toString() == u"Twin"_s)
            later = path;
    }
    QSignalSpy changed(&notes, &QAbstractItemModel::dataChanged);
    m_vault->setCurrent(later);
    m_vault->edit(u"---\ntitle: Twin\n---\nmore words\n"_s);
    m_vault->saveNow();
    QTRY_VERIFY(changed.count() > 0);
    QCOMPARE(paths(notes), twins);
}

void TestVaultController::takesTheVaultsLineWidth()
{
    QVERIFY(m_vault->openPath(m_root));
    QSignalSpy changed(m_vault.get(), &VaultController::lineWidthChanged);
    // The app's setting, until the vault says otherwise for everyone who opens it.
    QCOMPARE(m_vault->lineWidth(), 120);
    m_settings->setLineWidth(80);
    QCOMPARE(m_vault->lineWidth(), 80);
    QVERIFY(m_vault->setVaultSetting(u"lineWidth"_s, 100));
    QCOMPARE(m_vault->lineWidth(), 100);
    QCOMPARE(m_vault->vaultSetting(u"lineWidth"_s), u"100"_s);
    QVERIFY(m_vault->setVaultSetting(u"lineWidth"_s, u"fill"_s));
    QCOMPARE(m_vault->lineWidth(), 0);
    QVERIFY(changed.size() >= 3);
    // Taken out, the app's setting is back.
    QVERIFY(m_vault->setVaultSetting(u"lineWidth"_s, QString()));
    QCOMPARE(m_vault->lineWidth(), 80);
    m_settings->setLineWidth(120);

    // One that comes with a sync is taken up without opening the vault again.
    const QString nas = m_dir->filePath(u"nas"_s);
    QVERIFY(QDir().mkpath(nas));
    SyncController *sync = m_vault->sync();
    QSignalSpy finished(sync, &SyncController::finished);
    QVERIFY(sync->syncWithFolder(QUrl::fromLocalFile(nas)));
    QVERIFY(finished.wait(10000));
    QString yaml = readFile(nas + u"/.jot/vault.yaml"_s);
    QVERIFY(!yaml.isEmpty());
    writeFile(nas + u"/.jot/vault.yaml"_s, (yaml + u"lineWidth: 100\n"_s).toUtf8());
    changed.clear();
    finished.clear();
    sync->syncNow();
    QVERIFY(finished.wait(10000));
    QVERIFY2(sync->problem().isEmpty(), qPrintable(sync->problem()));
    QCOMPARE(m_vault->lineWidth(), 100);
    QVERIFY(!changed.isEmpty());
}

void TestVaultController::setsANotesType()
{
    writeFile(
        m_root + u"/Templates/Hero.md"_s,
        "---\nmood: brave\npublished: false\nnotes:\n---\n## Backstory\n\n## {{title}}'s goals\n");
    writeFile(m_root + u"/Cast/Mara.md"_s, "---\ntags: [cast]\n---\n");
    writeFile(m_root + u"/Cast/Soren.md"_s, "Already has words.\n");
    QVERIFY(m_vault->openPath(m_root));
    writeFile(m_root + u"/.jot/types/hero.yaml"_s,
              "name: Hero\ntemplate: Templates/Hero.md\nproperties:\n  mood: text\n");
    QTRY_VERIFY(m_vault->types().find(u"hero"_s));

    // A note with no text takes the template whole.
    m_vault->setCurrent(u"Cast/Mara.md"_s);
    QVariantMap result = m_vault->setType(u"hero"_s);
    QVERIFY(!result.value(u"offerTemplate"_s).toBool());
    QCOMPARE(
        m_vault->currentText(),
        u"---\ntags: [cast]\ntype: Hero\nmood: brave\npublished: false\nnotes:\n---\n## Backstory\n\n## Mara's goals\n"_s);

    // One with text of its own is offered the sections instead.
    m_vault->setCurrent(u"Cast/Soren.md"_s);
    result = m_vault->setType(u"Hero"_s);
    QVERIFY(result.value(u"offerTemplate"_s).toBool());
    QCOMPARE(
        m_vault->currentText(),
        u"---\ntype: Hero\nmood: brave\npublished: false\nnotes:\n---\n\nAlready has words.\n"_s);
    m_vault->applyTypeTemplate();
    QCOMPARE(m_vault->currentText(), u"---\ntype: Hero\nmood: brave\npublished: "
                                     u"false\nnotes:\n---\n\nAlready has words.\n\n## Backstory\n\n"
                                     u"## Soren's goals\n"_s);
    // Undone in one step, as any edit is.
    m_vault->undo();
    QCOMPARE(
        m_vault->currentText(),
        u"---\ntype: Hero\nmood: brave\npublished: false\nnotes:\n---\n\nAlready has words.\n"_s);

    // A type the vault does not have is written as given, and none takes it away.
    m_vault->setType(u"Sidekick"_s);
    QVERIFY(m_vault->currentText().contains(u"type: Sidekick\n"_s));
    m_vault->setType(QString());
    QVERIFY(!m_vault->currentText().contains(u"type:"_s));
}

void TestVaultController::makesNotesAndTypes()
{
    writeFile(m_root + u"/Templates/Place.md"_s, "## Where it is\n");
    QVERIFY(m_vault->openPath(m_root));
    writeFile(m_root + u"/.jot/types/place.yaml"_s, "name: Place\ntemplate: Templates/Place.md\n");
    QTRY_VERIFY(m_vault->types().find(u"place"_s));

    const QString made = m_vault->newNoteOfType(u"place"_s);
    QVERIFY(!made.isEmpty());
    QCOMPARE(m_vault->current(), made);
    QVERIFY(m_vault->currentText().contains(u"type: Place\n"_s));
    QVERIFY(m_vault->currentText().contains(u"## Where it is"_s));
    QVERIFY(m_vault->newNoteOfType(u"Nothing"_s).isEmpty());

    // A template outside the vault is not read, however the type names it.
    writeFile(m_dir->filePath(u"secret.md"_s), "Not the vault's.\n");
    writeFile(m_root + u"/.jot/types/stray.yaml"_s, "name: Stray\ntemplate: ../secret.md\n");
    QTRY_VERIFY(m_vault->types().find(u"stray"_s));
    QVERIFY(!m_vault->newNoteOfType(u"stray"_s).isEmpty());
    QVERIFY(!m_vault->currentText().contains(u"Not the vault's"_s));
    QVERIFY(QFile::link(m_dir->filePath(u"secret.md"_s), m_root + u"/Linked.md"_s));
    writeFile(m_root + u"/.jot/types/stray.yaml"_s, "name: Stray\ntemplate: Linked.md\n");
    QTRY_COMPARE(m_vault->types().find(u"stray"_s)->templatePath, u"Linked.md"_s);
    QVERIFY(!m_vault->newNoteOfType(u"stray"_s).isEmpty());
    QVERIFY(!m_vault->currentText().contains(u"Not the vault's"_s));
    QVERIFY(QFile::remove(m_root + u"/Linked.md"_s));
    QVERIFY(m_vault->deleteType(u"stray"_s));

    // A vault opened through a link to its folder still reads its own templates.
    const QString linked = m_dir->filePath(u"Linked vault"_s);
    QVERIFY(QFile::link(m_root, linked));
    QVERIFY(m_vault->openPath(linked));
    QTRY_VERIFY(m_vault->types().find(u"place"_s));
    QVERIFY(!m_vault->newNoteOfType(u"place"_s).isEmpty());
    QVERIFY(m_vault->currentText().contains(u"## Where it is"_s));
    QVERIFY(m_vault->openPath(m_root));

    // A new type is a file; one named again is the same file. Its file opens as YAML when asked.
    const QString type = m_vault->newType(u"Story Arc"_s);
    QCOMPARE(type, u".jot/types/story-arc.yaml"_s);
    QVERIFY(m_vault->types().find(u"story arc"_s));
    QCOMPARE(m_vault->newType(u"story arc"_s), type);
    m_vault->openType(u"story-arc"_s);
    QCOMPARE(m_vault->current(), type);
    QCOMPARE(m_vault->currentKind(), u"yaml"_s);

    // As a form: its own fields, changed and written back.
    QVariantMap form = m_vault->typeForm(u"story-arc"_s);
    QCOMPARE(form.value(u"name"_s), u"Story Arc"_s);
    form.insert(u"icon"_s, u"flag"_s);
    form.insert(u"properties"_s,
                QVariantList{QVariantMap{{u"key"_s, u"acts"_s}, {u"kind"_s, u"number"_s}},
                             QVariantMap{{u"key"_s, u"mood"_s},
                                         {u"kind"_s, u"choice"_s},
                                         {u"choices"_s, u"grim, hopeful"_s}},
                             QVariantMap{{u"key"_s, u"pending"_s}, {u"kind"_s, u"choice"_s}}});
    QVERIFY(m_vault->saveTypeForm(u"story-arc"_s, form));
    const NoteType *arc = m_vault->types().find(u"Story Arc"_s);
    QVERIFY(arc);
    QCOMPARE(arc->icon, u"flag"_s);
    QCOMPARE(arc->property(u"mood"_s)->choices, (QStringList{u"grim"_s, u"hopeful"_s}));
    // A choice with no choices yet stays one, to fill in.
    QCOMPARE(arc->property(u"pending"_s)->kind, TypeProperty::Kind::Choice);

    // Renamed, the notes of the type follow it.
    writeFile(m_root + u"/Arc One.md"_s, "---\ntype: story arc\n---\nBody.\n");
    QTRY_VERIFY(m_vault->index()->note(u"Arc One.md"_s));
    form = m_vault->typeForm(u"story-arc"_s);
    form.insert(u"name"_s, u"Saga"_s);
    QVERIFY(m_vault->saveTypeForm(u"story-arc"_s, form));
    QVERIFY(m_vault->types().find(u"Saga"_s));
    QString error;
    QCOMPARE(*notefile::read(m_root + u"/Arc One.md"_s, &error),
             u"---\ntype: Saga\n---\nBody.\n"_s);

    // A file with more than the form shows is not written from it, so nothing in it is lost.
    const QString kept =
        u"# Written by hand.\nname: Saga\nmood: brooding\nproperties:\n  acts: nubmer\n"_s;
    QVERIFY(m_vault->writeTypeFile(u"story-arc"_s, kept));
    form = m_vault->typeForm(u"story-arc"_s);
    QVERIFY(!form.value(u"editable"_s).toBool());
    form.insert(u"icon"_s, u"bell"_s);
    QVERIFY(!m_vault->saveTypeForm(u"story-arc"_s, form));
    QCOMPARE(m_vault->typeFileText(u"story-arc"_s), kept);
    // Jot's own files are as the form writes them.
    QVERIFY(m_vault->typeForm(u"character"_s).value(u"editable"_s).toBool());
    QVERIFY(m_vault->writeTypeFile(u"story-arc"_s,
                                   NoteTypes::fileText(*m_vault->types().find(u"Saga"_s))));

    // Types that build on it or link to it by its old name follow it too.
    QVERIFY(m_vault->writeTypeFile(u"epic"_s, u"name: Epic\nextends: Saga\n"_s));
    QVERIFY(m_vault->writeTypeFile(u"scene"_s,
                                   NoteTypes::starterText(u"scene"_s)
                                       .replace(u"chapter: link Chapter"_s, u"arc: link Saga"_s)));
    form = m_vault->typeForm(u"story-arc"_s);
    form.insert(u"name"_s, u"Long Saga"_s);
    QVERIFY(m_vault->saveTypeForm(u"story-arc"_s, form));
    QCOMPARE(m_vault->types().find(u"epic"_s)->extends, u"Long Saga"_s);
    // And so still has what it builds on, with nothing wrong in its file.
    QVERIFY(m_vault->types().problems(u"epic"_s).isEmpty());
    QCOMPARE(m_vault->types().find(u"epic"_s)->properties,
             m_vault->types().find(u"Long Saga"_s)->properties);
    QCOMPARE(m_vault->types().find(u"scene"_s)->property(u"arc"_s)->linkType, u"Long Saga"_s);
    form.insert(u"basis"_s, m_vault->typeFileText(u"story-arc"_s));
    form.insert(u"name"_s, u"Saga"_s);
    QVERIFY(m_vault->saveTypeForm(u"story-arc"_s, form));
    QCOMPARE(m_vault->types().find(u"epic"_s)->extends, u"Saga"_s);
    QVERIFY(m_vault->deleteType(u"epic"_s));
    QVERIFY(m_vault->restoreDefaultTypes());

    // A name another type has is not taken, and no note changes type.
    form = m_vault->typeForm(u"story-arc"_s);
    form.insert(u"name"_s, u"Character"_s);
    QVERIFY(!m_vault->saveTypeForm(u"story-arc"_s, form));
    QVERIFY(m_vault->problem().contains(u"Character"_s));
    QVERIFY(m_vault->types().find(u"Saga"_s));
    QCOMPARE(*notefile::read(m_root + u"/Arc One.md"_s, &error),
             u"---\ntype: Saga\n---\nBody.\n"_s);

    // Its file open in the editor, with something typed into it, keeps that: the form read before
    // is refused, and one read again keeps the typing and shows the form's change.
    form = m_vault->typeForm(u"story-arc"_s);
    m_vault->openType(u"story-arc"_s);
    m_vault->edit(m_vault->currentText() + u"color: red\n"_s);
    form.insert(u"icon"_s, u"bell"_s);
    QVERIFY(!m_vault->saveTypeForm(u"story-arc"_s, form));
    QVERIFY(m_vault->typeFileText(u"story-arc"_s).contains(u"color: red"_s));
    form = m_vault->typeForm(u"story-arc"_s);
    form.insert(u"icon"_s, u"bell"_s);
    QVERIFY(m_vault->saveTypeForm(u"story-arc"_s, form));
    QCOMPARE(m_vault->types().find(u"Saga"_s)->icon, u"bell"_s);
    QCOMPARE(m_vault->types().find(u"Saga"_s)->color, u"red"_s);
    QVERIFY(m_vault->currentText().contains(u"icon: bell\n"_s));
    QVERIFY(!m_vault->unsaved());
    m_vault->setCurrent({});

    // Its text, kept before a delete, brings it back.
    const QString text = m_vault->typeFileText(u"story-arc"_s);
    QVERIFY(text.startsWith(u"name: Saga\n"_s));

    QVERIFY(m_vault->deleteType(u"story-arc"_s));
    QVERIFY(!m_vault->types().find(u"Saga"_s));
    QVERIFY(m_vault->current().isEmpty());
    QVERIFY(m_vault->writeTypeFile(u"story-arc"_s, text));
    QVERIFY(m_vault->types().find(u"Saga"_s));
    QVERIFY(m_vault->deleteType(u"story-arc"_s));

    QVERIFY(m_vault->deleteType(u"character"_s));
    writeFile(m_root + u"/.jot/types/event.yaml"_s, "name: Event\nicon: flag\n");
    // Restoring names what it would write over first.
    QCOMPARE(m_vault->defaultTypesToRestore(), (QStringList{u"Character"_s, u"Event"_s}));
    QVERIFY(m_vault->restoreDefaultTypes());
    QVERIFY(m_vault->defaultTypesToRestore().isEmpty());
    QVERIFY(m_vault->types().find(u"character"_s));
    QVERIFY(m_vault->types().find(u"place"_s));
    // A type that cannot be made or deleted says so. Root writes in any folder, so not there.
    if (geteuid() != 0) {
        const QString types = m_root + u"/.jot/types"_s;
        QVERIFY(QFile::setPermissions(types, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        const QString shown = m_vault->current();
        QVERIFY(m_vault->newType(u"Locked Out"_s).isEmpty());
        QVERIFY(m_vault->problem().contains(u"make"_s));
        QCOMPARE(m_vault->current(), shown);
        QVERIFY(!m_vault->deleteType(u"place"_s));
        QVERIFY(m_vault->problem().contains(u"delete"_s));
        QVERIFY(m_vault->types().find(u"place"_s));
        QVERIFY(QFile::setPermissions(types, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                                 QFileDevice::ExeOwner));
    }
    const QVariantList list = m_vault->noteTypeList();
    QCOMPARE(list.size(), NoteTypes::starterIds().size() + 1);
    QCOMPARE(m_vault->typeLooks().value(u"character"_s).toMap().value(u"icon"_s), u"person"_s);
}

void TestVaultController::leavesTheTypesOfAVaultItOnlyReads()
{
    // A vault from a newer Jot is only read, so its types are neither made nor changed here.
    QString error;
    QVERIFY(notefile::write(m_root + u"/.jot/vault.yaml"_s, u"format: 99\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(!m_vault->writable());
    QVERIFY(!QFileInfo::exists(m_root + u"/.jot/types"_s));
    QVERIFY(m_vault->newType(u"Spell"_s).isEmpty());
    QVERIFY(!m_vault->writeTypeFile(u"spell"_s, u"name: Spell\n"_s));
    QVERIFY(!m_vault->restoreDefaultTypes());
    QVERIFY(!QFileInfo::exists(m_root + u"/.jot/types"_s));
}

void TestVaultController::saysWhichNotesARenameCouldNotChange()
{
    if (geteuid() == 0)
        QSKIP("root can write any file");
    writeFile(m_root + u"/Bolt.md"_s, "---\ntype: Spell\n---\n");
    writeFile(m_root + u"/Ward.md"_s, "---\ntype: Spell\n---\n");
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(m_vault->writeTypeFile(u"spell"_s, u"name: Spell\n"_s));
    QTRY_VERIFY(m_vault->index()->note(u"Ward.md"_s));
    QVERIFY(QFile::setPermissions(m_root + u"/Ward.md"_s, QFileDevice::ReadOwner));
    QVariantMap form = m_vault->typeForm(u"spell"_s);
    form.insert(u"name"_s, u"Charm"_s);
    QVERIFY(m_vault->saveTypeForm(u"spell"_s, form));
    QString error;
    QCOMPARE(*notefile::read(m_root + u"/Bolt.md"_s, &error), u"---\ntype: Charm\n---\n"_s);
    QVERIFY(m_vault->problem().contains(u"Ward"_s));
    QVERIFY(QFile::setPermissions(m_root + u"/Ward.md"_s,
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner));
}

void TestVaultController::countsEachTypesNotes()
{
    // A vault of these notes only, as the sample has typed notes of its own.
    m_root = m_dir->filePath(u"Typed"_s);
    writeFile(m_root + u"/Mara.md"_s, "---\ntype: Character\nstatus: alive\n---\n");
    writeFile(m_root + u"/Soren.md"_s, "---\ntype: character\nstatus: asleep\n---\n");
    writeFile(m_root + u"/Ash Court.md"_s, "---\ntype: Location\n---\n");
    writeFile(m_root + u"/Lost.md"_s, "---\ntype: Nothing\n---\n");
    QVERIFY(m_vault->openPath(m_root));
    const QVariantMap use = m_vault->typeUse();
    QCOMPARE(use.value(u"character"_s).toMap().value(u"notes"_s).toInt(), 2);
    QCOMPARE(use.value(u"character"_s).toMap().value(u"breaking"_s).toInt(), 1);
    QCOMPARE(use.value(u"location"_s).toMap().value(u"notes"_s).toInt(), 1);
    QVERIFY(!use.contains(u"event"_s));
}

void TestVaultController::suggestsATypesKeysAndValues()
{
    writeFile(m_root + u"/Mara.md"_s, "---\ntype: Character\n---\n");
    writeFile(m_root + u"/Ash Court.md"_s, "---\ntype: Location\n---\n");
    writeFile(m_root + u"/Ashes.md"_s, "No type.\n");
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Mara.md"_s);
    const auto texts = [this](const QString &kind, const QString &key, const QString &typed) {
        QStringList found;
        for (const QVariant &item : m_vault->frontMatterSuggestions(kind, key, typed))
            found.append(item.toMap().value(u"text"_s).toString());
        return found;
    };
    // The type's own keys come first.
    QCOMPARE(texts(u"key"_s, {}, {}).mid(0, 3), (QStringList{u"role"_s, u"status"_s, u"born"_s}));
    QCOMPARE(texts(u"value"_s, u"status"_s, {}),
             (QStringList{u"alive"_s, u"dead"_s, u"unknown"_s}));
    // A link offers notes of the type it takes, written as a link.
    QCOMPARE(texts(u"value"_s, u"home"_s, u"As"_s), QStringList{u"\"[[Ash Court]]\""_s});
    QCOMPARE(texts(u"value"_s, u"home"_s, u"\"[[As"_s), QStringList{u"\"[[Ash Court]]\""_s});
    QVERIFY(texts(u"value"_s, u"type"_s, {}).contains(u"Character"_s));
}

void TestVaultController::setsPropertiesAsTheirKindsWriteThem()
{
    writeFile(m_root + u"/Mara.md"_s, "---\ntype: Character\naliases: [M]\n---\nBody.\n");
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Mara.md"_s);
    m_vault->setNoteProperty(u"home"_s, u"Ash Court"_s);
    m_vault->setNoteProperty(u"groups"_s, u"Smiths, [[Ash Court]], "_s);
    m_vault->setNoteProperty(u"born"_s, u"Year of Ash"_s);
    m_vault->setNoteProperty(u"aliases"_s, u"M, Vey"_s);
    m_vault->setNoteProperty(u"alive"_s, true);
    m_vault->setNoteProperty(u"mood"_s, u"34"_s);
    QCOMPARE(m_vault->currentText(),
             u"---\ntype: Character\naliases: [M, Vey]\nhome: \"[[Ash Court]]\"\n"
             u"groups: [\"[[Smiths]]\", \"[[Ash Court]]\"]\nborn: Year of Ash\n"
             u"alive: true\nmood: 34\n---\nBody.\n"_s);
    // A link's alias and heading, shown as written, go back as they were.
    m_vault->setNoteProperty(u"groups"_s, u"Smiths|the guild, Ash Court#Origins, Ferry"_s);
    QVERIFY(m_vault->currentText().contains(
        u"groups: [\"[[Smiths|the guild]]\", \"[[Ash Court#Origins]]\", \"[[Ferry]]\"]\n"_s));
    // A comma in a title or an item stays inside it.
    m_vault->setNoteProperty(u"groups"_s, u"[[Smith, John]], Ferry"_s);
    QVERIFY(m_vault->currentText().contains(u"groups: [\"[[Smith, John]]\", \"[[Ferry]]\"]\n"_s));
    m_vault->setNoteProperty(u"aliases"_s, u"\"Vey, Mara\", M"_s);
    QCOMPARE(readFrontMatter(splitFrontMatter(m_vault->currentText()).frontMatter)
                 .value(u"aliases"_s)
                 .toStringList(),
             (QStringList{u"Vey, Mara"_s, u"M"_s}));
    // A key no type names keeps true and false as they are, not quoted.
    m_vault->setNoteProperty(u"draft"_s, u"false"_s);
    QVERIFY(m_vault->currentText().contains(u"draft: false\n"_s));
    // A text property keeps the word as text.
    m_vault->setNoteProperty(u"born"_s, u"true"_s);
    QVERIFY(m_vault->currentText().contains(u"born: \"true\"\n"_s));
    m_vault->setNoteProperty(u"draft"_s, QString());
    m_vault->setNoteProperty(u"born"_s, u"Year of Ash"_s);
    // Empty takes the key away, and the note is saved as each changes.
    m_vault->setNoteProperty(u"born"_s, QString());
    QVERIFY(!m_vault->currentText().contains(u"born"_s));
    QVERIFY(!m_vault->unsaved());
}

void TestVaultController::tidiesTheNotesLists()
{
    const QByteArray note = "---\ntags: [a]\n---\n- [x] eggs\n- [ ] milk\n- [ ] bread\n";
    writeFile(m_root + u"/Shop.md"_s, note);
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Shop.md"_s);
    QVERIFY(m_vault->moveTicked());
    QCOMPARE(m_vault->currentText(),
             u"---\ntags: [a]\n---\n- [ ] milk\n- [ ] bread\n- [x] eggs\n"_s);
    // Again, nothing more to do.
    QVERIFY(!m_vault->moveTicked());
    // Each is one step to undo.
    QVERIFY(m_vault->undo());
    QCOMPARE(m_vault->currentText(), QString::fromUtf8(note));
    // Sorted where the cursor is, in the body after the front matter.
    m_vault->setProperty("cursorPosition", int(m_vault->currentText().indexOf(u"milk"_s)));
    QVERIFY(m_vault->sortListAtCursor());
    QCOMPARE(m_vault->currentText(),
             u"---\ntags: [a]\n---\n- [ ] bread\n- [x] eggs\n- [ ] milk\n"_s);
    QVERIFY(m_vault->untickAllToDos());
    QVERIFY(!m_vault->currentText().contains(u"[x]"_s));
    QVERIFY(m_vault->removeTickedToDos() == false);

    // In a note with Windows line breaks and a byte order mark, still the list at the cursor.
    writeFile(
        m_root + u"/Windows.md"_s,
        "\xef\xbb\xbf---\r\ntags: [a]\r\n---\r\n- b\r\n- a\r\n\r\nText.\r\n\r\n- d\r\n- c\r\n");
    m_vault->setCurrent(u"Windows.md"_s);
    const QString shown = u"---\ntags: [a]\n---\n- b\n- a\n\nText.\n\n- d\n- c\n"_s;
    m_vault->setProperty("cursorPosition", int(shown.indexOf(u"- c"_s)));
    QVERIFY(m_vault->sortListAtCursor());
    QVERIFY(m_vault->currentText().contains(u"- b\r\n- a\r\n"_s));
    QVERIFY(m_vault->currentText().contains(u"- c\r\n- d\r\n"_s));
}

void TestVaultController::switchesToAnotherFolder()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(m_vault->currentText() + u"Typed just before switching.\n"_s);
    const QString other = m_dir->filePath(u"Other"_s);
    QVERIFY(QDir().mkpath(other));
    QFile note(other + u"/Only.md"_s);
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("Just one note.\n");
    note.close();
    QSignalSpy current(m_vault.get(), &VaultController::currentChanged);

    m_vault->setIndexPath(m_dir->filePath(u"other.sqlite"_s));
    QVERIFY(m_vault->openPath(other));

    QCOMPARE(m_vault->name(), u"Other"_s);
    QCOMPARE(m_vault->noteCount(), 1);
    QCOMPARE(m_settings->vaultPath(), other);
    QVERIFY(m_vault->current().isEmpty());
    QVERIFY(!current.isEmpty());
    QString error;
    QVERIFY(notefile::read(m_root + u"/Welcome.md"_s, &error)
                ->endsWith(u"Typed just before switching.\n"_s));
}

void TestVaultController::staysWhenTheNoteShownCannotBeSaved()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    // The folder taken away, as a drive that drops out: no user, root included, can save.
    QVERIFY(QDir().rename(m_root + u"/Inbox"_s, m_root + u"/.away"_s));
    const QString typed = m_vault->currentText() + u"- [ ] eggs\n"_s;
    m_vault->edit(typed);
    const QString other = m_dir->filePath(u"Other"_s);
    QVERIFY(QDir().mkpath(other));

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*could not save.*"_s));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"could not open the vault.*"_s));
    QVERIFY(!m_vault->openPath(other));

    QCOMPARE(m_vault->root(), m_root);
    QCOMPARE(m_vault->current(), u"Inbox/Groceries.md"_s);
    QCOMPARE(m_vault->currentText(), typed);
    QVERIFY(m_vault->unsaved());
    QVERIFY(!m_vault->error().isEmpty());
    QCOMPARE(m_settings->vaultPath(), m_root);
}

void TestVaultController::listsNotebooksThatFold()
{
    QVERIFY(m_vault->openPath(m_root));
    NotebookModel &notebooks = *m_vault->notebooks();
    QCOMPARE(column(notebooks, "path"),
             (QStringList{QString(), u"Ashfall"_s, u"Ashfall/Characters"_s, u"Ashfall/Places"_s,
                          u"Ashfall/Records"_s, u"Inbox"_s, u"Recipes"_s}));
    // Each counts only its own notes, not those of the notebooks in it; All notes counts every one.
    QCOMPARE(column(notebooks, "count"),
             (QStringList{u"15"_s, u"3"_s, u"2"_s, u"1"_s, u"5"_s, u"1"_s, u"2"_s}));
    QCOMPARE(column(notebooks, "depth").at(2), u"1"_s);

    notebooks.toggle(u"Ashfall"_s);
    QCOMPARE(column(notebooks, "path"),
             (QStringList{QString(), u"Ashfall"_s, u"Inbox"_s, u"Recipes"_s}));
    QCOMPARE(m_settings->collapsedNotebooks(), QStringList{u"Ashfall"_s});
    notebooks.toggle(u"Ashfall"_s);
    QCOMPARE(notebooks.rowCount(), 7);
}

void TestVaultController::listsTagsThatFold()
{
    QVERIFY(m_vault->openPath(m_root));
    TagModel &tags = *m_vault->tagTree();
    QCOMPARE(column(tags, "tag"), (QStringList{u"ashfall"_s, u"ashfall/act-two"_s, u"baking"_s,
                                               u"cast"_s, u"cast/lead"_s, u"ferry"_s, u"food"_s}));
    const int cast = int(column(tags, "tag").indexOf(u"cast"_s));
    QCOMPARE(column(tags, "hasChildren").at(cast), u"true"_s);
    QCOMPARE(column(tags, "name").at(cast + 1), u"lead"_s);
    QCOMPARE(column(tags, "depth").at(cast + 1), u"1"_s);

    tags.toggle(u"cast"_s);
    QVERIFY(!column(tags, "tag").contains(u"cast/lead"_s));
    QCOMPARE(column(tags, "expanded").at(cast), u"false"_s);
    QCOMPARE(m_settings->collapsedTags(), QStringList{u"cast"_s});
    tags.toggle(u"cast"_s);
    QVERIFY(column(tags, "tag").contains(u"cast/lead"_s));
    // Folded under another spelling, it still opens.
    m_settings->setCollapsedTags({u"Cast"_s});
    tags.toggle(u"cast"_s);
    QVERIFY(m_settings->collapsedTags().isEmpty());
    QVERIFY(column(tags, "tag").contains(u"cast/lead"_s));

    // A parent tag lists the notes nested in it too.
    m_vault->notes()->setTag(u"cast"_s);
    QVERIFY(column(*m_vault->notes(), "path").contains(u"Ashfall/Characters/Mara Vey.md"_s));
}

void TestVaultController::listsNotesByNotebookTagAndSearch()
{
    QVERIFY(m_vault->openPath(m_root));
    NoteListModel &notes = *m_vault->notes();
    QCOMPARE(notes.rowCount(), 15);

    notes.setNotebook(u"Ashfall/Characters"_s);
    QCOMPARE(notes.rowCount(), 2);
    notes.setTag(u"cast"_s);
    QCOMPARE(notes.notebook(), QString());
    QCOMPARE(notes.rowCount(), 2);
    notes.setTag(u"food"_s);
    QCOMPARE(notes.rowCount(), 2);

    // A notebook lists its own notes, not those of the notebooks in it.
    notes.setNotebook(u"Ashfall"_s);
    QCOMPARE(notes.rowCount(), 3);
    for (const QString &path : column(notes, "path"))
        QCOMPARE(path.count(u'/'), 1);
    notes.setNotebook(u"Recipes"_s);

    // A search stays inside the notebook or tag shown, and reaches the notebooks in it.
    notes.setQuery(u"starter"_s);
    QCOMPARE(column(notes, "path"), QStringList{u"Recipes/Sourdough.md"_s});
    notes.setNotebook(u"Ashfall"_s);
    QCOMPARE(notes.rowCount(), 0);
    // A quote left open neither swallows the notebook nor the words.
    notes.setNotebook(u"Recipes"_s);
    notes.setQuery(u"\"starter"_s);
    QCOMPARE(column(notes, "path"), QStringList{u"Recipes/Sourdough.md"_s});
    notes.setNotebook(u"Ashfall"_s);
    notes.setQuery(u"waxed ledger"_s);
    QCOMPARE(column(notes, "path"), QStringList{u"Ashfall/Characters/Mara Vey.md"_s});
    QVERIFY(column(notes, "snippet").first().contains(u"<mark>"_s));
}

void TestVaultController::ordersNotesAsAsked()
{
    QVERIFY(m_vault->openPath(m_root));
    NoteListModel &notes = *m_vault->notes();
    // In All notes, a sort is the default.
    m_vault->chooseSort(u"title"_s);
    QCOMPARE(m_settings->noteSort(), u"title"_s);
    notes.setNotebook(u"Recipes"_s);
    QCOMPARE(notes.order(), u"title"_s);
    QCOMPARE(column(notes, "title"), (QStringList{u"Pancakes"_s, u"Sourdough"_s}));

    // In a notebook, the notebook keeps it, in the layout file, and the default stays.
    m_vault->chooseSort(u"updated"_s);
    QCOMPARE(m_settings->noteSort(), u"title"_s);
    QCOMPARE(m_vault->notebookSort(), u"updated"_s);
    QVERIFY(readFile(m_root + u"/.jot/layout.yaml"_s).contains(u"sort: updated"_s));
    // The other way round, the notebook keeps that too.
    m_vault->chooseSort(u"-title"_s);
    QCOMPARE(m_vault->notebookSort(), u"-title"_s);
    QCOMPARE(column(notes, "title"), (QStringList{u"Sourdough"_s, u"Pancakes"_s}));
    QVERIFY(readFile(m_root + u"/.jot/layout.yaml"_s).contains(u"-title"_s));
    m_vault->chooseSort(u"updated"_s);
    // Recently changed first.
    QTest::qWait(20);
    QFile touched(m_root + u"/Recipes/Pancakes.md"_s);
    QVERIFY(touched.open(QIODevice::Append));
    touched.write("more\n");
    touched.close();
    QSignalSpy changed(m_vault.get(), &VaultController::notesChanged);
    QVERIFY(changed.wait(3000));
    QCOMPARE(notes.order(), u"updated"_s);
    QCOMPARE(column(notes, "title").first(), u"Pancakes"_s);

    // Another notebook, its own inside it included, uses the default.
    notes.setNotebook(u"Ashfall"_s);
    QCOMPARE(notes.order(), u"title"_s);
    QVERIFY(m_vault->notebookSort().isEmpty());
    notes.setNotebook(u"Recipes"_s);
    QCOMPARE(notes.order(), u"updated"_s);

    // Back on the default.
    m_vault->chooseSort({});
    QCOMPARE(notes.order(), u"title"_s);
    QVERIFY(!readFile(m_root + u"/.jot/layout.yaml"_s).contains(u"sort:"_s));

    // A sort Jot does not know is the default, not the last notebook's.
    m_vault->chooseSort(u"updated"_s);
    QString layout = readFile(m_root + u"/.jot/layout.yaml"_s);
    layout.replace(u"sort: updated"_s, u"sort: shuffled"_s);
    QFile file(m_root + u"/.jot/layout.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(layout.toUtf8());
    file.close();
    notes.setNotebook(u"Ashfall"_s);
    m_settings->setNoteSort(u"created"_s);
    // Anything that reads the layout again, as a favorite does.
    QVERIFY(m_vault->setFavorite(u"Recipes/Pancakes.md"_s, true));
    notes.setNotebook(u"Recipes"_s);
    QCOMPARE(notes.order(), u"created"_s);
    QVERIFY(m_vault->notebookSort().isEmpty());
}

void TestVaultController::followsTheOrderInSettings()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->chooseSort(u"title"_s);
    QCOMPARE(m_settings->noteSort(), u"title"_s);
    m_settings->reset();
    QCOMPARE(m_vault->notes()->order(), u"updated"_s);
}

void TestVaultController::hidesNotesAndNotebooksFromView()
{
    QVERIFY(m_vault->openPath(m_root));
    const int before = m_vault->noteCount();
    QVERIFY(m_vault->setHidden(u"Recipes"_s, true));
    QVERIFY(m_vault->setHidden(u"Inbox/Groceries.md"_s, true));
    QCOMPARE(m_vault->hiddenPaths(), (QStringList{u"Recipes"_s, u"Inbox/Groceries.md"_s}));
    QVERIFY(readFile(m_root + u"/.jot/layout.yaml"_s).contains(u"hidden:"_s));

    // Out of the lists, the notebooks, quick open, search, tags and to-dos.
    QCOMPARE(m_vault->noteCount(), before - 3);
    const QStringList paths = column(*m_vault->notes(), "path");
    QVERIFY(!paths.contains(u"Recipes/Pancakes.md"_s));
    QVERIFY(!paths.contains(u"Inbox/Groceries.md"_s));
    QVERIFY(!column(*m_vault->notebooks(), "path").contains(u"Recipes"_s));
    m_vault->switcher()->setQuery(u"pancakes"_s);
    QCOMPARE(m_vault->switcher()->rowCount(), 0);
    m_vault->notes()->setQuery(u"starter"_s);
    QCOMPARE(m_vault->notes()->rowCount(), 0);
    m_vault->notes()->setQuery({});
    QVERIFY(!column(*m_vault->tagTree(), "tag").contains(u"food"_s));
    m_vault->tasks()->setView(u"all"_s);
    const QStringList todos = column(*m_vault->tasks(), "note");
    QVERIFY(!todos.contains(u"Pancakes"_s) && !todos.contains(u"Groceries"_s));
    QVERIFY(!todos.isEmpty());

    // Links to it still lead there.
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(m_vault->preview(u"Recipes/Pancakes.md"_s).value(u"title"_s).toString(),
             u"Pancakes"_s);

    // Undone, it is back, with nothing to say about the trash.
    QVERIFY(m_vault->undoTrashes().isEmpty());
    QVERIFY(m_vault->undo());
    QVERIFY(m_vault->redoTrashes().isEmpty());
    QCOMPARE(m_vault->hiddenPaths(), QStringList{u"Recipes"_s});
    QVERIFY(column(*m_vault->notes(), "path").contains(u"Inbox/Groceries.md"_s));
    QVERIFY(m_vault->setHidden(u"Recipes"_s, false));
    QCOMPARE(m_vault->noteCount(), before);
    // A move after hiding is undone first, as a step of its own.
    QVERIFY(m_vault->setHidden(u"Recipes/Pancakes.md"_s, true));
    QVERIFY(m_vault->moveNoteTo(u"Recipes/Pancakes.md"_s, u"Inbox"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));
    // Moved outside Jot since it was hidden, undoing that leaves it be, and says so.
    QVERIFY(QFile::rename(m_root + u"/Recipes/Pancakes.md"_s, m_root + u"/Inbox/Pancakes.md"_s));
    QVERIFY(!m_vault->undo());
    QVERIFY(m_vault->problem().contains(u"moved or gone"_s));
    QVERIFY(QFile::rename(m_root + u"/Inbox/Pancakes.md"_s, m_root + u"/Recipes/Pancakes.md"_s));
    QVERIFY(m_vault->setHidden(u"Recipes/Pancakes.md"_s, false));

    // Hiding the notebook shown shows every note instead, so new ones are not made out of
    // sight.
    m_vault->notes()->setNotebook(u"Recipes"_s);
    QVERIFY(m_vault->setHidden(u"Recipes"_s, true));
    QVERIFY(m_vault->notes()->notebook().isEmpty());
    QVERIFY(m_vault->undo());
    QVERIFY(column(*m_vault->notebooks(), "path").contains(u"Recipes"_s));

    // Trashing a notebook takes its hidden notes out of the index too; undone, they come back
    // hidden.
    QVERIFY(m_vault->setHidden(u"Inbox/Groceries.md"_s, true));
    QVERIFY(m_vault->trashNotebook(u"Inbox"_s));
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->preview(u"Inbox/Groceries.md"_s).isEmpty());
    QVERIFY(m_vault->undo());
    QCOMPARE(m_vault->hiddenPaths(), QStringList{u"Inbox/Groceries.md"_s});
    QVERIFY(!column(*m_vault->notes(), "path").contains(u"Inbox/Groceries.md"_s));
    // A hidden note trashed and brought back is hidden still.
    QVERIFY(m_vault->trashNote(u"Inbox/Groceries.md"_s, false));
    // Writing the layout for anything else leaves out the note that is gone.
    QVERIFY(m_vault->setNotebookEmoji(u"Recipes"_s, u"x"_s));
    QVERIFY(!m_vault->hiddenPaths().contains(u"Inbox/Groceries.md"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(m_vault->hiddenPaths().contains(u"Inbox/Groceries.md"_s));
}

void TestVaultController::listsFavoritesInTheirOrder()
{
    QVERIFY(m_vault->openPath(m_root));
    NoteListModel &notes = *m_vault->notes();
    notes.setNotebook(u"Recipes"_s);
    m_settings->setNoteSort(u"title"_s);
    QVERIFY(m_vault->setFavorite(u"Recipes/Sourdough.md"_s, true));
    QVERIFY(m_vault->setFavorite(u"Welcome.md"_s, true));
    QVERIFY(m_vault->isFavorite(u"Recipes/Sourdough.md"_s));
    // A notebook's list keeps its order.
    QCOMPARE(column(notes, "title"), (QStringList{u"Pancakes"_s, u"Sourdough"_s}));
    QVERIFY(readFile(m_root + u"/.jot/layout.yaml"_s).contains(u"favorites:"_s));

    // Favorites lists them in the order given, and a notebook chosen leaves it.
    notes.setFavorites(true);
    QCOMPARE(column(notes, "title"), (QStringList{u"Sourdough"_s, u"Welcome"_s}));
    QVERIFY(m_vault->moveFavorite(u"Welcome.md"_s, 0));
    QCOMPARE(column(notes, "title"), (QStringList{u"Welcome"_s, u"Sourdough"_s}));
    notes.setQuery(u"starter"_s);
    QCOMPARE(column(notes, "title"), QStringList{u"Sourdough"_s});
    notes.setQuery({});

    // Undone and done again, in its place.
    QVERIFY(m_vault->setFavorite(u"Welcome.md"_s, false));
    QCOMPARE(column(notes, "title"), QStringList{u"Sourdough"_s});
    // Undone, it is a favorite again, with nothing to say about the trash.
    QVERIFY(m_vault->undoTrashes().isEmpty());
    QVERIFY(m_vault->undo());
    QVERIFY(m_vault->redoTrashes().isEmpty());
    QCOMPARE(column(notes, "title"), (QStringList{u"Welcome"_s, u"Sourdough"_s}));
    QVERIFY(m_vault->redo());
    QCOMPARE(column(notes, "title"), QStringList{u"Sourdough"_s});

    // One gone from the vault is not counted.
    QVERIFY(m_vault->setFavorite(u"Welcome.md"_s, true));
    QVERIFY(QFile::remove(m_root + u"/Welcome.md"_s));
    QVERIFY(m_vault->setFavorite(u"Recipes/Pancakes.md"_s, true));
    QCOMPARE(m_vault->favorites(),
             (QStringList{u"Recipes/Sourdough.md"_s, u"Recipes/Pancakes.md"_s}));
    // While the file still names the one gone, places count only those there.
    QFile layout(m_root + u"/.jot/layout.yaml"_s);
    QVERIFY(layout.open(QIODevice::WriteOnly));
    layout.write("favorites:\n  notes:\n    - Gone.md\n    - Recipes/Sourdough.md\n"
                 "    - Recipes/Pancakes.md\n");
    layout.close();
    QVERIFY(m_vault->moveFavorite(u"Recipes/Sourdough.md"_s, 1));
    QCOMPARE(m_vault->favorites(),
             (QStringList{u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s}));

    // Moved, it stays a favorite.
    QVERIFY(m_vault->moveNoteTo(u"Recipes/Sourdough.md"_s, u"Ashfall"_s));
    QVERIFY(m_vault->isFavorite(u"Ashfall/Sourdough.md"_s));
    notes.setNotebook(u"Recipes"_s);
    QVERIFY(!notes.favorites());

    m_vault->chooseSort(u"created"_s);
    QCOMPARE(m_vault->notebookSort(), u"created"_s);
    m_vault->chooseSort(u"oldest"_s);
    QCOMPARE(notes.order(), u"created"_s);
}

void TestVaultController::suggestsLinksThatResolve()
{
    // A second Pancakes shares the title; links go by path, so each still finds its own.
    QVERIFY(QDir().mkpath(m_root + u"/Breakfast"_s));
    QFile twin(m_root + u"/Breakfast/Pancakes.md"_s);
    QVERIFY(twin.open(QIODevice::WriteOnly));
    twin.write("Another stack.\n");
    twin.close();
    // A front matter title the file name cannot hold: links use the file's path.
    QFile titled(m_root + u"/Inbox/meeting-2026.md"_s);
    QVERIFY(titled.open(QIODevice::WriteOnly));
    titled.write("---\ntitle: Team sync\n---\nAgenda.\n");
    titled.close();
    QVERIFY(m_vault->openPath(m_root));
    SwitcherModel &links = *m_vault->linkSuggestions();

    links.setQuery(u"team sync"_s);
    const QVariantMap meeting = links.suggestions(8).first().toMap();
    QCOMPARE(meeting.value(u"text"_s).toString(), u"Team sync"_s);
    QCOMPARE(meeting.value(u"path"_s).toString(), u"Inbox/meeting-2026.md"_s);

    links.setQuery(u"ferrywoman"_s);
    const QVariantMap mara = links.suggestions(8).first().toMap();
    QCOMPARE(mara.value(u"text"_s).toString(), u"Mara Vey"_s);
    QCOMPARE(mara.value(u"detail"_s).toString(), u"the Ferrywoman"_s);
    QCOMPARE(mara.value(u"path"_s).toString(), u"Ashfall/Characters/Mara Vey.md"_s);

    // The target written from the note shown leads back to each.
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    links.setQuery(u"pancakes"_s);
    QStringList paths;
    for (const QVariant &item : links.suggestions(8))
        paths.append(item.toMap().value(u"path"_s).toString());
    QVERIFY(paths.contains(u"Recipes/Pancakes.md"_s));
    QVERIFY(paths.contains(u"Breakfast/Pancakes.md"_s));
    for (const QString &path : std::as_const(paths))
        QCOMPARE(m_vault->index()->resolve(m_vault->linkTargetTo(path), u"Ashfall/Pitch.md"_s),
                 path);
    QCOMPARE(links.suggestions(1).size(), 1);
}

void TestVaultController::makesRenamesAndMovesNotebooks()
{
    QVERIFY(m_vault->openPath(m_root));
    m_settings->setCollapsedNotebooks({u"Ashfall"_s, u"Ashfall/Characters"_s});
    const QString made = m_vault->newNotebook(u"Ashfall"_s);
    QCOMPARE(made, u"Ashfall/New notebook"_s);
    QVERIFY(QFileInfo(m_root + u"/Ashfall/New notebook"_s).isDir());
    // Its parent opens so it shows.
    QCOMPARE(m_settings->collapsedNotebooks(), QStringList{u"Ashfall/Characters"_s});
    QVERIFY(column(*m_vault->notebooks(), "path").contains(made));

    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    m_vault->notes()->setNotebook(u"Ashfall/Characters"_s);
    QVERIFY(m_vault->renameNotebook(u"Ashfall/Characters"_s, u"Cast"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Cast/Mara Vey.md"_s);
    QVERIFY(m_vault->currentText().contains(u"[Soren](Soren.md)"_s));
    QCOMPARE(m_vault->notes()->notebook(), u"Ashfall/Cast"_s);
    QCOMPARE(m_settings->collapsedNotebooks(), QStringList{u"Ashfall/Cast"_s});
    QVERIFY(!column(*m_vault->notebooks(), "path").contains(u"Ashfall/Characters"_s));

    QVERIFY(m_vault->moveNotebook(u"Ashfall/Cast"_s, {}));
    QCOMPARE(m_vault->current(), u"Cast/Mara Vey.md"_s);
    QCOMPARE(m_vault->index()->resolve(u"Mara"_s, {}), u"Cast/Mara Vey.md"_s);
    // Into itself, or where it is, does nothing and is no problem.
    QVERIFY(!m_vault->moveNotebook(u"Ashfall"_s, u"Ashfall/New notebook"_s));
    QVERIFY(!m_vault->moveNotebook(u"Cast"_s, {}));
    QVERIFY(m_vault->problem().isEmpty());
}

void TestVaultController::followsANotebookThatMovedThoughALinkCouldNotBeRewritten()
{
    // A folder Jot cannot write in makes the rewrite of a link fail after the move. Root
    // writes anywhere, as in CI's containers, so there the failure cannot be made.
    if (geteuid() == 0)
        QSKIP("root can write in any folder");
    const QString locked = m_root + u"/Locked"_s;
    QVERIFY(QDir().mkpath(locked));
    QFile board(locked + u"/Board.md"_s);
    QVERIFY(board.open(QIODevice::WriteOnly));
    board.write("[Mara](../Ashfall/Characters/Mara%20Vey.md)\n");
    board.close();
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*could not move.*"_s));
    const bool moved = m_vault->renameNotebook(u"Ashfall/Characters"_s, u"Cast"_s);
    QFile::setPermissions(locked,
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    QVERIFY(!moved);
    QVERIFY(!m_vault->problem().isEmpty());
    // The folder did move, so the note shown and the index follow it there.
    QVERIFY(QFileInfo::exists(m_root + u"/Ashfall/Cast/Mara Vey.md"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Cast/Mara Vey.md"_s);
    QVERIFY(m_vault->index()->note(u"Ashfall/Cast/Mara Vey.md"_s));
    QVERIFY(!m_vault->index()->note(u"Ashfall/Characters/Mara Vey.md"_s));
}

void TestVaultController::countsTowardsANotebooksTarget()
{
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(QDir(m_root).mkpath(u"Novel/Part 1"_s));
    QString error;
    QVERIFY(notefile::write(m_root + u"/Novel/Ch 1.md"_s, u"One two three.\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/Novel/Part 1/Ch 2.md"_s,
                            u"---\ntitle: Not counted\n---\nFour five.\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Novel/Part 1/Ch 2.md"_s), 3000);
    QVERIFY(m_vault->setNotebookTarget(u"Novel"_s, 90000, u"2027-01-30"_s));
    QCOMPARE(m_vault->notebookTarget(u"Novel"_s),
             (QVariantMap{{u"words"_s, 90000}, {u"deadline"_s, u"2027-01-30"_s}}));

    // A note in it, or in a notebook inside it, counts the others' words, front matter aside.
    QSignalSpy changed(m_vault.get(), &VaultController::currentTargetChanged);
    m_vault->setCurrent(u"Novel/Ch 1.md"_s);
    QVariantMap target = m_vault->currentTarget();
    QCOMPARE(target.value(u"name"_s), u"Novel"_s);
    QCOMPARE(target.value(u"words"_s), 90000);
    QCOMPARE(target.value(u"deadline"_s), u"2027-01-30"_s);
    QCOMPARE(target.value(u"others"_s), 2);
    QVERIFY(!changed.isEmpty());
    m_vault->setCurrent(u"Novel/Part 1/Ch 2.md"_s);
    QCOMPARE(m_vault->currentTarget().value(u"path"_s), u"Novel"_s);
    QCOMPARE(m_vault->currentTarget().value(u"others"_s), 3);
    // What it says: the words so far, and those a day to the deadline, today counting.
    const QDate due = QDate::currentDate().addDays(4);
    QVERIFY(m_vault->setNotebookTarget(u"Novel"_s, 103, due.toString(Qt::ISODate)));
    QCOMPARE(m_vault->targetProgress(0),
             u"Novel: 3 of 103, 20 a day to make %1"_s.arg(QLocale().toString(due, u"MMM d"_s)));
    QCOMPARE(m_vault->targetProgress(1),
             u"Novel: 4 of 103, 20 a day to make %1"_s.arg(QLocale().toString(due, u"MMM d"_s)));
    QCOMPARE(m_vault->targetProgress(100), u"Novel: 103 of 103"_s);
    QVERIFY(m_vault->setNotebookTarget(u"Novel"_s, 103,
                                       QDate::currentDate().addDays(-1).toString(Qt::ISODate)));
    QVERIFY(m_vault->targetProgress(0).startsWith(u"Novel: 3 of 103, due "_s));
    // A note changed outside Jot is counted again.
    QVERIFY(notefile::write(m_root + u"/Novel/Ch 1.md"_s, u"One two three four.\n"_s, &error));
    QTRY_COMPARE_WITH_TIMEOUT(m_vault->currentTarget().value(u"others"_s), 4, 3000);
    // Anywhere else there is none, nor once it is taken away.
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->currentTarget().isEmpty());
    m_vault->setCurrent(u"Novel/Ch 1.md"_s);
    QVERIFY(m_vault->setNotebookTarget(u"Novel"_s, 0, {}));
    QVERIFY(m_vault->currentTarget().isEmpty());
    QCOMPARE(m_vault->notebookTarget(u"Novel"_s).value(u"words"_s), 0);
}

void TestVaultController::givesNotebooksAnEmoji()
{
    QVERIFY(m_vault->openPath(m_root));
    QSignalSpy changed(m_vault.get(), &VaultController::notesChanged);
    QVERIFY(m_vault->setNotebookEmoji(u"Ashfall/Characters"_s, u"🎭"_s));
    QCOMPARE(m_vault->notebookEmoji(), (QVariantMap{{u"Ashfall/Characters"_s, u"🎭"_s}}));
    QVERIFY(!changed.isEmpty());
    QVERIFY(QFile::exists(m_root + u"/.jot/layout.yaml"_s));

    // It goes with the notebook, and away when taken off.
    QVERIFY(m_vault->renameNotebook(u"Ashfall/Characters"_s, u"Cast"_s));
    QCOMPARE(m_vault->notebookEmoji(), (QVariantMap{{u"Ashfall/Cast"_s, u"🎭"_s}}));
    QVERIFY(m_vault->setNotebookEmoji(u"Ashfall/Cast"_s, {}));
    QVERIFY(m_vault->notebookEmoji().isEmpty());

    // Opening the folder again reads it from the vault.
    QVERIFY(m_vault->setNotebookEmoji(u"Ashfall"_s, u"🔥"_s));
    VaultController again(*m_settings);
    again.setIndexPath(m_dir->filePath(u"index2.sqlite"_s));
    QVERIFY(again.openPath(m_root));
    QCOMPARE(again.notebookEmoji(), (QVariantMap{{u"Ashfall"_s, u"🔥"_s}}));

    // A layout file it cannot read is not written over, and the trouble is shown.
    QFile file(m_root + u"/.jot/layout.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("folders:\n  Ashfall:\n    emoji: \xff\n");
    file.close();
    QVERIFY(!m_vault->setNotebookEmoji(u"Inbox"_s, u"📥"_s));
    QVERIFY(m_vault->problem().contains(u"layout.yaml"_s));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("folders:\n  Ashfall:\n    emoji: \xff\n"));
}

void TestVaultController::movesANoteToAnotherNotebook()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    QVERIFY(m_vault->moveNoteTo(u"Ashfall/Places/The Ferry.md"_s, u"Inbox"_s));
    QCOMPARE(m_vault->current(), u"Inbox/The Ferry.md"_s);
    QVERIFY(QFileInfo::exists(m_root + u"/Inbox/The Ferry.assets/ferry.png"_s));
    // Links to it still reach it, and its picture still shows.
    QCOMPARE(m_vault->index()->resolve(u"The Ferry"_s, {}), u"Inbox/The Ferry.md"_s);
    QVERIFY(!m_vault->attachmentPath(u"The Ferry.assets/ferry.png"_s).isEmpty());
    QVERIFY(!m_vault->moveNoteTo(u"Inbox/The Ferry.md"_s, u"Inbox"_s));
}

void TestVaultController::actsOnNotesThatAreNotShown()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Welcome.md"_s);

    // Copy link writes a link from the vault's root, which works pasted in any notebook.
    QCOMPARE(m_vault->linkTo(u"Ashfall/Characters/Soren.md"_s),
             u"[Soren](/Ashfall/Characters/Soren.md)"_s);
    QCOMPARE(m_vault->linkTo(u"Ashfall/Characters/Mara Vey.md"_s),
             u"[Mara Vey](/Ashfall/Characters/Mara%20Vey.md)"_s);
    // A link written in the note shown goes from its folder.
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    QCOMPARE(m_vault->linkTargetTo(u"Ashfall/Characters/Mara Vey.md"_s),
             u"Characters/Mara%20Vey.md"_s);
    QCOMPARE(m_vault->linkTargetTo(u"Recipes/Pancakes.md"_s), u"../Recipes/Pancakes.md"_s);
    // A hash in a name is encoded, so it is not read as a heading.
    QCOMPARE(m_vault->linkTargetTo(u"Ashfall/Chapter #1.md"_s), u"Chapter%20%231.md"_s);
    QCOMPARE(m_vault->linkTo(u"Ideas/Chapter #1.md"_s),
             u"[Chapter #1](/Ideas/Chapter%20%231.md)"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(m_vault->notebookOf(u"Recipes/Pancakes.md"_s), u"Recipes"_s);
    QCOMPARE(m_vault->notebookOf(u"Welcome.md"_s), QString());
    QVERIFY(m_vault->notebookPaths().contains(u"Ashfall/Places"_s));
    QVERIFY(!m_vault->notebookPaths().contains(QString()));

    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Sourdough.md"_s));
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
}

void TestVaultController::trashesANotebook()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Characters/Soren.md"_s);
    m_vault->notes()->setNotebook(u"Ashfall/Characters"_s);
    m_settings->setCollapsedNotebooks({u"Ashfall/Characters"_s, u"Recipes"_s});
    QCOMPARE(m_vault->notesInNotebook(u"Ashfall"_s), 11);

    QVERIFY(m_vault->trashNotebook(u"Ashfall"_s));
    QVERIFY(!QFileInfo::exists(m_root + u"/Ashfall"_s));
    // Kept in the vault's own trash here, since the tests ask for it.
    QVERIFY(QDir(m_root + u"/.jot/trash"_s).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() ==
            1);
    QCOMPARE(m_vault->current(), QString());
    QCOMPARE(m_vault->notes()->notebook(), QString());
    QCOMPARE(m_settings->collapsedNotebooks(), QStringList{u"Recipes"_s});
    QVERIFY(!m_vault->index()->note(u"Ashfall/Pitch.md"_s));
    QCOMPARE(m_vault->noteCount(), 4);

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*could not move.*"_s));
    QVERIFY(!m_vault->trashNotebook(u".jot"_s));
}

void TestVaultController::switcherFindsByTitleAliasAndPath()
{
    QVERIFY(m_vault->openPath(m_root));
    SwitcherModel &switcher = *m_vault->switcher();
    // Opened, as the quick switcher opens with nothing typed, it takes in the notes.
    switcher.setQuery({});
    QCOMPARE(switcher.rowCount(), 15);

    switcher.setQuery(u"sour"_s);
    QCOMPARE(column(switcher, "title").first(), u"Sourdough"_s);
    switcher.setQuery(u"ferrywoman"_s);
    QCOMPARE(column(switcher, "title").first(), u"Mara Vey"_s);
    QCOMPARE(column(switcher, "alias").first(), u"the Ferrywoman"_s);
    switcher.setQuery(u"places"_s);
    QCOMPARE(column(switcher, "path").first(), u"Ashfall/Places/The Ferry.md"_s);
    switcher.setQuery(u"zzz"_s);
    QCOMPARE(switcher.rowCount(), 0);
}

void TestVaultController::showsTheCurrentNote()
{
    QVERIFY(m_vault->openPath(m_root));
    QSignalSpy changed(m_vault.get(), &VaultController::currentChanged);
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QCOMPARE(changed.size(), 1);
    QCOMPARE(m_vault->currentTitle(), u"Mara Vey"_s);
    QVERIFY(m_vault->currentText().contains(u"waxed ledger"_s));
}

void TestVaultController::followsChangesOnDisk()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Welcome.md"_s);
    QSignalSpy changed(m_vault.get(), &VaultController::notesChanged);

    QFile created(m_root + u"/Inbox/Idea.md"_s);
    QVERIFY(created.open(QIODevice::WriteOnly));
    created.write("#idea a new thought\n");
    created.close();
    QFile welcome(m_root + u"/Welcome.md"_s);
    QVERIFY(welcome.open(QIODevice::WriteOnly | QIODevice::Truncate));
    welcome.write("Rewritten elsewhere.\n");
    welcome.close();

    QTRY_COMPARE_WITH_TIMEOUT(m_vault->noteCount(), 16, 3000);
    QVERIFY(m_vault->tags().contains(u"idea"_s));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->currentText().contains(u"Rewritten"_s), 3000);
    QVERIFY(!changed.isEmpty());
}

void TestVaultController::savesShortlyAfterTypingStops()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(50);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"First draft\n"_s);
    QVERIFY(m_vault->unsaved());
    QVERIFY(readFile(m_root + u"/Welcome.md"_s) != u"First draft\n"_s);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"First draft\n"_s);

    // Jot's own save is not mistaken for someone else's.
    QSignalSpy current(m_vault.get(), &VaultController::currentChanged);
    QTest::qWait(700);
    QCOMPARE(current.size(), 0);
}

void TestVaultController::savesBeforeSwitchingNotes()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"Kept\n"_s);
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Kept\n"_s);
    QVERIFY(!m_vault->unsaved());
}

void TestVaultController::savesOnlyWhenAskedWithAutosaveOff()
{
    m_settings->setAutosave(false);
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(20);
    const QString welcome = readFile(m_root + u"/Welcome.md"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"Draft\n"_s);
    QTest::qWait(200);
    QVERIFY(m_vault->unsaved());
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), welcome);

    m_vault->saveNow();
    QVERIFY(!m_vault->unsaved());
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Draft\n"_s);

    // Turning autosave back on writes what waits.
    m_vault->edit(u"Second\n"_s);
    m_settings->setAutosave(true);
    QVERIFY(!m_vault->unsaved());
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Second\n"_s);
}

void TestVaultController::asksBeforeLeavingUnsavedChanges()
{
    m_settings->setAutosave(false);
    QVERIFY(m_vault->openPath(m_root));
    const QString welcome = readFile(m_root + u"/Welcome.md"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    QSignalSpy asked(m_vault.get(), &VaultController::leavingUnsaved);

    // Nothing typed: no question.
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QCOMPARE(asked.size(), 0);
    m_vault->setCurrent(u"Welcome.md"_s);

    m_vault->edit(u"Typed\n"_s);
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QCOMPARE(asked.size(), 1);
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);

    m_vault->answerLeaving(u"stay"_s);
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
    QVERIFY(m_vault->unsaved());

    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    m_vault->answerLeaving(u"discard"_s);
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), welcome);

    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"Saved on the way out\n"_s);
    QVERIFY(!m_vault->goBack());
    QCOMPARE(asked.size(), 3);
    m_vault->answerLeaving(u"save"_s);
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Saved on the way out\n"_s);

    // A new note waits for the answer too.
    m_vault->edit(u"More\n"_s);
    QCOMPARE(m_vault->newNote(), QString());
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    m_vault->answerLeaving(u"discard"_s);
    QVERIFY(m_vault->current() != u"Recipes/Pancakes.md"_s);
}

void TestVaultController::closesOtherTabsAndThoseAfter()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Welcome.md"_s);
    for (const QString &path :
         {u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s, u"Inbox/Groceries.md"_s})
        m_vault->openInNewTab(path);
    // Those after the second go; the one shown was among them, so the second shows.
    m_vault->closeTabsAfter(1);
    QCOMPARE(m_vault->tabs(), (QStringList{u"Welcome.md"_s, u"Recipes/Pancakes.md"_s}));
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    m_vault->openInNewTab(u"Inbox/Groceries.md"_s);
    // All but the first go, and it shows.
    m_vault->closeOtherTabs(0);
    QCOMPARE(m_vault->tabs(), QStringList{u"Welcome.md"_s});
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
}

void TestVaultController::keepsNotesOpenInTabs()
{
    QVERIFY(m_vault->openPath(m_root));
    QSignalSpy changed(m_vault.get(), &VaultController::tabsChanged);
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(m_vault->tabs(), QStringList{u"Welcome.md"_s});

    // Opening another note puts it in the tab shown.
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->tabs(), QStringList{u"Recipes/Pancakes.md"_s});
    QVERIFY(!changed.isEmpty());

    // A new tab goes after the one shown, and shows.
    m_vault->openInNewTab(u"Welcome.md"_s);
    m_vault->openInNewTab(u"Recipes/Sourdough.md"_s);
    QCOMPARE(m_vault->tabs(),
             (QStringList{u"Recipes/Pancakes.md"_s, u"Welcome.md"_s, u"Recipes/Sourdough.md"_s}));
    QCOMPARE(m_vault->tabIndex(), 2);
    QCOMPARE(m_vault->current(), u"Recipes/Sourdough.md"_s);

    // A note open in another tab shows that tab rather than a second one.
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(m_vault->tabs().size(), 3);
    QCOMPARE(m_vault->tabIndex(), 1);
    m_vault->stepTab(2);
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    m_vault->stepTab(-1);
    QCOMPARE(m_vault->current(), u"Recipes/Sourdough.md"_s);

    // A renamed note keeps its tab, in the middle of the row too.
    m_vault->stepTab(-1);
    QCOMPARE(m_vault->tabIndex(), 1);
    QVERIFY(m_vault->renameCurrent(u"Hello"_s));
    QCOMPARE(m_vault->tabs().size(), 3);
    QCOMPARE(m_vault->tabIndex(), 1);
    QCOMPARE(m_vault->tabs().at(1), m_vault->current());
    QVERIFY(m_vault->current().endsWith(u"Hello.md"_s));
    QVERIFY(m_vault->renameCurrent(u"Welcome"_s));
    QCOMPARE(m_vault->tabs().at(1), u"Welcome.md"_s);
    m_vault->stepTab(1);
    QVERIFY(m_vault->renameCurrent(u"Rye"_s));
    QCOMPARE(m_vault->tabs().at(2), m_vault->current());
    QVERIFY(m_vault->current().endsWith(u"Rye.md"_s));

    // Closing the tab shown shows the one before it, at the end; closing another keeps it.
    m_vault->closeTab(2);
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
    m_vault->closeTab(0);
    QCOMPARE(m_vault->tabs(), QStringList{u"Welcome.md"_s});
    QCOMPARE(m_vault->tabIndex(), 0);

    // A tab whose note went elsewhere closes when it comes up.
    m_vault->openInNewTab(u"Recipes/Pancakes.md"_s);
    m_vault->selectTab(0);
    QVERIFY(QFile::remove(m_root + u"/Recipes/Pancakes.md"_s));
    m_vault->selectTab(1);
    QCOMPARE(m_vault->tabs(), QStringList{u"Welcome.md"_s});
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);

    m_vault->closeTab(0);
    QVERIFY(m_vault->tabs().isEmpty());
    QCOMPARE(m_vault->current(), QString());

    // A note open in a tab not shown keeps its tab when it moves to another notebook.
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->openInNewTab(u"Ashfall/Crossings.md"_s);
    m_vault->selectTab(0);
    QVERIFY(m_vault->moveNoteTo(u"Ashfall/Crossings.md"_s, u"Recipes"_s));
    QCOMPARE(m_vault->tabs(), (QStringList{u"Welcome.md"_s, u"Recipes/Crossings.md"_s}));
    m_vault->selectTab(1);
    QCOMPARE(m_vault->current(), u"Recipes/Crossings.md"_s);
    m_vault->closeTab(1);

    // Trashing the note shown, with others open, shows the tab after it.
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->openInNewTab(u"Ashfall/Pitch.md"_s);
    m_vault->openInNewTab(u"Ashfall/Route.md"_s);
    m_vault->selectTab(1);
    QVERIFY(m_vault->trashNote(u"Ashfall/Pitch.md"_s, false));
    QTRY_COMPARE(m_vault->current(), u"Ashfall/Route.md"_s);
    QCOMPARE(m_vault->tabs(), (QStringList{u"Welcome.md"_s, u"Ashfall/Route.md"_s}));
    QCOMPARE(m_vault->tabIndex(), 1);
}

void TestVaultController::makesNotesFromTemplates()
{
    QVERIFY(QDir(m_root).mkpath(u"Templates"_s));
    QString error;
    QVERIFY(notefile::write(m_root + u"/Templates/Meeting.md"_s,
                            u"---\ntags: [meeting]\n---\n# {{title}}\n\nOn {{date}}\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    const QVariantList templates = m_vault->templates();
    QCOMPARE(templates.size(), 1);
    QCOMPARE(templates.first().toMap().value(u"title"_s).toString(), u"Meeting"_s);

    m_vault->notes()->setNotebook(u"Recipes"_s);
    const QString made =
        m_vault->newNoteFromTemplate(templates.first().toMap().value(u"path"_s).toString());
    QCOMPARE(made, u"Recipes/Untitled.md"_s);
    QCOMPARE(m_vault->current(), made);
    const QString text = readFile(m_root + u"/"_s + made);
    QVERIFY(text.contains(u"created: "_s));
    QVERIFY(text.contains(u"tags: [meeting]"_s));
    QVERIFY(text.contains(u"# Untitled\n\nOn "_s + QDate::currentDate().toString(Qt::ISODate)));
    QVERIFY(!text.contains(u"{{"_s));
}

void TestVaultController::opensTodaysNote()
{
    QVERIFY(QDir(m_root).mkpath(u"Templates"_s));
    QString error;
    QVERIFY(notefile::write(m_root + u"/Templates/Daily.md"_s,
                            u"# {{date:dddd D MMMM}}\n\n- [ ] \n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setToday(QDate(2026, 11, 8));
    QCOMPARE(m_vault->openDailyNote(), u"Daily/2026-11-08.md"_s);
    QCOMPARE(m_vault->current(), u"Daily/2026-11-08.md"_s);
    QVERIFY(readFile(m_root + u"/Daily/2026-11-08.md"_s).contains(u"# Sunday 8 November\n"_s));
    QVERIFY(m_vault->notebookPaths().contains(u"Daily"_s));

    // The second time it is the same note, as it was left.
    m_vault->edit(u"Written\n"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(m_vault->openDailyNote(), u"Daily/2026-11-08.md"_s);
    QCOMPARE(m_vault->currentText(), u"Written\n"_s);

    // Without a daily template, a new day starts empty but for when it was made.
    QVERIFY(QFile::remove(m_root + u"/Templates/Daily.md"_s));
    m_vault->setToday(QDate(2026, 11, 9));
    QCOMPARE(m_vault->openDailyNote(), u"Daily/2026-11-09.md"_s);
    QVERIFY(readFile(m_root + u"/Daily/2026-11-09.md"_s).startsWith(u"---\ncreated: "_s));
}

void TestVaultController::countsTheWordsWrittenToday()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setToday(QDate(2026, 11, 8));
    QCOMPARE(m_vault->wordsToday(), 0);
    QSignalSpy changed(m_vault.get(), &VaultController::statsChanged);
    m_vault->setCurrent(u"Welcome.md"_s);
    const QString before = m_vault->currentText();
    m_vault->edit(before + u"\nThree more words\n"_s);
    m_vault->saveNow();
    QCOMPARE(m_vault->wordsToday(), 3);
    QVERIFY(!changed.isEmpty());
    QCOMPARE(m_vault->streak(), 1);
    QCOMPARE(QDir(m_root + u"/.jot/stats"_s).entryList(QDir::Files).size(), 1);

    // Front matter is no writing; taking words away takes them off the day.
    m_vault->edit(u"---\ntitle: Hello there\n---\n"_s + before + u"\nThree more\n"_s);
    m_vault->saveNow();
    QCOMPARE(m_vault->wordsToday(), 2);

    // With a goal, the day counts toward a streak once it gets there.
    m_settings->setDailyWordGoal(10);
    QCOMPARE(m_vault->streak(), 0);
}

void TestVaultController::exportsThroughPandoc()
{
    // A note with a picture of its own, to export while another is shown.
    QString error;
    QVERIFY(QDir(m_root).mkpath(u"Recipes/Pic.assets"_s));
    QVERIFY(notefile::write(m_root + u"/Recipes/Pic.md"_s,
                            u"![photo.png](Pic.assets/photo.png)\n"_s, &error));
    QVERIFY(QImage(4, 4, QImage::Format_RGB32).save(m_root + u"/Recipes/Pic.assets/photo.png"_s));
    QVERIFY(m_vault->openPath(m_root));
    QSignalSpy exported(m_vault.get(), &VaultController::exported);
    // A Pandoc that writes what it was given into the file it was asked for, run in the
    // export's own folder, beside the note it reads, with TeX kept to it.
    const QString pandoc = m_dir->filePath(u"pandoc"_s);
    QVERIFY(notefile::write(pandoc,
                            u"#!/bin/sh\n[ \"$openin_any\" = p ] || exit 4\n"
                            "[ -f note.md ] || exit 5\n"
                            "for a; do case $a in --output=*) out=${a#--output=};; esac;"
                            " last=$a; done\n[ -f \"${last%/*}/manuscript.css\" ] || exit 3\n"
                            "cat \"$last\" > \"$out\"\n"_s,
                            &error));
    QFile::setPermissions(pandoc, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    m_vault->setPandoc(pandoc);
    QVERIFY(m_vault->pandocFound());

    const QString out = m_dir->filePath(u"Welcome.docx"_s);
    m_vault->exportNote(u"Welcome.md"_s, u"docx"_s, u"manuscript"_s, QUrl::fromLocalFile(out));
    QTRY_COMPARE(exported.size(), 1);
    QCOMPARE(exported.first(), (QVariantList{true, out}));
    QVERIFY(QFileInfo(out).size() > 0);

    // A note exported from the list, with none shown, finds its own picture.
    m_vault->setCurrent({});
    const QString picture = m_dir->filePath(u"Pic.docx"_s);
    m_vault->exportNote(u"Recipes/Pic.md"_s, u"docx"_s, u"standard"_s,
                        QUrl::fromLocalFile(picture));
    QTRY_COMPARE(exported.size(), 2);
    QVERIFY(exported.last().first().toBool());
    QCOMPARE(readFile(picture),
             u"![photo.png](<%1>)\n"_s.arg(m_root + u"/Recipes/Pic.assets/photo.png"_s));

    // What Pandoc says on failing comes back.
    m_vault->setPdfEngines({u"pdflatex"_s});
    QVERIFY(
        notefile::write(pandoc, u"#!/bin/sh\necho 'pdflatex not found' >&2\nexit 47\n"_s, &error));
    m_vault->exportNote(u"Welcome.md"_s, u"pdf"_s, u"standard"_s, QUrl::fromLocalFile(out));
    QTRY_COMPARE(exported.size(), 3);
    QCOMPARE(exported.last().first().toBool(), false);
    QVERIFY(exported.last().last().toString().contains(u"pdflatex not found"_s));

    // LaTeX without a package Pandoc needs: Typst makes the PDF instead, when it is there.
    QVERIFY(notefile::write(pandoc,
                            u"#!/bin/sh\nfor a; do case $a in --output=*) out=${a#--output=};;"
                            " --pdf-engine=pdflatex) echo \"! LaTeX Error: File \\`xcolor.sty'"
                            " not found.\"; exit 43;; --pdf-engine=*) engine=${a#--pdf-engine=};;"
                            " esac; done\necho \"$engine\" > \"$out\"\n"_s,
                            &error));
    const QString pdf = m_dir->filePath(u"Welcome.pdf"_s);
    m_vault->setPdfEngines({u"pdflatex"_s, u"xelatex"_s, u"typst"_s, u"weasyprint"_s});
    m_vault->exportNote(u"Welcome.md"_s, u"pdf"_s, u"standard"_s, QUrl::fromLocalFile(pdf));
    QTRY_COMPARE(exported.size(), 4);
    QCOMPARE(exported.last(), (QVariantList{true, pdf}));
    QCOMPARE(readFile(pdf).trimmed(), u"typst"_s);
    // Without one, it says which packages to install.
    m_vault->setPdfEngines({u"pdflatex"_s});
    m_vault->exportNote(u"Welcome.md"_s, u"pdf"_s, u"standard"_s, QUrl::fromLocalFile(pdf));
    QTRY_COMPARE(exported.size(), 5);
    QCOMPARE(exported.last().first().toBool(), false);
    QVERIFY(exported.last().last().toString().contains(u"xcolor.sty"_s));
    QVERIFY(exported.last().last().toString().contains(u"pandoc-pdf"_s));
    // With no PDF engine at all, Pandoc is not run.
    m_vault->setPdfEngines({});
    QVERIFY(!m_vault->pdfEngineFound());
    m_vault->exportNote(u"Welcome.md"_s, u"pdf"_s, u"standard"_s, QUrl::fromLocalFile(pdf));
    QTRY_COMPARE(exported.size(), 6);
    QCOMPARE(exported.last().first().toBool(), false);
    QVERIFY(exported.last().last().toString().contains(u"pandoc-pdf"_s));

    m_vault->setPandoc(m_dir->filePath(u"missing"_s));
    QVERIFY(!m_vault->pandocFound());
}

void TestVaultController::attachesARecordingToTheNoteItBeganIn()
{
    QVERIFY(m_vault->openPath(m_root));
    QFile sound(m_dir->filePath(u"Take.wav"_s));
    QVERIFY(sound.open(QIODevice::WriteOnly));
    sound.write("RIFF");
    sound.close();
    // Begun in Pancakes, finished with Welcome shown: it goes to the end of Pancakes.
    m_vault->setCurrent(u"Welcome.md"_s);
    const QString welcome = m_vault->currentText();
    QVERIFY(
        m_vault->attachToNoteEnd(u"Recipes/Pancakes.md"_s, QUrl::fromLocalFile(sound.fileName())));
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Pancakes.assets/Take.wav"_s));
    QVERIFY(readFile(m_root + u"/Recipes/Pancakes.md"_s)
                .endsWith(u"\n\n![](Pancakes.assets/Take.wav)\n"_s));
    QCOMPARE(m_vault->currentText(), welcome);

    // A note gone since gets nothing, and no folder for it.
    QVERIFY(!m_vault->attachToNoteEnd(u"Recipes/Gone.md"_s, QUrl::fromLocalFile(sound.fileName())));
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Gone.assets"_s));
}

void TestVaultController::keepsPastVersionsWhileEditing()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    const QString welcome = readFile(m_root + u"/Welcome.md"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->historyOf(u"Welcome.md"_s).isEmpty());

    // The note as it was before editing is kept, then no more until the interval passes.
    m_vault->edit(u"One\n"_s);
    m_vault->saveNow();
    m_vault->edit(u"Two\n"_s);
    m_vault->saveNow();
    QVariantList history = m_vault->historyOf(u"Welcome.md"_s);
    QCOMPARE(history.size(), 1);
    QCOMPARE(m_vault->versionText(history.first().toMap().value(u"path"_s).toString()), welcome);

    m_vault->setHistoryInterval(0);
    m_vault->edit(u"Three\n"_s);
    m_vault->saveNow();
    history = m_vault->historyOf(u"Welcome.md"_s);
    QCOMPARE(history.size(), 2);
    QCOMPARE(m_vault->versionText(history.first().toMap().value(u"path"_s).toString()), u"Two\n"_s);

    // Ticking a to-do in a note not shown keeps its version too.
    const QString soren = readFile(m_root + u"/Ashfall/Characters/Soren.md"_s);
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, true,
                                 u"decide what he wants by act two @p3"_s));
    history = m_vault->historyOf(u"Ashfall/Characters/Soren.md"_s);
    QCOMPARE(history.size(), 1);
    QCOMPARE(m_vault->versionText(history.first().toMap().value(u"path"_s).toString()), soren);

    // A note made where one was moved from keeps its first version, though soon after.
    m_vault->setHistoryInterval(60 * 60 * 1000);
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->renameCurrent(u"Welcome back"_s));
    QVERIFY(m_vault->historyOf(u"Welcome.md"_s).isEmpty());
    QCOMPARE(m_vault->newNote(u"Welcome"_s), u"Welcome.md"_s);
    m_vault->edit(u"A new welcome\n"_s);
    m_vault->saveNow();
    QCOMPARE(m_vault->historyOf(u"Welcome.md"_s).size(), 1);

    // Only versions can be read this way.
    QVERIFY(m_vault->versionText(u"Welcome.md"_s).isEmpty());
    QVERIFY(m_vault->versionText(u".jot/history/../Welcome.md"_s).isEmpty());
}

void TestVaultController::restoresAPastVersion()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setHistoryInterval(0);
    const QString welcome = readFile(m_root + u"/Welcome.md"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"Rewritten\n"_s);
    m_vault->saveNow();
    const QString original =
        m_vault->historyOf(u"Welcome.md"_s).first().toMap().value(u"path"_s).toString();

    // Typing not yet saved is part of what the restore replaces and keeps, however soon.
    m_vault->setHistoryInterval(60 * 60 * 1000);
    m_vault->edit(u"Rewritten twice\n"_s);
    QSignalSpy current(m_vault.get(), &VaultController::currentChanged);
    QVERIFY(m_vault->restoreVersion(original));
    QCOMPARE(current.size(), 1);
    QCOMPARE(m_vault->currentText(), welcome);
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), welcome);
    const QVariantList history = m_vault->historyOf(u"Welcome.md"_s);
    QCOMPARE(m_vault->versionText(history.first().toMap().value(u"path"_s).toString()),
             u"Rewritten twice\n"_s);

    // So the restore itself can be undone.
    QVERIFY(m_vault->restoreVersion(history.first().toMap().value(u"path"_s).toString()));
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Rewritten twice\n"_s);

    // Another note's versions are not restored over this one.
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QVERIFY(!m_vault->restoreVersion(original));
}

void TestVaultController::aRestoreThatCannotBeSavedChangesNothing()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setHistoryInterval(0);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"Rewritten\n"_s);
    m_vault->saveNow();
    const QString original =
        m_vault->historyOf(u"Welcome.md"_s).first().toMap().value(u"path"_s).toString();

    QFile root(m_root);
    const QFile::Permissions open = root.permissions();
    QVERIFY(root.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
    const auto unlock = qScopeGuard([&] { root.setPermissions(open); });
    QFile probe(m_root + u"/probe"_s);
    if (probe.open(QIODevice::WriteOnly))
        QSKIP("permissions are not enforced here, as when tests run as root");

    // The note stays as it was, with nothing waiting to save.
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"could not save"_s));
    QSignalSpy shown(m_vault.get(), &VaultController::currentChanged);
    QVERIFY(!m_vault->restoreVersion(original));
    QCOMPARE(m_vault->currentText(), u"Rewritten\n"_s);
    QVERIFY(!m_vault->unsaved());
    QVERIFY(m_vault->problem().isEmpty());
    QCOMPARE(shown.size(), 0);
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Rewritten\n"_s);
}

void TestVaultController::saysWhenEachVersionIsFrom()
{
    QVERIFY(m_vault->openPath(m_root));
    const Vault vault(m_root);
    const NoteHistory history(vault);
    const QDateTime today(QDate::currentDate(), QTime(9, 15, 30));
    QString error;
    for (const QDateTime &written :
         {today, today.addSecs(15), today.addSecs(25 * 60), today.addDays(-1), today.addDays(-30)})
        QVERIFY(history.keep(u"Welcome.md"_s, written.toString(Qt::ISODate), written, &error));

    QStringList labels;
    for (const QVariant &version : m_vault->historyOf(u"Welcome.md"_s))
        labels.append(version.toMap().value(u"label"_s).toString());
    const QLocale locale;
    const auto at = [&](const QTime &time) { return locale.toString(time, QLocale::ShortFormat); };
    // Newest first. The two from 9:15 differ by their seconds; the rest say the minute.
    QCOMPARE(labels.size(), 5);
    QCOMPARE(labels.at(0), u"Today, "_s + at(QTime(9, 40, 30)));
    QVERIFY(labels.at(1).startsWith(u"Today, "_s));
    QVERIFY(labels.at(1) != labels.at(2));
    QVERIFY(labels.at(1) != u"Today, "_s + at(QTime(9, 15)));
    QCOMPARE(labels.at(3), u"Yesterday, "_s + at(QTime(9, 15, 30)));
    QCOMPARE(labels.at(4), locale.toString(today.date().addDays(-30), QLocale::ShortFormat) +
                               u", "_s + at(QTime(9, 15, 30)));
}

void TestVaultController::keepsTheOtherVersionWhenBothChanged()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(u"Mine\n"_s);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Welcome.md"_s, u"Theirs\n"_s, &error));

    QTRY_COMPARE_WITH_TIMEOUT(QDir(m_root).entryList({u"Welcome (conflict *).md"_s}).size(), 1,
                              3000);
    const QString copy = QDir(m_root).entryList({u"Welcome (conflict *).md"_s}).first();
    QCOMPARE(readFile(m_root + u'/' + copy), u"Theirs\n"_s);
    m_vault->saveNow();
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"Mine\n"_s);
}

void TestVaultController::keepsTheOtherVersionOfADataFileAsOne()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/cast.csv"_s, u"name\nMara\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setCurrent(u"cast.csv"_s);
    m_vault->edit(u"name\nMara Vey\n"_s);
    QVERIFY(notefile::write(m_root + u"/cast.csv"_s, u"name\nSoren\n"_s, &error));
    // The other version is kept as a CSV file too, never a note.
    QTRY_COMPARE_WITH_TIMEOUT(QDir(m_root).entryList({u"cast (conflict *).csv"_s}).size(), 1, 3000);
    QVERIFY(QDir(m_root).entryList({u"*conflict*.md"_s}).isEmpty());
}

void TestVaultController::mergesOutsideEditsToOtherLines()
{
    QString error;
    QVERIFY(
        notefile::write(m_root + u"/List.md"_s, u"# List\n\n- one\n- two\n- three\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setCurrent(u"List.md"_s);
    QSignalSpy changed(m_vault.get(), &VaultController::currentChanged);
    m_vault->edit(u"# Shopping\n\n- one\n- two\n- three\n"_s);
    QVERIFY(notefile::write(m_root + u"/List.md"_s, u"# List\n\n- one\n- two\n- three\n- four\n"_s,
                            &error));

    // Both edits stay, with nothing kept aside, and the merge is yet to be saved.
    QTRY_COMPARE_WITH_TIMEOUT(m_vault->currentText(),
                              u"# Shopping\n\n- one\n- two\n- three\n- four\n"_s, 3000);
    QVERIFY(!changed.isEmpty());
    QVERIFY(m_vault->unsaved());
    QVERIFY(QDir(m_root).entryList({u"List (conflict *).md"_s}).isEmpty());
    m_vault->saveNow();
    QCOMPARE(readFile(m_root + u"/List.md"_s), u"# Shopping\n\n- one\n- two\n- three\n- four\n"_s);

    // A file that already holds what was typed leaves nothing to save.
    m_vault->edit(u"# Shopping\n\n- one\n- two\n- three\n- four\n- five\n"_s);
    QVERIFY(notefile::write(m_root + u"/List.md"_s,
                            u"# Shopping\n\n- one\n- two\n- three\n- four\n- five\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 3000);
}

void TestVaultController::mergesKeepingLineEndingsAndTheByteOrderMark()
{
    const QString start = u"\ufeff# List\r\n\r\n- one\r\n- two\r\n"_s;
    QString error;
    QVERIFY(notefile::write(m_root + u"/Windows.md"_s, start, &error));
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setSaveDelay(60000);
    m_vault->setCurrent(u"Windows.md"_s);
    // The editor's text: plain line breaks, no mark.
    m_vault->edit(u"# Shopping\n\n- one\n- two\n"_s);
    QVERIFY(notefile::write(m_root + u"/Windows.md"_s, start + u"- three\r\n"_s, &error));

    const QString merged = u"\ufeff# Shopping\r\n\r\n- one\r\n- two\r\n- three\r\n"_s;
    QTRY_COMPARE_WITH_TIMEOUT(m_vault->currentText(), merged, 3000);
    QVERIFY(QDir(m_root).entryList({u"Windows (conflict *).md"_s}).isEmpty());
    m_vault->saveNow();
    QCOMPARE(readFile(m_root + u"/Windows.md"_s), merged);
    // The cursor, at the end of "two" in the editor, stays there.
    QCOMPARE(m_vault->movedCursor(u"# Shopping\n\n- one\n- two\n"_s, 23), 23);
}

void TestVaultController::makesNewNotesInTheNotebookShown()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->notes()->setNotebook(u"Recipes"_s);
    QCOMPARE(m_vault->newNote(), u"Recipes/Untitled.md"_s);
    QCOMPARE(m_vault->newNote(), u"Recipes/Untitled 2.md"_s);
    QCOMPARE(m_vault->current(), u"Recipes/Untitled 2.md"_s);
    QCOMPARE(m_vault->notes()->rowCount(), 4);
    QVERIFY(m_vault->currentText().startsWith(u"---\ncreated: "_s));
}

void TestVaultController::makesDataFilesThatOpenAsTables()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->notes()->setNotebook(u"Recipes"_s);
    QCOMPARE(m_vault->dataKinds().size(), 5);
    for (const QVariant &each : m_vault->dataKinds()) {
        const QString kind = each.toMap().value(u"kind"_s).toString();
        if (kind == u"schema")
            continue;
        const QString path = m_vault->newFile(kind);
        QCOMPARE(path, u"Recipes/Untitled."_s + kind);
        QCOMPARE(m_vault->current(), path);
        QCOMPARE(m_vault->currentKind(), kind);
        QCOMPARE(readFile(m_root + u'/' + path), jot::Vault::starterData(kind));
        // One record, so it is a table from the start.
        QString why;
        const std::optional<jot::DataTable> table =
            jot::DataTable::read(kind, m_vault->currentText(), &why);
        QVERIFY2(table, qPrintable(why));
        QCOMPARE(table->rowCount(), 1);
    }
    QCOMPARE(m_vault->newFile(u"json"_s), u"Recipes/Untitled 2.json"_s);
    QVERIFY(m_vault->newFile(u"exe"_s).isEmpty());

    // A schema file describes those records, and the starter JSON keeps to it.
    QCOMPARE(m_vault->newFile(u"schema"_s), u"Recipes/Untitled.schema.json"_s);
    const QJsonDocument schema =
        QJsonDocument::fromJson(readFile(m_root + u"/Recipes/Untitled.schema.json"_s).toUtf8());
    QVERIFY(schema.isObject());
    const std::optional<QJsonValue> starter =
        jot::dataAsJson(u"json"_s, jot::Vault::starterData(u"json"_s));
    QVERIFY(starter);
    QVERIFY(jot::checkSchema(schema.object(), *starter).isEmpty());
    QCOMPARE(m_vault->newFile(u"schema"_s), u"Recipes/Untitled 2.schema.json"_s);
}

void TestVaultController::makesASchemaForADataFile()
{
    QVERIFY(m_vault->openPath(m_root));
    QDir().mkpath(m_root + u"/Books"_s);
    QFile file(m_root + u"/Books/reading.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("books:\n  - title: Dune\n    pages: 412\n  - title: Kindred\n    pages: null\n");
    file.close();

    QVERIFY(jot::VaultController::takesSchema(u"Books/reading.yaml"_s));
    QVERIFY(!jot::VaultController::takesSchema(u"Books/reading.schema.json"_s));
    QVERIFY(!jot::VaultController::takesSchema(u"Books/Dune.md"_s));

    // Written beside the file and shown, and the file keeps to it from the start.
    QCOMPARE(m_vault->newSchemaFor(u"Books/reading.yaml"_s), u"Books/reading.schema.json"_s);
    QCOMPARE(m_vault->current(), u"Books/reading.schema.json"_s);
    QString text = readFile(m_root + u"/Books/reading.yaml"_s);
    QVERIFY(jot::checkDataFile(m_root + u"/Books/reading.yaml"_s, text).isEmpty());
    const QString schema = readFile(m_root + u"/Books/reading.schema.json"_s);
    QVERIFY2(schema.contains(u"\"pages\": { \"type\": [\"integer\", \"null\"] }"_s),
             qPrintable(schema));

    // A file that has one already says so, rather than writing another.
    QVERIFY(m_vault->newSchemaFor(u"Books/reading.yaml"_s).isEmpty());
    QVERIFY(m_vault->problem().contains(u"reading.schema.json"_s));
}

void TestVaultController::namesAnEmptyNoteIntoADataFile()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->notes()->setNotebook(u"Recipes"_s);
    QVERIFY(!m_vault->newNote().isEmpty());
    QVERIFY(m_vault->renameCurrent(u"Shopping.csv"_s));
    QCOMPARE(m_vault->current(), u"Recipes/Shopping.csv"_s);
    QCOMPARE(m_vault->currentKind(), u"csv"_s);
    QCOMPARE(readFile(m_root + u"/Recipes/Shopping.csv"_s), jot::Vault::starterData(u"csv"_s));
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Untitled.md"_s));
    // The note it was is no version of the table.
    QVERIFY(m_vault->historyOf(u"Recipes/Shopping.csv"_s).isEmpty());

    // Front matter the reader skips, such as a comment or a list, is still something to keep.
    for (const QString &kept : {u"# my settings"_s, u"- a"_s}) {
        QVERIFY(!m_vault->newNote().isEmpty());
        const QString note = m_vault->current();
        m_vault->edit(u"---\n"_s + kept + u"\n---\n"_s);
        QVERIFY(m_vault->renameCurrent(u"Kept.csv"_s));
        QCOMPARE(m_vault->currentKind(), u"markdown"_s);
        QVERIFY(m_vault->currentText().contains(kept));
        QVERIFY(note.endsWith(u".md"_s));
    }

    // A note with words in it keeps them, as a note.
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QVERIFY(m_vault->renameCurrent(u"Pancakes.csv"_s));
    QCOMPARE(m_vault->currentKind(), u"markdown"_s);
    QVERIFY(m_vault->current().endsWith(u".md"_s));
    QVERIFY(m_vault->currentText().contains(u"flour"_s, Qt::CaseInsensitive));
}

void TestVaultController::renamingRewritesLinksAndKeepsTheTitle()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    QVERIFY(m_vault->renameCurrent(u"The Rope Ferry"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Places/The Rope Ferry.md"_s);
    QCOMPARE(m_vault->currentTitle(), u"The Rope Ferry"_s);
    QVERIFY(readFile(m_root + u"/Ashfall/Pitch.md"_s)
                .contains(u"[The Ferry](Places/The%20Rope%20Ferry.md)"_s));
    QVERIFY(readFile(m_root + u"/Ashfall/Characters/Mara Vey.md"_s)
                .contains(u"[The Ferry](../Places/The%20Rope%20Ferry.md)"_s));

    // A title the file name cannot hold goes into the front matter, and out again.
    QVERIFY(m_vault->renameCurrent(u"Ferry: the rope one"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Places/Ferry the rope one.md"_s);
    QCOMPARE(m_vault->currentTitle(), u"Ferry: the rope one"_s);
    QVERIFY(m_vault->currentText().contains(u"title: \"Ferry: the rope one\""_s));
    QVERIFY(m_vault->renameCurrent(u"Ferry"_s));
    QVERIFY(!m_vault->currentText().contains(u"title:"_s));
    QVERIFY(!m_vault->renameCurrent(u"  "_s));
}

void TestVaultController::keepsAttachmentsOtherNotesUse()
{
    QString error;
    for (const auto &[path, text] : {std::pair{u"Mara.md"_s, u"![map](Mara.assets/map.png)\n"_s},
                                     {u"Mara.assets/map.png"_s, u"png"_s},
                                     {u"Scene.md"_s, u"![map](Mara.assets/map.png)\n"_s},
                                     {u"Kit.md"_s, u"![cat](Kit.assets/cat.png)\n"_s},
                                     {u"Kit.assets/cat.png"_s, u"png"_s}}) {
        QVERIFY(QDir().mkpath(QFileInfo(m_root + u'/' + path).path()));
        QVERIFY(notefile::write(m_root + u'/' + path, text, &error));
    }
    QVERIFY(m_vault->openPath(m_root));
    QCOMPARE(m_vault->notesUsingAttachments(u"Mara.md"_s), QStringList{u"Scene.md"_s});
    QVERIFY(m_vault->notesUsingAttachments(u"Kit.md"_s).isEmpty());

    QVERIFY(m_vault->trashNote(u"Mara.md"_s, true));
    QVERIFY(!QFileInfo::exists(m_root + u"/Mara.md"_s));
    QVERIFY(QFileInfo::exists(m_root + u"/Mara.assets/map.png"_s));
    QVERIFY(m_vault->trashNote(u"Kit.md"_s, false));
    QVERIFY(!QFileInfo::exists(m_root + u"/Kit.assets"_s));
}

void TestVaultController::removesAttachmentFoldersLeftEmpty()
{
    QVERIFY(QDir().mkpath(m_root + u"/Recipes/Pancakes.assets"_s));
    QFile photo(m_root + u"/Recipes/Pancakes.assets/photo.png"_s);
    QVERIFY(photo.open(QIODevice::WriteOnly));
    photo.close();
    QVERIFY(QDir().mkpath(m_root + u"/Inbox/Groceries.assets"_s));

    // Opening the notes folder takes one already empty, and opening a note whose last attachment
    // was deleted elsewhere takes its.
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(!QFileInfo::exists(m_root + u"/Inbox/Groceries.assets"_s));
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Pancakes.assets"_s));
    QVERIFY(photo.remove());
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Pancakes.assets"_s));
}

void TestVaultController::trashesTheNoteShown()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QVERIFY(m_vault->trashCurrent());
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));
    QCOMPARE(m_vault->current(), QString());
    QCOMPARE(m_vault->noteCount(), 14);

    // Trash lists it, in place of the tasks, to read and bring back.
    m_vault->setShowingTasks(true);
    m_vault->setShowingTrash(true);
    QVERIFY(!m_vault->showingTasks());
    TrashModel *trash = m_vault->trash();
    QCOMPARE(trash->rowCount(), 1);
    const QModelIndex first = trash->index(0);
    QCOMPARE(first.data(TrashModel::TitleRole).toString(), u"Pancakes"_s);
    QCOMPARE(first.data(TrashModel::FolderRole).toString(), u"Recipes"_s);
    QVERIFY(!first.data(TrashModel::DeletedRole).toString().isEmpty());
    const QString location = first.data(TrashModel::LocationRole).toString();
    QVERIFY(m_vault->trashedText(location).contains(u"flour"_s, Qt::CaseInsensitive));
    // Only what is listed can be read through it.
    QCOMPARE(m_vault->trashedText(m_root + u"/Recipes/Pasta.md"_s), QString());

    QCOMPARE(m_vault->restoreTrashed(location), u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    QVERIFY(!m_vault->showingTrash());
    QCOMPARE(m_vault->noteCount(), 15);
    QCOMPARE(trash->rowCount(), 0);
    QCOMPARE(m_vault->restoreTrashed(location), QString());
    // Tasks takes the column back from Trash.
    m_vault->setShowingTrash(true);
    m_vault->setShowingTasks(true);
    QVERIFY(!m_vault->showingTrash());
}

void TestVaultController::deletesForGoodAndExpiresTheTrash()
{
    // An old note in the trash goes on to the desktop's when the vault opens, if settings say so.
    const QString old = m_root + u"/.jot/trash/20200101-120000/Recipes/Old.md"_s;
    QVERIFY(QDir().mkpath(QFileInfo(old).path()));
    QFile file(old);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QStringList discarded;
    m_vault->setDiscard([&discarded](const QString &path) {
        discarded << path;
        return QFile::remove(path);
    });
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(discarded.isEmpty());
    m_settings->setTrashDays(30);
    QCOMPARE(discarded, QStringList{old});

    QVERIFY(m_vault->trashNote(u"Recipes/Pancakes.md"_s, false));
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    m_vault->setShowingTrash(true);
    TrashModel *trash = m_vault->trash();
    QCOMPARE(trash->rowCount(), 2);
    const QString location = trash->index(0).data(TrashModel::LocationRole).toString();
    QVERIFY(m_vault->deleteTrashed(location));
    QVERIFY(!QFileInfo::exists(location));
    QCOMPARE(trash->rowCount(), 1);
    QVERIFY(!m_vault->deleteTrashed(location));
    QVERIFY(m_vault->emptyTrash());
    QCOMPARE(trash->rowCount(), 0);
    QVERIFY(!QFileInfo::exists(m_root + u"/.jot/trash"_s));
}

void TestVaultController::searchFindsNotesInTheTrash()
{
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    TrashModel *hits = m_vault->trashHits();
    QCOMPARE(hits->rowCount(), 0);
    m_vault->notes()->setQuery(u"sourdough"_s);
    QCOMPARE(hits->rowCount(), 1);
    const QString location = hits->index(0).data(TrashModel::LocationRole).toString();

    // Within the notebook searched, never a tag's, and only while settings say so.
    m_vault->notes()->setNotebook(u"Ashfall"_s);
    QCOMPARE(hits->rowCount(), 0);
    m_vault->notes()->setNotebook(u"Recipes"_s);
    QCOMPARE(hits->rowCount(), 1);
    m_vault->notes()->setTag(u"food"_s);
    QCOMPARE(hits->rowCount(), 0);
    m_vault->notes()->setTag({});
    m_settings->setSearchTrash(false);
    QCOMPARE(hits->rowCount(), 0);
    m_settings->setSearchTrash(true);
    QCOMPARE(hits->rowCount(), 1);

    // Choosing one shows it in Trash.
    m_vault->showTrashed(location);
    QVERIFY(m_vault->showingTrash());
    QCOMPARE(m_vault->chosenTrashed(), location);
    // Gone from the trash, it is neither found nor chosen.
    QVERIFY(m_vault->deleteTrashed(location));
    QCOMPARE(hits->rowCount(), 0);
    QCOMPARE(m_vault->chosenTrashed(), QString());
}

void TestVaultController::undoesTrashingAndRestoring()
{
    QVERIFY(m_vault->openPath(m_root));
    const QString pancakes = m_root + u"/Recipes/Pancakes.md"_s;
    QVERIFY(m_vault->trashNote(u"Recipes/Pancakes.md"_s, false));
    // Undoing a trashing brings it back without asking; redoing it asks first.
    QVERIFY(m_vault->canUndo());
    QCOMPARE(m_vault->undoTrashes(), QString());
    QVERIFY(m_vault->undo());
    QVERIFY(QFileInfo::exists(pancakes));
    QCOMPARE(m_vault->redoTrashes(), u"Pancakes"_s);
    QVERIFY(m_vault->redo());
    QVERIFY(!QFileInfo::exists(pancakes));
    QCOMPARE(m_vault->trash()->rowCount(), 1);

    // Undoing a restore moves it to the trash again, so that asks.
    m_vault->setShowingTrash(true);
    const QString location = m_vault->trash()->index(0).data(TrashModel::LocationRole).toString();
    QCOMPARE(m_vault->restoreTrashed(location), u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->undoTrashes(), u"Pancakes"_s);
    QVERIFY(m_vault->undo());
    QVERIFY(!QFileInfo::exists(pancakes));
    QCOMPARE(m_vault->redoTrashes(), QString());
    QVERIFY(m_vault->redo());
    QVERIFY(QFileInfo::exists(pancakes));

    // What has gone from the trash since cannot come back, and is forgotten.
    QVERIFY(m_vault->trashNote(u"Recipes/Pancakes.md"_s, false));
    QVERIFY(m_vault->emptyTrash());
    QVERIFY(!m_vault->undo());
    QVERIFY(!QFileInfo::exists(pancakes));
    QVERIFY(!m_vault->problem().isEmpty());
    // Nor is a note trashed again once it has moved since it came back.
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    QVERIFY(m_vault->undo());
    QVERIFY(QFile::rename(m_root + u"/Recipes/Sourdough.md"_s, m_root + u"/Recipes/Rye.md"_s));
    QVERIFY(!m_vault->redo());
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Rye.md"_s));
    QVERIFY(!m_vault->canRedo());

    // A notebook comes back with everything in it, and going again asks first. Files in a
    // note's attachments are no notes of their own, there or back.
    QVERIFY(QDir().mkpath(m_root + u"/Ashfall/Characters/Soren.assets"_s));
    QFile inside(m_root + u"/Ashfall/Characters/Soren.assets/data.json"_s);
    QVERIFY(inside.open(QIODevice::WriteOnly));
    inside.write("[]\n");
    inside.close();
    const int before = m_vault->noteCount();
    QVERIFY(m_vault->trashNotebook(u"Ashfall/Characters"_s));
    QVERIFY(!QFileInfo::exists(m_root + u"/Ashfall/Characters"_s));
    QCOMPARE(m_vault->undoTrashes(), QString());
    QVERIFY(m_vault->undo());
    QVERIFY(QFileInfo::exists(m_root + u"/Ashfall/Characters/Mara Vey.md"_s));
    QCOMPARE(m_vault->noteCount(), before);
    QCOMPARE(m_vault->redoTrashes(), u"Characters"_s);
    QVERIFY(m_vault->redo());
    QVERIFY(!QFileInfo::exists(m_root + u"/Ashfall/Characters"_s));
    // Its name taken since, it comes back beside the one there.
    QVERIFY(QDir().mkpath(m_root + u"/Ashfall/Characters"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(QFileInfo::exists(m_root + u"/Ashfall/Characters 2/Mara Vey.md"_s));
    QCOMPARE(m_vault->noteCount(), before);

    // One gone from the trash since cannot come back; one moved since is not trashed again.
    QVERIFY(m_vault->trashNotebook(u"Ashfall/Characters 2"_s));
    QVERIFY(m_vault->emptyTrash());
    QVERIFY(!m_vault->undo());
    QVERIFY(!QFileInfo::exists(m_root + u"/Ashfall/Characters 2"_s));
    QVERIFY(!m_vault->problem().isEmpty());
    QVERIFY(m_vault->trashNotebook(u"Ashfall/Places"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(QDir().rename(m_root + u"/Ashfall/Places"_s, m_root + u"/Ashfall/Harbor"_s));
    QVERIFY(!m_vault->redo());
    QVERIFY(QFileInfo::exists(m_root + u"/Ashfall/Harbor"_s));
    QVERIFY(!m_vault->canRedo());
}

void TestVaultController::followsLinksAndMakesMissingNotes()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    QVERIFY(m_vault->follow(u"Characters/Mara%20Vey.md"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Mara Vey.md"_s);
    QVERIFY(m_vault->follow(u"Soren.md"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Soren.md"_s);

    // A link to a note not written yet makes it where the link says.
    QVERIFY(m_vault->follow(u"Harbor%20Master.md#debts"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Harbor Master.md"_s);
    QCOMPARE(m_vault->noteCount(), 16);
    QVERIFY(m_vault->follow(u"/Ideas/Someday.md"_s));
    QCOMPARE(m_vault->current(), u"Ideas/Someday.md"_s);
    QCOMPARE(m_vault->noteCount(), 17);
    // Nothing is made for a link to what is not a note, or out of the vault, or a wikilink.
    QVERIFY(!m_vault->follow(u"Nowhere.png"_s));
    QVERIFY(!m_vault->follow(u"../../Outside.md"_s));
    QVERIFY(!m_vault->follow(u"[[Nowhere]]"_s));
    // Nor for a name the note's file could not have, which the link would never find.
    QVERIFY(!m_vault->follow(u"Shout.MD"_s));
    QVERIFY(!m_vault->follow(u"What%3F.md"_s));
    QCOMPARE(m_vault->noteCount(), 17);
    // A name with a hash is made, and found again by the same link.
    QVERIFY(m_vault->follow(u"Chapter%20%231.md"_s));
    QCOMPARE(m_vault->current(), u"Ideas/Chapter #1.md"_s);
    QCOMPARE(m_vault->noteCount(), 18);
    QVERIFY(m_vault->follow(u"Chapter%20%231.md"_s));
    QCOMPARE(m_vault->noteCount(), 18);
}

void TestVaultController::opensAndRenamesDataFiles()
{
    QVERIFY(QDir().mkpath(m_root + u"/Ashfall/data"_s));
    QFile file(m_root + u"/Ashfall/data/cast.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[{\"name\": \"Mara\"}]\n");
    file.close();
    QVERIFY(m_vault->openPath(m_root));
    QCOMPARE(m_vault->noteCount(), 16);

    // A link to it opens it in Jot, as a data file.
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    QCOMPARE(m_vault->currentKind(), u"markdown"_s);
    QVERIFY(m_vault->follow(u"data/cast.json"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/data/cast.json"_s);
    QCOMPARE(m_vault->currentKind(), u"json"_s);
    QCOMPARE(m_vault->currentTitle(), u"cast.json"_s);

    // Edited and saved as it is, with no front matter added.
    m_vault->edit(u"[{\"name\": \"Mara Vey\"}]\n"_s);
    m_vault->saveNow();
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("[{\"name\": \"Mara Vey\"}]\n"));
    file.close();

    m_vault->notes()->setNotebook(u"Ashfall/data"_s);
    QCOMPARE(column(*m_vault->notes(), "title"), QStringList{u"cast.json"_s});
    // A new name keeps the extension, typed or not.
    QVERIFY(m_vault->renameCurrent(u"people"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/data/people.json"_s);
    QVERIFY(m_vault->renameCurrent(u"crew.json"_s));
    QCOMPARE(m_vault->current(), u"Ashfall/data/crew.json"_s);
    QVERIFY(QFile::exists(m_root + u"/Ashfall/data/crew.json"_s));
    // The list shows the new name at once.
    QCOMPARE(column(*m_vault->notes(), "title"), QStringList{u"crew.json"_s});

    // Moved to another notebook it stays JSON, byte for byte, and a link to it follows.
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    m_vault->edit(m_vault->currentText() + u"\nSee [the crew](data/crew.json).\n"_s);
    m_vault->saveNow();
    m_vault->setCurrent(u"Ashfall/data/crew.json"_s);
    const QByteArray bytes = "[{\"name\": \"Mara Vey\", \"note\": \"[x](y.md)\"}]\n";
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(bytes);
    file.close();
    m_vault->edit(QString::fromUtf8(bytes));
    m_vault->saveNow();
    QVERIFY(m_vault->moveNoteTo(u"Ashfall/data/crew.json"_s, u"Inbox"_s));
    QCOMPARE(m_vault->current(), u"Inbox/crew.json"_s);
    QFile moved(m_root + u"/Inbox/crew.json"_s);
    QVERIFY(moved.open(QIODevice::ReadOnly));
    QCOMPARE(moved.readAll(), bytes);
    QString error;
    QVERIFY(notefile::read(m_root + u"/Ashfall/Pitch.md"_s, &error)
                ->contains(u"(../Inbox/crew.json)"_s));
    // A link to it opens it in Jot rather than as an attachment.
    QVERIFY(m_vault->attachmentPath(u"../Inbox/crew.json"_s).isEmpty());
}

void TestVaultController::keepsLineEndingsAndTheByteOrderMark()
{
    QFile file(m_root + u"/Windows.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("\xef\xbb\xbfone\r\ntwo\r\n");
    file.close();
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Windows.md"_s);
    // As the editor hands text back: \n lines and no byte order mark.
    m_vault->edit(u"one\ntwo, three\n"_s);
    m_vault->saveNow();
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("\xef\xbb\xbfone\r\ntwo, three\r\n"));
    file.close();

    // Mixed, each line keeps its own, and a new one takes what most have.
    QFile mixed(m_root + u"/Mixed.md"_s);
    QVERIFY(mixed.open(QIODevice::WriteOnly));
    mixed.write("one\ntwo\r\nthree\n");
    mixed.close();
    m_vault->setCurrent(u"Mixed.md"_s);
    m_vault->edit(u"one\ntwo\nthree\nfour\n"_s);
    m_vault->saveNow();
    QVERIFY(mixed.open(QIODevice::ReadOnly));
    QCOMPARE(mixed.readAll(), QByteArray("one\ntwo\r\nthree\nfour\n"));
}

void TestVaultController::aRenameThatFailsHalfwayShowsWhereTheNoteIs()
{
    QVERIFY(m_vault->openPath(m_root));
    // The note moves, but its attachments cannot: a folder of that name is in the way.
    QVERIFY(QDir().mkpath(m_root + u"/Recipes/Pancakes.assets"_s));
    QFile photo(m_root + u"/Recipes/Pancakes.assets/photo.png"_s);
    QVERIFY(photo.open(QIODevice::WriteOnly));
    photo.close();
    QVERIFY(QDir().mkpath(m_root + u"/Recipes/Crepes.assets/in-the-way"_s));
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    m_vault->edit(m_vault->currentText() + u"more butter\n"_s);

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*could not rename.*"_s));
    QVERIFY(!m_vault->renameCurrent(u"Crepes"_s));
    QVERIFY(!m_vault->problem().isEmpty());
    QCOMPARE(m_vault->current(), u"Recipes/Crepes.md"_s);
    QVERIFY(m_vault->currentText().contains(u"more butter"_s));
    m_vault->edit(m_vault->currentText() + u"and syrup\n"_s);
    m_vault->saveNow();
    // Nothing writes the old path back into being.
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));
    QVERIFY(readFile(m_root + u"/Recipes/Crepes.md"_s).contains(u"and syrup"_s));
}

void TestVaultController::aFailedSaveIsShownAndRetried()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    const QString folder = m_root + u"/Inbox"_s;
    // The folder taken away, as a drive that drops out: no user, root included, can save.
    QVERIFY(QDir().rename(folder, m_root + u"/.away"_s));
    m_vault->edit(m_vault->currentText() + u"- [ ] eggs\n"_s);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*could not save.*"_s));
    m_vault->saveNow();
    QVERIFY(m_vault->unsaved());
    QVERIFY(m_vault->problem().startsWith(u"Not saved"_s));

    QVERIFY(QDir().rename(m_root + u"/.away"_s, folder));
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 8000);
    QVERIFY(m_vault->problem().isEmpty());
    QVERIFY(readFile(folder + u"/Groceries.md"_s).contains(u"eggs"_s));
}

void TestVaultController::attachesDroppedFilesAndPastedImages()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QImage picture(20, 10, QImage::Format_RGB32);
    picture.fill(Qt::red);
    QVERIFY(picture.save(m_dir->filePath(u"map of the river.png"_s)));
    QFile notes(m_dir->filePath(u"notes.txt"_s));
    QVERIFY(notes.open(QIODevice::WriteOnly));
    notes.write("plain\n");
    notes.close();

    const QString dropped =
        m_vault->attachFiles({QUrl::fromLocalFile(m_dir->filePath(u"map of the river.png"_s)),
                              QUrl::fromLocalFile(notes.fileName())});
    QCOMPARE(dropped, u"![](Mara%20Vey.assets/map%20of%20the%20river.png)\n"
                      u"[notes.txt](Mara%20Vey.assets/notes.txt)"_s);
    QVERIFY(QFileInfo::exists(m_root + u"/Ashfall/Characters/Mara Vey.assets/notes.txt"_s));
    QCOMPARE(m_vault->attachmentPath(u"Mara%20Vey.assets/map%20of%20the%20river.png"_s),
             m_root + u"/Ashfall/Characters/Mara Vey.assets/map of the river.png"_s);
    QCOMPARE(m_vault->attachmentPath(
                 u"/Ashfall/Characters/Mara%20Vey.assets/map%20of%20the%20river.png"_s),
             m_root + u"/Ashfall/Characters/Mara Vey.assets/map of the river.png"_s);
    QCOMPARE(m_vault->attachmentPath(u"https://example.org/x.png"_s), QString());

    // A file that cannot be read, or is not on this computer, is said so, not skipped.
    QCOMPARE(m_vault->attachFiles({QUrl::fromLocalFile(m_dir->filePath(u"missing.png"_s)),
                                   QUrl(u"smb://server/share/x.png"_s)}),
             QString());
    QVERIFY(m_vault->problem().contains(u"missing.png cannot be read"_s));
    QVERIFY(m_vault->problem().contains(u"not a file on this computer"_s));

    // Dropped mid-line, a block gets lines of its own.
    const QVariantMap place = m_vault->placeBlock(u"one two\nthree"_s, 3, u"![](x.png)"_s);
    QCOMPARE(place.value(u"text"_s).toString(), u"\n![](x.png)\n"_s);
    QCOMPARE(place.value(u"cursor"_s).toInt(), 3 + 12);
    QCOMPARE(m_vault->placeBlock(u"one\n"_s, 4, u"![](x.png)"_s).value(u"text"_s).toString(),
             u"![](x.png)\n"_s);
    QCOMPARE(m_vault->placeBlock(u"one\ntwo"_s, 3, u"![](x.png)"_s).value(u"text"_s).toString(),
             u"\n![](x.png)"_s);

    QGuiApplication::clipboard()->setImage(picture);
    const QString pasted = m_vault->pasteImage();
    QVERIFY2(pasted.startsWith(u"![](Mara%20Vey.assets/Pasted%20"_s), qPrintable(pasted));
    QGuiApplication::clipboard()->setText(u"just words"_s);
    QCOMPARE(m_vault->pasteImage(), QString());
}

void TestVaultController::listsBacklinksAndMentions()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    BacklinksModel &links = *m_vault->backlinks();
    QCOMPARE(links.linked(), 4);
    QCOMPARE(column(links, "path").mid(0, 4),
             (QStringList{u"Ashfall/Crossings.md"_s, u"Ashfall/Pitch.md"_s,
                          u"Ashfall/Places/The Ferry.md"_s, u"Welcome.md"_s}));
    // Read as text, not Markdown.
    QCOMPARE(column(links, "excerpt").first(), u"Match the ledger to Mara Vey's voice"_s);
    // Soren's note names her by her alias, without a link, as do the route and the cast list.
    QCOMPARE(links.unlinked(), 3);
    QCOMPARE(column(links, "path").mid(4),
             (QStringList{u"Ashfall/Records/cast.json"_s, u"Ashfall/Characters/Soren.md"_s,
                          u"Ashfall/Route.md"_s}));

    // Another note starting to link here shows up once the watcher says so.
    QFile soren(m_root + u"/Ashfall/Characters/Soren.md"_s);
    QVERIFY(soren.open(QIODevice::Append));
    soren.write("\nAsks [Mara Vey](Mara%20Vey.md) for the ledger.\n");
    soren.close();
    QTRY_COMPARE_WITH_TIMEOUT(links.linked(), 5, 3000);
    QCOMPARE(links.unlinked(), 2);

    m_vault->setCurrent(u"Recipes/Sourdough.md"_s);
    QCOMPARE(links.rowCount(), 0);
}

void TestVaultController::listsOpenToDosThatLinkHere()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    BacklinksModel &links = *m_vault->backlinks();
    QCOMPARE(links.toDos(), 0);
    const int linked = links.linked();
    QFile soren(m_root + u"/Ashfall/Characters/Soren.md"_s);
    QVERIFY(soren.open(QIODevice::Append));
    soren.write("\n- [ ] Ask [Mara Vey](Mara%20Vey.md) about the fare\n");
    soren.close();
    // An open to-do that links here is listed first, apart from the other links.
    QTRY_COMPARE_WITH_TIMEOUT(links.toDos(), 1, 3000);
    QCOMPARE(links.linked(), linked);
    QCOMPARE(column(links, "path").first(), u"Ashfall/Characters/Soren.md"_s);
    QCOMPARE(column(links, "task").first(), u"Ask [Mara Vey](Mara%20Vey.md) about the fare"_s);
    // Ticked from here, it is done there and listed as a link like any other.
    const int line = links.data(links.index(0), BacklinksModel::LineRole).toInt();
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, line, true,
                                 column(links, "task").first()));
    QTRY_COMPARE_WITH_TIMEOUT(links.toDos(), 0, 3000);
    QCOMPARE(links.linked(), linked + 1);
}

void TestVaultController::stepsThroughDailyNotes()
{
    QVERIFY(QDir().mkpath(m_root + u"/Daily"_s));
    for (const char *day : {"2026-11-24", "2026-11-27", "2026-11-30"}) {
        QFile note(m_root + u"/Daily/"_s + QLatin1String(day) + u".md"_s);
        QVERIFY(note.open(QIODevice::WriteOnly));
        note.write("A day.\n");
    }
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setToday(QDate(2026, 11, 30));
    QVERIFY(m_vault->isDailyNote(u"Daily/2026-11-27.md"_s));
    QVERIFY(!m_vault->isDailyNote(u"Daily/Plans.md"_s));
    QVERIFY(!m_vault->isDailyNote(u"Notes/2026-11-27.md"_s));

    // Before and after, past the days with no note.
    m_vault->setCurrent(u"Daily/2026-11-27.md"_s);
    QVERIFY(m_vault->openNextDailyNote(-1));
    QCOMPARE(m_vault->current(), u"Daily/2026-11-24.md"_s);
    QVERIFY(!m_vault->openNextDailyNote(-1));
    QVERIFY(m_vault->openNextDailyNote(1));
    QVERIFY(m_vault->openNextDailyNote(1));
    QCOMPARE(m_vault->current(), u"Daily/2026-11-30.md"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(!m_vault->openNextDailyNote(1));

    // Days to link to, by name or as quick add reads them.
    const auto days = [this](const QString &typed) {
        QStringList found;
        for (const QVariant &each : m_vault->daySuggestions(typed))
            found.append(each.toMap().value(u"path"_s).toString());
        return found;
    };
    QCOMPARE(days({}), (QStringList{u"Daily/2026-11-30.md"_s, u"Daily/2026-12-01.md"_s}));
    QCOMPARE(days(u"tom"_s), QStringList{u"Daily/2026-12-01.md"_s});
    QCOMPARE(days(u"next friday"_s), QStringList{u"Daily/2026-12-04.md"_s});
    QVERIFY(days(u"Pancakes"_s).isEmpty());

    // Following a link to a day not made yet makes it from the daily template.
    QVERIFY(QDir().mkpath(m_root + u"/Templates"_s));
    QFile daily(m_root + u"/Templates/Daily.md"_s);
    QVERIFY(daily.open(QIODevice::WriteOnly));
    daily.write("## Plans\n");
    daily.close();
    QVERIFY(m_vault->follow(u"Daily/2026-12-04.md"_s));
    QCOMPARE(m_vault->current(), u"Daily/2026-12-04.md"_s);
    QFile made(m_root + u"/Daily/2026-12-04.md"_s);
    QVERIFY(made.open(QIODevice::ReadOnly));
    QVERIFY(made.readAll().contains("## Plans"));
}

void TestVaultController::findsANoteByPathOrTitle()
{
    QVERIFY(m_vault->openPath(m_root));
    // As a jot://open link names it: a path from the top, a title, or an alias.
    QCOMPARE(m_vault->notePathFor(u"Recipes/Pancakes.md"_s), u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->notePathFor(u"Recipes/Pancakes"_s), u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->notePathFor(u"pancakes"_s), u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->notePathFor(u"Mara Vey"_s), u"Ashfall/Characters/Mara Vey.md"_s);
    QCOMPARE(m_vault->notePathFor(u"Nothing called this"_s), QString());

    // A link opens only a folder that is a vault already, and makes none of another.
    QTemporaryDir plain;
    QVERIFY(!m_vault->openLinkedVault(plain.path()));
    QVERIFY(!QFileInfo::exists(plain.filePath(u".jot"_s)));
    QCOMPARE(m_vault->root(), m_root);
    QVERIFY(!m_vault->problem().isEmpty());
}

void TestVaultController::changesSeveralAtOnceAsOneStep()
{
    QVERIFY(m_vault->openPath(m_root));
    const auto exists = [this](const QString &path) {
        return QFileInfo::exists(m_root + u'/' + path);
    };
    // Moved together, and back together with one undo, then again with one redo.
    QCOMPARE(m_vault->moveAll({u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s}, u"Inbox"_s),
             2);
    QVERIFY(exists(u"Inbox/Pancakes.md"_s) && exists(u"Inbox/Sourdough.md"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(exists(u"Recipes/Pancakes.md"_s) && exists(u"Recipes/Sourdough.md"_s));
    QVERIFY(m_vault->redo());
    QVERIFY(exists(u"Inbox/Pancakes.md"_s) && exists(u"Inbox/Sourdough.md"_s));
    QVERIFY(m_vault->undo());

    // One moved again since is left where it is; the rest still come back, and go again.
    QCOMPARE(m_vault->moveAll({u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s}, u"Inbox"_s),
             2);
    QVERIFY(QFile::rename(m_root + u"/Inbox/Pancakes.md"_s, m_root + u"/Pancakes.md"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(exists(u"Recipes/Sourdough.md"_s) && exists(u"Pancakes.md"_s));
    QVERIFY(!m_vault->problem().isEmpty());
    QVERIFY(m_vault->redo());
    QVERIFY(exists(u"Inbox/Sourdough.md"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(QFile::rename(m_root + u"/Pancakes.md"_s, m_root + u"/Recipes/Pancakes.md"_s));

    // One that cannot go back stays to undo, after the rest went back. Root writes anywhere.
    if (geteuid() != 0) {
        QCOMPARE(m_vault->moveAll({u"Recipes/Pancakes.md"_s, u"Welcome.md"_s}, u"Inbox"_s), 2);
        const QString recipes = m_root + u"/Recipes"_s;
        QVERIFY(QFile::setPermissions(recipes, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        QVERIFY(!m_vault->undo());
        QVERIFY(exists(u"Welcome.md"_s) && exists(u"Inbox/Pancakes.md"_s));
        QVERIFY(QFile::setPermissions(recipes, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                                   QFileDevice::ExeOwner));
        QVERIFY(m_vault->undo());
        QVERIFY(exists(u"Recipes/Pancakes.md"_s));
        QVERIFY(m_vault->redo());
        QVERIFY(exists(u"Inbox/Pancakes.md"_s) && exists(u"Welcome.md"_s));
        QVERIFY(m_vault->undo());
        QVERIFY(exists(u"Recipes/Pancakes.md"_s));
    }

    // A notebook and a note in it: the notebook goes, the note with it.
    QCOMPARE(m_vault->moveAll({u"Recipes"_s, u"Recipes/Pancakes.md"_s}, u"Inbox"_s), 1);
    QVERIFY(exists(u"Inbox/Recipes/Pancakes.md"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(exists(u"Recipes/Pancakes.md"_s));

    // Tagged together, and untagged with one undo.
    QCOMPARE(m_vault->tagAll({u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s, u"Recipes"_s},
                             u"#breakfast"_s, true),
             2);
    QString error;
    QVERIFY(notefile::read(m_root + u"/Recipes/Sourdough.md"_s, &error)->contains(u"breakfast"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(!notefile::read(m_root + u"/Recipes/Sourdough.md"_s, &error)->contains(u"breakfast"_s));
    // A note whose front matter says `tag:` keeps that key, with the new tag beside the old.
    QVERIFY(notefile::write(m_root + u"/Recipes/Tagged.md"_s,
                            u"---\ntag: [baking]\n---\nBread.\n"_s, &error));
    QCOMPARE(m_vault->tagAll({u"Recipes/Tagged.md"_s}, u"#breakfast"_s, true), 1);
    QString tagged = *notefile::read(m_root + u"/Recipes/Tagged.md"_s, &error);
    QVERIFY2(tagged.contains(u"baking"_s) && tagged.contains(u"breakfast"_s) &&
                 !tagged.contains(u"tags:"_s),
             qPrintable(tagged));
    QCOMPARE(m_vault->tagAll({u"Recipes/Tagged.md"_s}, u"baking"_s, false), 1);
    QVERIFY(!notefile::read(m_root + u"/Recipes/Tagged.md"_s, &error)->contains(u"baking"_s));
    // A tag written with its `#`, quoted, is the same tag.
    QVERIFY(notefile::write(m_root + u"/Recipes/Tagged.md"_s,
                            u"---\ntags: [\"#rope\"]\n---\nKnots.\n"_s, &error));
    QCOMPARE(m_vault->tagAll({u"Recipes/Tagged.md"_s}, u"rope"_s, true), 0);
    // Only front matter tags of the chosen notes can be taken away, so only they are offered.
    QCOMPARE(m_vault->removableTags({u"Recipes/Tagged.md"_s, u"Welcome.md"_s}),
             QStringList{u"rope"_s});
    QVERIFY(m_vault->removableTags({u"Welcome.md"_s}).isEmpty());
    QCOMPARE(m_vault->tagAll({u"Recipes/Tagged.md"_s}, u"#rope"_s, false), 1);
    QVERIFY(!notefile::read(m_root + u"/Recipes/Tagged.md"_s, &error)->contains(u"rope"_s));

    // Trashed together, and back with one undo.
    QCOMPARE(m_vault->trashAll({u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s}), 2);
    QVERIFY(!exists(u"Recipes/Pancakes.md"_s) && !exists(u"Recipes/Sourdough.md"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(exists(u"Recipes/Pancakes.md"_s) && exists(u"Recipes/Sourdough.md"_s));
    // Redone, they go to the trash again, which is asked first, as for one.
    QVERIFY(!m_vault->redoTrashes().isEmpty());
    QVERIFY(m_vault->undoTrashes().isEmpty());

    // Favorites and hiding, likewise.
    QCOMPARE(m_vault->setFavoriteAll({u"Recipes/Pancakes.md"_s, u"Welcome.md"_s}, true), 2);
    QVERIFY(m_vault->undo());
    QVERIFY(!m_vault->favorites().contains(u"Welcome.md"_s));
    QCOMPARE(m_vault->setHiddenAll({u"Recipes"_s, u"Welcome.md"_s}, true), 2);
    QVERIFY(m_vault->undo());
    QVERIFY(!m_vault->hiddenPaths().contains(u"Recipes"_s));
}

void TestVaultController::suggestsFrontMatterKeysAndValues()
{
    QFile mood(m_root + u"/Mood.md"_s);
    QVERIFY(mood.open(QIODevice::WriteOnly));
    mood.write("---\nmood: calm\n---\nQuiet.\n");
    mood.close();
    QVERIFY(m_vault->openPath(m_root));
    const auto texts = [this](const QString &kind, const QString &key, const QString &typed) {
        QStringList found;
        for (const QVariant &item : m_vault->frontMatterSuggestions(kind, key, typed))
            found.append(item.toMap().value(u"text"_s).toString());
        return found;
    };
    // Jot's own keys first, then those other notes use.
    QCOMPARE(texts(u"key"_s, {}, {}).first(), u"title"_s);
    QCOMPARE(texts(u"key"_s, {}, u"mo"_s), QStringList{u"mood"_s});
    // A key already typed whole is not offered again.
    QVERIFY(!texts(u"key"_s, {}, u"tags"_s).contains(u"tags"_s));
    // The vault's types by their names, though notes write them in another case.
    QVERIFY(texts(u"value"_s, u"type"_s, {}).contains(u"Location"_s));
    QVERIFY(!texts(u"value"_s, u"type"_s, {}).contains(u"location"_s));
    QCOMPARE(texts(u"value"_s, u"tags"_s, u"foo"_s), QStringList{u"food"_s});
    QCOMPARE(texts(u"value"_s, u"created"_s, {}).first(),
             QDate::currentDate().toString(Qt::ISODate));
    QVERIFY(texts(u"value"_s, u"title"_s, {}).isEmpty());
}

void TestVaultController::previewsWhatALinkLeadsTo()
{
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    const QVariantMap mara = m_vault->preview(u"Mara"_s);
    QCOMPARE(mara.value(u"path"_s).toString(), u"Ashfall/Characters/Mara Vey.md"_s);
    QCOMPARE(mara.value(u"title"_s).toString(), u"Mara Vey"_s);
    QVERIFY(mara.value(u"text"_s).toString().startsWith(u"Mara runs the last ferry"_s));
    QVERIFY(m_vault->preview(u"Nobody"_s).isEmpty());
    QVERIFY(m_vault->preview(u"The%20Ferry.assets/ferry.png"_s).isEmpty());
}

void TestVaultController::listsAndTicksWhatIsLeftToDo()
{
    QVERIFY(m_vault->openPath(m_root));
    TaskModel &tasks = *m_vault->tasks();
    // Those due before today stay in Today; the rest have no day.
    QCOMPARE(tasks.view(), u"today"_s);
    QCOMPARE(column(tasks, "title"),
             (QStringList{u"Groceries"_s, u"Fares for act two"_s, u"Feed the starter"_s}));
    QCOMPARE(column(tasks, "group"), (QStringList{u"Overdue"_s, u"Overdue"_s, u"Overdue"_s}));
    QCOMPARE(tasks.todayCount(), 3);
    tasks.setView(u"all"_s);
    QCOMPARE(m_settings->tasksView(), u"all"_s);
    // The ones with a day first, then the open boxes, note by note.
    QCOMPARE(
        column(tasks, "title"),
        (QStringList{u"Groceries"_s, u"Fares for act two"_s, u"Feed the starter"_s,
                     u"decide what he wants by act two"_s, u"Ask playtesters about the stranger"_s,
                     u"watercolor paper"_s, u"oat milk"_s, u"Restock the maple syrup"_s}));
    QCOMPARE(column(tasks, "note"),
             (QStringList{u"Groceries"_s, u"Crossings"_s, u"Sourdough"_s, u"Soren"_s,
                          u"Crossings"_s, u"Groceries"_s, u"Groceries"_s, u"Pancakes"_s}));
    QCOMPARE(column(tasks, "priority"),
             (QStringList{u"3"_s, u"2"_s, u"0"_s, u"3"_s, u"4"_s, u"0"_s, u"0"_s, u"0"_s}));

    const QStringList lines = column(tasks, "line");
    // A box in a note that is not shown is ticked in its file.
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, lines.at(3).toInt(), true));
    QVERIFY(readFile(m_root + u"/Ashfall/Characters/Soren.md"_s)
                .contains(u"- [x] decide what he wants"_s));
    QCOMPARE(tasks.rowCount(), 7);
    // It had no day, so the count in the sidebar, of those due by today, stays.
    QCOMPARE(tasks.todayCount(), 3);

    // One in the note shown goes through the editor's text, unsaved edits and all.
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    // Unsaved: a line put in above the tasks, so the index's line numbers are one short.
    m_vault->setSaveDelay(60000);
    QString edited = m_vault->currentText();
    edited.insert(edited.indexOf(u"- [ ] watercolor"_s), u"Shop on Friday.\n"_s);
    m_vault->edit(edited + u"- [ ] eggs\n"_s);
    QVERIFY(m_vault->setTaskDone(u"Inbox/Groceries.md"_s, lines.at(5).toInt(), true,
                                 u"watercolor paper"_s));
    QVERIFY(m_vault->currentText().contains(u"- [x] watercolor paper"_s));
    QVERIFY(m_vault->currentText().contains(u"- [ ] eggs"_s));
    QVERIFY(!m_vault->unsaved());
    QVERIFY(!m_vault->setTaskDone(u"Inbox/Groceries.md"_s, 2, true)); // not a task

    QVERIFY(
        m_vault->setTaskDone(u"Inbox/Groceries.md"_s, 1, true, u"Groceries @due 2026-10-20 @p3"_s));
    QVERIFY(m_vault->currentText().startsWith(u"- [x] Groceries"_s));
    // Eggs, typed in above, came; watercolor paper and Groceries went.
    QCOMPARE(tasks.rowCount(), 6);
    // Groceries was overdue, so the count drops.
    QCOMPARE(tasks.todayCount(), 2);

    QSignalSpy reveal(m_vault.get(), &VaultController::revealPosition);
    m_vault->openAt(u"Ashfall/Characters/Soren.md"_s, 7);
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Soren.md"_s);
    QCOMPARE(m_vault->currentText().mid(reveal.first().first().toInt(), 9), u"- [x] dec"_s);
}

void TestVaultController::showsToDoWordsAsTheyRead()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Inbox/Move.md"_s,
                            u"- [ ] Move [website](https://website.com) to **AWS**\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    TaskModel *tasks = m_vault->tasks();
    tasks->setView(u"all"_s);
    int row = -1;
    for (int i = 0; i < tasks->rowCount(); ++i) {
        if (tasks->index(i).data(TaskModel::WordingRole).toString().startsWith(u"Move"_s))
            row = i;
    }
    QVERIFY(row >= 0);
    // Shown as it reads, copied as it is written.
    QCOMPARE(tasks->index(row).data(TaskModel::TitleRole).toString(), u"Move website to AWS"_s);
    QCOMPARE(tasks->index(row).data(TaskModel::WordsRole).toString(),
             u"Move [website](https://website.com) to **AWS**"_s);
}

void TestVaultController::showsToDoTagsApartFromTheirWords()
{
    QVERIFY(m_vault->openPath(m_root));
    TaskModel *tasks = m_vault->tasks();
    tasks->setView(u"all"_s);
    // Fares for act two #ashfall/act-two: the words without the tag, which comes on its own.
    int row = -1;
    for (int i = 0; i < tasks->rowCount(); ++i) {
        if (tasks->index(i).data(TaskModel::WordingRole).toString().startsWith(u"Fares"_s))
            row = i;
    }
    QVERIFY(row >= 0);
    QCOMPARE(tasks->index(row).data(TaskModel::TitleRole).toString(), u"Fares for act two"_s);
    QCOMPARE(tasks->index(row).data(TaskModel::TagsRole).toStringList(),
             QStringList{u"ashfall/act-two"_s});
    // As many chips as fit, keeping room for "+ N more" after them.
    QFont font;
    font.setPixelSize(12);
    const QStringList tags{u"calls"_s, u"cast/lead"_s, u"urgent"_s};
    QCOMPARE(TaskModel::tagsThatFit(tags, 10000, font, 4, 4), 3);
    QCOMPARE(TaskModel::tagsThatFit(tags, 0, font, 4, 4), 0);
    const int some = TaskModel::tagsThatFit(tags, 120, font, 4, 4);
    QVERIFY(some > 0 && some < 3);
    QCOMPARE(TaskModel::moreTags(2), u"+ 2 more"_s);
    QVERIFY(TaskModel::chipWidth(u"+ 2 more"_s, font, 4) > 8);
}

void TestVaultController::cleansUpUnlinkedAttachments()
{
    const QString assets = m_root + u"/Ashfall/Places/The Ferry.assets/"_s;
    QVERIFY(QDir().mkpath(assets));
    QVERIFY(QDir().mkpath(m_root + u"/Ashfall/Places/Pier.assets"_s));
    for (const QString &name : {assets + u"old-route.pdf"_s, assets + u"face.png"_s,
                                m_root + u"/Ashfall/Places/Pier.assets/chart.png"_s}) {
        QFile file(name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("data");
    }
    // Those a note's front matter names, bare or as a link, are linked too.
    QString error;
    QVERIFY(notefile::write(m_root + u"/Ashfall/Places/Pier.md"_s,
                            u"---\nportrait: The Ferry.assets/face.png\n"
                            u"charts:\n  - \"[[chart.png]]\"\n---\nThe pier.\n"_s,
                            &error));
    // A notebook that only has the name of an attachments folder holds notes, not attachments.
    QVERIFY(QDir().mkpath(m_root + u"/Scans.assets"_s));
    QVERIFY(notefile::write(m_root + u"/Scans.assets/Receipt.md"_s, u"A receipt.\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    m_vault->findUnlinkedAttachments();
    const QVariantList found = m_vault->unlinkedAttachments();
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.first().toMap().value(u"path"_s).toString(),
             u"Ashfall/Places/The Ferry.assets/old-route.pdf"_s);
    QCOMPARE(found.first().toMap().value(u"note"_s).toString(), u"Ashfall/Places/The Ferry.md"_s);
    // To the trash, and back with undo, as one step.
    QCOMPARE(m_vault->trashAttachments({u"Ashfall/Places/The Ferry.assets/old-route.pdf"_s}), 1);
    QVERIFY(!QFileInfo::exists(assets + u"old-route.pdf"_s));
    QVERIFY(m_vault->unlinkedAttachments().isEmpty());
    QVERIFY(m_vault->undo());
    QVERIFY(QFileInfo::exists(assets + u"old-route.pdf"_s));
    QCOMPARE(m_vault->unlinkedAttachments().size(), 1);
    QVERIFY(m_vault->redo());
    QVERIFY(!QFileInfo::exists(assets + u"old-route.pdf"_s));

    // Trash lists it under its note, to bring back once undo is gone.
    m_vault->setShowingTrash(true);
    TrashModel *trash = m_vault->trash();
    QCOMPARE(trash->rowCount(), 1);
    const QModelIndex row = trash->index(0);
    QVERIFY(row.data(TrashModel::AttachmentRole).toBool());
    QCOMPARE(row.data(TrashModel::TitleRole).toString(), u"old-route.pdf"_s);
    QCOMPARE(row.data(TrashModel::FolderRole).toString(), u"Ashfall/Places/The Ferry"_s);
    const QString location = row.data(TrashModel::LocationRole).toString();
    QCOMPARE(m_vault->trashedText(location), QString());
    QCOMPARE(m_vault->trashedAttachment(location).value(u"picture"_s).toString(), QString());
    // Its place taken since, it comes back beside it, and Trash stays open.
    QFile taken(assets + u"old-route.pdf"_s);
    QVERIFY(taken.open(QIODevice::WriteOnly));
    taken.close();
    QCOMPARE(m_vault->restoreTrashed(location),
             u"Ashfall/Places/The Ferry.assets/old-route 2.pdf"_s);
    QVERIFY(QFileInfo::exists(assets + u"old-route 2.pdf"_s));
    QVERIFY(m_vault->showingTrash());
    QCOMPARE(trash->rowCount(), 0);
    // One a note links to is never offered.
    QVERIFY(m_vault->trashAttachments({u"Ashfall/Places/The Ferry.md"_s}) == 0);
    // Nor one a note came to link since it was listed, though the list was not made again.
    m_vault->findUnlinkedAttachments();
    QVERIFY(m_vault->unlinkedAttachments().size() > 0);
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    m_vault->edit(m_vault->currentText() + u"\n[Route](The%20Ferry.assets/old-route.pdf)\n"_s);
    m_vault->saveNow();
    m_vault->setCurrent(u"Ashfall/Places/Pier.md"_s);
    QCOMPARE(m_vault->trashAttachments({u"Ashfall/Places/The Ferry.assets/old-route.pdf"_s}), 0);
    QVERIFY(QFileInfo::exists(assets + u"old-route.pdf"_s));
}

void TestVaultController::listsAndReopensDoneToDos()
{
    QVERIFY(m_vault->openPath(m_root));
    TaskModel *tasks = m_vault->tasks();
    tasks->setView(u"done"_s);
    const auto titles = [tasks] {
        QStringList found;
        for (int row = 0; row < tasks->rowCount(); ++row)
            found << tasks->index(row).data(TaskModel::TitleRole).toString();
        return found;
    };
    const QStringList before = titles();

    // Ticked or completed today, each is at the top, under Today, with its box ticked.
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, true));
    QVERIFY(m_vault->setTaskDone(u"Inbox/Groceries.md"_s, 1, true));
    QCOMPARE(titles().size(), before.size() + 2);
    QVERIFY(titles().mid(0, 2).contains(u"decide what he wants by act two"_s));
    QVERIFY(titles().mid(0, 2).contains(u"Groceries"_s));
    const QModelIndex first = tasks->index(0);
    QCOMPARE(first.data(TaskModel::GroupRole).toString(), u"Today"_s);
    QVERIFY(first.data(TaskModel::DoneRole).toBool());
    QVERIFY(first.data(TaskModel::DueRole).toString().isEmpty());

    // Opened again, they leave the list, and the note forgets when it was done.
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, false));
    QVERIFY(m_vault->setTaskDone(u"Inbox/Groceries.md"_s, 1, false));
    QCOMPARE(titles(), before);
    const QString groceries = readFile(m_root + u"/Inbox/Groceries.md"_s);
    QVERIFY(groceries.startsWith(u"- [ ] Groceries"_s));
    QVERIFY(!groceries.contains(u"@done"_s));
    QVERIFY(!readFile(m_root + u"/Ashfall/Characters/Soren.md"_s).contains(u"@done "_s));
    // Unticking is undone like a tick.
    QVERIFY(m_vault->undo());
    QVERIFY(readFile(m_root + u"/Inbox/Groceries.md"_s).startsWith(u"- [x] Groceries"_s));
}

void TestVaultController::syncsWithAFolder()
{
    QVERIFY(m_vault->openPath(m_root));
    SyncController *sync = m_vault->sync();
    QVERIFY(!sync->configured());
    QCOMPARE(sync->summary(), u"Not syncing"_s);

    // Not into the vault, nor a folder holding it.
    QVERIFY(!sync->syncWithFolder(QUrl::fromLocalFile(m_root + u"/Inbox"_s)));
    QVERIFY(!sync->syncWithFolder(QUrl::fromLocalFile(m_dir->path())));
    QVERIFY(!sync->problem().isEmpty());
    QVERIFY(!sync->configured());

    const QString nas = m_dir->filePath(u"nas"_s);
    QVERIFY(QDir().mkpath(nas));
    // Nor one another vault here syncs with, which would mix the two vaults.
    m_settings->setSyncRemote(m_dir->filePath(u"Work"_s), u"folder:"_s + nas);
    QVERIFY(!sync->syncWithFolder(QUrl::fromLocalFile(nas)));
    QVERIFY(sync->problem().contains(u"Another vault"_s));
    QVERIFY(!sync->configured());
    m_settings->setSyncRemote(m_dir->filePath(u"Work"_s), {});
    QSignalSpy finished(sync, &SyncController::finished);
    QVERIFY(sync->syncWithFolder(QUrl::fromLocalFile(nas)));
    QVERIFY(sync->configured());
    QCOMPARE(sync->remote(), nas);
    QCOMPARE(m_settings->syncRemote(m_root), u"folder:"_s + nas);
    // It syncs at once, sending the vault there.
    QVERIFY(finished.wait(10000));
    QVERIFY(sync->problem().isEmpty());
    QCOMPARE(sync->summary(), u"Synced just now"_s);
    QCOMPARE(readFile(nas + u"/Inbox/Groceries.md"_s), readFile(m_root + u"/Inbox/Groceries.md"_s));
    // The title bar's stamp says when, and its details what was sent.
    QVERIFY(sync->stamp().startsWith(u"Updated "_s));
    QCOMPARE(sync->label(), sync->stamp());
    QVERIFY2(sync->details().contains(u"Notes sent:"_s), qPrintable(sync->details()));
    QVERIFY(!sync->pending());
    // A change here waits for the next sync, which sends it.
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(m_vault->currentText() + u"More.\n"_s);
    m_vault->saveNow();
    QTRY_VERIFY(sync->pending());
    // The pill says how many, and its hover which.
    QCOMPARE(sync->waiting(), QStringList{u"Welcome.md"_s});
    QCOMPARE(sync->label(), u"1 change(s) to send"_s);
    QVERIFY(sync->details().contains(u"Waiting to be sent:\n    Welcome.md"_s));

    // A note written there comes here, and into the lists.
    QFile there(nas + u"/From the NAS.md"_s);
    QVERIFY(there.open(QIODevice::WriteOnly));
    there.write("written elsewhere\n");
    there.close();
    sync->syncNow();
    QVERIFY(finished.wait(10000));
    QCOMPARE(readFile(m_root + u"/From the NAS.md"_s), u"written elsewhere\n"_s);
    // A note the sync brought in is no change waiting to be sent.
    QTRY_VERIFY(m_vault->index()->note(u"From the NAS.md"_s));
    QVERIFY(!sync->pending());
    QVERIFY2(sync->details().contains(u"received: 1"_s), qPrintable(sync->details()));
    // One the sync brought, edited here after, waits to be sent.
    QTest::qWait(20);
    m_vault->setCurrent(u"From the NAS.md"_s);
    m_vault->edit(m_vault->currentText() + u"And here.\n"_s);
    m_vault->saveNow();
    QTRY_VERIFY(sync->pending());
    sync->syncNow();
    QVERIFY(finished.wait(10000));
    QTRY_VERIFY(!sync->pending());

    // A note moved here waits to be sent too, though its file did not change.
    QVERIFY(m_vault->moveNoteTo(u"Recipes/Pancakes.md"_s, u"Inbox"_s));
    QTRY_VERIFY(sync->pending());
    QCOMPARE(sync->waiting(),
             (QStringList{u"Inbox/Pancakes.md"_s, u"Recipes/Pancakes.md (deleted)"_s}));
    // A sync that fails leaves it waiting.
    QVERIFY(QDir().rename(nas, nas + u" away"_s));
    sync->syncNow();
    QVERIFY(finished.wait(10000));
    QVERIFY(!sync->problem().isEmpty());
    QVERIFY(sync->pending());
    // Failed, the pill says so, and its hover what went wrong, when it last worked, and what
    // still waits.
    QCOMPARE(sync->label(), u"Sync failed"_s);
    QVERIFY(sync->details().startsWith(u"Sync failed: "_s));
    QVERIFY(sync->details().contains(u"Last worked"_s));
    QVERIFY(sync->details().contains(u"Inbox/Pancakes.md"_s));
    QVERIFY(QDir().rename(nas + u" away"_s, nas));
    QTRY_VERIFY(m_vault->index()->note(u"From the NAS.md"_s));

    // A bucket needs its address, region, name and key before it is even checked.
    sync->syncWithBucket(u"not a url"_s, u"us-east-1"_s, u"notes"_s, {}, u"id"_s, u"secret"_s);
    QVERIFY(!sync->checking());
    QVERIFY(!sync->problem().isEmpty());
    sync->syncWithBucket(u"https://s3.example.com"_s, {}, u"notes"_s, {}, u"id"_s, u"secret"_s);
    QVERIFY(!sync->checking());
    QCOMPARE(m_settings->syncRemote(m_root), u"folder:"_s + nas);

    // A connect that finishes after another vault opened is let go, attaching neither.
    const QString other = m_dir->filePath(u"Other"_s);
    QVERIFY(QDir().mkpath(other));
    sync->stop();
    sync->syncWithBucket(u"http://127.0.0.1:9"_s, u"us-east-1"_s, u"notes"_s, {}, u"id"_s,
                         u"secret"_s);
    QVERIFY(sync->checking());
    QVERIFY(m_vault->openPath(other));
    QTRY_VERIFY_WITH_TIMEOUT(!sync->checking(), 10000);
    // Not even its problem shows on the vault now open.
    QVERIFY(sync->problem().isEmpty());
    QVERIFY(m_settings->syncRemote(m_root).isEmpty());
    QVERIFY(m_settings->syncRemote(other).isEmpty());
    QVERIFY(!sync->configured());
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(sync->syncWithFolder(QUrl::fromLocalFile(nas)));
    QVERIFY(finished.wait(10000));

    // Opened again, as Jot starts, it says when it last synced rather than that it never has.
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(sync->stamp().startsWith(u"Updated "_s));
    QVERIFY2(!sync->details().contains(u"Not synced yet"_s), qPrintable(sync->details()));
    QVERIFY2(!sync->details().contains(u"Notes sent"_s), qPrintable(sync->details()));
    QTRY_VERIFY(!sync->syncing());

    // Syncing only when asked, what changed while Jot was closed waits from the start, and what
    // changes after joins it.
    QVERIFY(m_vault->setVaultSetting(u"syncEvery"_s, 0));
    QFile groceries(m_root + u"/Inbox/Groceries.md"_s);
    QVERIFY(groceries.open(QIODevice::Append));
    groceries.write("Eggs.\n");
    groceries.close();
    QVERIFY(QFile::remove(m_root + u"/From the NAS.md"_s));
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(!sync->syncing());
    QCOMPARE(sync->waiting(),
             (QStringList{u"From the NAS.md (deleted)"_s, u"Inbox/Groceries.md"_s}));
    QCOMPARE(sync->label(), u"2 change(s) to send"_s);
    QTest::qWait(20);
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->edit(m_vault->currentText() + u"Again.\n"_s);
    m_vault->saveNow();
    QTRY_COMPARE(sync->waiting().size(), 3);
    QVERIFY(sync->waiting().contains(u"Welcome.md"_s));
    QVERIFY(m_vault->setVaultSetting(u"syncEvery"_s, 5));

    // Stopped, it forgets where and what it knew, and leaves both as they are.
    const QString state = jot::syncStateDir(m_root, u"folder:"_s + nas);
    QVERIFY(QFileInfo::exists(state));
    sync->stop();
    QVERIFY(!sync->configured());
    QVERIFY(!QFileInfo::exists(state));
    QVERIFY(m_settings->syncRemote(m_root).isEmpty());
    QVERIFY(QFileInfo::exists(nas + u"/From the NAS.md"_s));
}

void TestVaultController::syncsWithAGitRepository()
{
    if (!SyncController::gitAvailable())
        QSKIP("git is not installed");
    QVERIFY(m_vault->openPath(m_root));
    const QString bare = m_dir->filePath(u"notes.git"_s);
    QCOMPARE(QProcess::execute(u"git"_s, {u"init"_s, u"-q"_s, u"--bare"_s, bare}), 0);
    SyncController *sync = m_vault->sync();
    QSignalSpy finished(sync, &SyncController::finished);
    // A repository that is not there is refused before anything is set.
    sync->connectGit(m_dir->filePath(u"missing.git"_s), {});
    QTRY_VERIFY_WITH_TIMEOUT(!sync->checking(), 30000);
    QVERIFY(!sync->problem().isEmpty());
    QVERIFY(!sync->configured());
    // Nor is an address with a password in it, which would be kept in plain text.
    sync->connectGit(u"https://mara:s3cret@example.org/notes.git"_s, {});
    QVERIFY(sync->problem().contains(u"password"_s));
    QVERIFY(!sync->configured());
    sync->connectGit(u"https://ghp_token@example.org/notes.git"_s, {});
    QVERIFY(sync->problem().contains(u"password"_s));
    QVERIFY(!sync->configured());
    sync->connectGit(bare, {});
    QVERIFY(finished.wait(30000));
    QVERIFY2(sync->problem().isEmpty(), qPrintable(sync->problem()));
    QCOMPARE(m_settings->syncRemote(m_root), u"git:"_s + bare + u"#main"_s);
    QCOMPARE(sync->remote(), bare);
    QProcess git;
    git.start(u"git"_s, {u"--git-dir="_s + bare, u"show"_s, u"main:Inbox/Groceries.md"_s});
    QVERIFY(git.waitForFinished());
    QCOMPARE(QString::fromUtf8(git.readAllStandardOutput()),
             readFile(m_root + u"/Inbox/Groceries.md"_s));
    QVERIFY(sync->git());

    // Its commit options are the vault's, and taken out when emptied.
    QVERIFY(m_vault->setVaultSetting(u"gitMessage"_s, u"notes: from {device}"_s));
    QVERIFY(m_vault->setVaultSetting(u"gitHooks"_s, true));
    QCOMPARE(m_vault->vaultSetting(u"gitMessage"_s), u"notes: from {device}"_s);
    QCOMPARE(m_vault->vaultSetting(u"gitHooks"_s), u"true"_s);
    QVERIFY(m_vault->setVaultSetting(u"gitPull"_s, u"merge"_s));
    QVERIFY(!GitSync::optionsOf(m_root).rebase);
    QVERIFY(!sync->manualCommits());
    QVERIFY(m_vault->setVaultSetting(u"gitCommit"_s, u"manual"_s));
    QVERIFY(m_vault->setVaultSetting(u"gitPush"_s, u"manual"_s));
    QVERIFY(sync->manualCommits());
    QVERIFY(sync->manualPushes());
    QFile groceries(m_root + u"/Inbox/Groceries.md"_s);
    QVERIFY(groceries.open(QIODevice::Append));
    groceries.write("- [ ] eggs\n");
    groceries.close();
    QVERIFY(sync->changes().contains(u"Inbox/Groceries.md"_s));
    QCOMPARE(sync->suggestedMessage({u"a.md"_s}), u"notes: from "_s + QSysInfo::machineHostName());
    sync->commit(u"notes: eggs"_s);
    QVERIFY(finished.wait(30000));
    QVERIFY2(sync->problem().isEmpty(), qPrintable(sync->problem()));
    QCOMPARE(sync->unpushed(), 1);
    QVERIFY(sync->summary().contains(u"not pushed"_s));
    sync->push();
    QVERIFY(finished.wait(30000));
    QCOMPARE(sync->unpushed(), 0);
    QProcess subject;
    subject.start(u"git"_s,
                  {u"--git-dir="_s + bare, u"log"_s, u"-1"_s, u"--format=%s"_s, u"main"_s});
    QVERIFY(subject.waitForFinished());
    QCOMPARE(subject.readAllStandardOutput().trimmed(), QByteArray("notes: eggs"));

    // How often it syncs is the vault's too: 5 minutes unless it says, 0 for only when asked.
    QCOMPARE(sync->syncEvery(), 5);
    QVERIFY(m_vault->setVaultSetting(u"syncEvery"_s, 15));
    QCOMPARE(sync->syncEvery(), 15);
    QVERIFY(readFile(m_root + u"/.jot/vault.yaml"_s).contains(u"syncEvery: 15\n"_s));
    QVERIFY(m_vault->setVaultSetting(u"syncEvery"_s, 99999999));
    QCOMPARE(sync->syncEvery(), 7 * 24 * 60);
    QVERIFY(m_vault->setVaultSetting(u"syncEvery"_s, 0));
    QCOMPARE(sync->syncEvery(), 0);
    QVERIFY(m_vault->setVaultSetting(u"syncEvery"_s, QVariant()));
    QCOMPARE(sync->syncEvery(), 5);
    // A file that did not sync is tried again shortly only where Jot syncs on its own.
    QVERIFY(SyncController::failedFiles(0, 5).isEmpty());
    QVERIFY(SyncController::failedFiles(2, 5).contains(u"shortly"_s));
    QVERIFY(SyncController::failedFiles(2, 0).contains(u"when you sync next"_s));
    QVERIFY(m_vault->setVaultSetting(u"gitMessage"_s, u"  "_s));
    QVERIFY(
        !readFile(m_root + u"/.jot/vault.yaml"_s)
             .contains(QRegularExpression(u"^gitMessage:"_s, QRegularExpression::MultilineOption)));
    sync->stop();
    QVERIFY(!sync->git());
}

void TestVaultController::resolvesAConflictCopy()
{
    QVERIFY(m_vault->openPath(m_root));
    QString error;
    QVERIFY(notefile::write(m_root + u"/Welcome.md"_s, u"one\ntwo\nthree\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/Welcome (conflict desk 2026-11-03 0930).md"_s,
                            u"one\nTWO\nthree\nfour\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/Welcome (conflict laptop 2026-11-02 1200).md"_s,
                            u"older\n"_s, &error));
    m_vault->setCurrent(u"Welcome.md"_s);
    const QVariantList copies = m_vault->currentConflicts();
    QCOMPARE(copies.size(), 2);
    const QVariantMap desk = copies.at(1).toMap();
    QCOMPARE(desk.value(u"from"_s).toString(), u"desk"_s);
    QVERIFY(desk.value(u"when"_s).toString().contains(u"November 3"_s));

    // Side by side: changed lines pair up, and a line one side lacks leaves a gap.
    const QVariantMap compared = m_vault->compareWith(desk.value(u"path"_s).toString());
    QCOMPARE(compared.value(u"differences"_s).toInt(), 2);
    const QVariantList rows = compared.value(u"rows"_s).toList();
    QCOMPARE(rows.size(), 4);
    QCOMPARE(rows.at(1).toMap().value(u"change"_s).toString(), u"changed"_s);
    QCOMPARE(rows.at(1).toMap().value(u"mine"_s).toString(), u"two"_s);
    QCOMPARE(rows.at(1).toMap().value(u"theirs"_s).toString(), u"TWO"_s);
    QCOMPARE(rows.at(3).toMap().value(u"change"_s).toString(), u"theirs"_s);
    // Only the note shown's own copies.
    QVERIFY(m_vault->compareWith(u"Inbox/Groceries.md"_s).isEmpty());

    // Using the other version replaces the note, keeps it in history, and trashes the copy.
    QVERIFY(m_vault->useOtherVersion(desk.value(u"path"_s).toString()));
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"one\nTWO\nthree\nfour\n"_s);
    QVERIFY(!QFileInfo::exists(m_root + u"/Welcome (conflict desk 2026-11-03 0930).md"_s));
    QVERIFY(m_vault->historyOf(u"Welcome.md"_s).size() >= 1);
    // One that Syncthing leaves while the note is open shows too.
    QSignalSpy conflicts(m_vault.get(), &VaultController::currentConflictsChanged);
    QVERIFY(notefile::write(m_root + u"/Welcome.sync-conflict-20261103-093012-ABCD123.md"_s,
                            u"from syncthing\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(!conflicts.isEmpty(), 5000);
    QCOMPARE(m_vault->currentConflicts().size(), 2);
    QVERIFY(m_vault->keepThisVersion(u"Welcome.sync-conflict-20261103-093012-ABCD123.md"_s));
    // Keeping this one only trashes the copy.
    QVERIFY(m_vault->keepThisVersion(copies.at(0).toMap().value(u"path"_s).toString()));
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"one\nTWO\nthree\nfour\n"_s);
    QVERIFY(m_vault->currentConflicts().isEmpty());

    // A vault from a newer Jot is only read: neither way touches it.
    const QString copy = u"Welcome (conflict desk 2026-11-04 0930).md"_s;
    QVERIFY(notefile::write(m_root + u'/' + copy, u"newer\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/.jot/vault.yaml"_s, u"format: 99\n"_s, &error));
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Welcome.md"_s);
    const int versions = int(m_vault->historyOf(u"Welcome.md"_s).size());
    QVERIFY(!m_vault->keepThisVersion(copy));
    QVERIFY(!m_vault->useOtherVersion(copy));
    QVERIFY(QFileInfo::exists(m_root + u'/' + copy));
    QCOMPARE(readFile(m_root + u"/Welcome.md"_s), u"one\nTWO\nthree\nfour\n"_s);
    QCOMPARE(m_vault->historyOf(u"Welcome.md"_s).size(), versions);
}

void TestVaultController::goesBackAndForwardThroughNotesOpened()
{
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(!m_vault->canGoBack());
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->setProperty("cursorPosition", 9);
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    QCOMPARE(m_vault->openingCursor(), 0);
    m_vault->setProperty("cursorPosition", 4);
    m_vault->openAt(u"Ashfall/Characters/Soren.md"_s, 7);
    QVERIFY(m_vault->canGoBack());
    QVERIFY(!m_vault->canGoForward());

    // Back to each, where the cursor was left in it.
    QVERIFY(m_vault->goBack());
    QCOMPARE(m_vault->current(), u"Inbox/Groceries.md"_s);
    QCOMPARE(m_vault->openingCursor(), 4);
    QVERIFY(m_vault->goBack());
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
    QCOMPARE(m_vault->openingCursor(), 9);
    QVERIFY(!m_vault->goBack());
    QVERIFY(m_vault->goForward());
    QCOMPARE(m_vault->current(), u"Inbox/Groceries.md"_s);

    // A note renamed since is followed; one trashed since is passed over.
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->moveNoteTo(u"Inbox/Groceries.md"_s, u"Recipes"_s));
    m_vault->setCurrent(u"Ashfall/Characters/Soren.md"_s);
    QVERIFY(m_vault->trashNote(u"Welcome.md"_s, true));
    QVERIFY(m_vault->goBack());
    QCOMPARE(m_vault->current(), u"Recipes/Groceries.md"_s);
    QVERIFY(m_vault->goForward());
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Soren.md"_s);

    // Opening the vault again starts with none.
    QVERIFY(m_vault->openPath(m_root));
    QVERIFY(!m_vault->canGoBack());
    QVERIFY(!m_vault->canGoForward());
}

void TestVaultController::undoesAndRedoesTicks()
{
    QVERIFY(m_vault->openPath(m_root));
    const QString soren = m_root + u"/Ashfall/Characters/Soren.md"_s;
    const QString untouched = readFile(soren);
    QVERIFY(!m_vault->canUndo());
    // Soren's open box is on line 7, in a note that is not shown.
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, true));
    QVERIFY(readFile(soren).contains(u"- [x] decide what he wants"_s));
    QVERIFY(m_vault->canUndo());

    QVERIFY(m_vault->undo());
    QCOMPARE(readFile(soren), untouched);
    QVERIFY(!m_vault->canUndo());
    QVERIFY(m_vault->canRedo());
    QVERIFY(m_vault->redo());
    QVERIFY(readFile(soren).contains(u"- [x] decide what he wants"_s));

    // Another note's tick comes back too.
    const QString groceries = m_root + u"/Inbox/Groceries.md"_s;
    QVERIFY(m_vault->setTaskDone(u"Inbox/Groceries.md"_s, 1, true));
    QVERIFY(readFile(groceries).startsWith(u"- [x] Groceries"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(readFile(groceries).startsWith(u"- [ ] Groceries"_s));
    QVERIFY(!readFile(groceries).contains(u"@done"_s));

    // Changed since, the note is left alone and the step forgotten.
    QVERIFY(m_vault->undo());
    QVERIFY(m_vault->redo());
    QFile file(soren);
    QVERIFY(file.open(QIODevice::Append));
    file.write("\nMore about him.\n");
    file.close();
    const QString changed = readFile(soren);
    QVERIFY(!m_vault->undo());
    QCOMPARE(readFile(soren), changed);
    QVERIFY(!m_vault->problem().isEmpty());
    QVERIFY(!m_vault->canUndo());

    // A note renamed since has its step dropped, and the one before it still undoes.
    QVERIFY(m_vault->setTaskDone(u"Inbox/Groceries.md"_s, 1, true));
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, false));
    QVERIFY(QFile::rename(soren, m_root + u"/Ashfall/Characters/Soren Vale.md"_s));
    QVERIFY(!m_vault->undo());
    QVERIFY(m_vault->undo());
    QVERIFY(readFile(groceries).startsWith(u"- [ ] Groceries"_s));
    QVERIFY(!m_vault->canUndo());
}

void TestVaultController::keepsAnUndoStepThatCouldNotBeWritten()
{
    // Root writes anywhere, as in CI's containers, so there the failure cannot be made.
    if (geteuid() == 0)
        QSKIP("root can write in any folder");
    QVERIFY(m_vault->openPath(m_root));
    const QString soren = m_root + u"/Ashfall/Characters/Soren.md"_s;
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, true));
    const QString ticked = readFile(soren);
    QFile folder(m_root + u"/Ashfall/Characters"_s);
    const QFile::Permissions open = folder.permissions();
    QVERIFY(folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
    auto unlock = qScopeGuard([&] { folder.setPermissions(open); });

    QVERIFY(!m_vault->undo());
    QCOMPARE(readFile(soren), ticked);
    QVERIFY(m_vault->problem().contains(u"Could not change"_s));
    QVERIFY(m_vault->canUndo());

    // Once it can be written, the same step undoes.
    unlock.dismiss();
    QVERIFY(folder.setPermissions(open));
    QVERIFY(m_vault->undo());
    QVERIFY(readFile(soren).contains(u"- [ ] decide what he wants"_s));
}

void TestVaultController::headsToDosByDay()
{
    const QDate today = QDate::currentDate();
    const auto day = [&today](int days) { return today.addDays(days).toString(Qt::ISODate); };
    QString error;
    QVERIFY(notefile::write(
        m_root + u"/Plans.md"_s,
        u"- [ ] Pay the fine @due %1\n"
        "- [ ] Call Soren #calls @due %2 14:00 @p1\n"
        "- [ ] Buy rope #calls @due %3\n"
        "- [ ] Water @weekly @due %4\n"
        "- [ ] Next year @due %5\n"_s.arg(day(-2), day(0), day(1), day(3), day(400)),
        &error));
    QVERIFY(m_vault->openPath(m_root));
    TaskModel &tasks = *m_vault->tasks();
    const QLocale locale;

    // Only the ones in Plans, as the sample vault's own are overdue too.
    const auto plans = [&](const QByteArray &role) {
        const QStringList notes = column(tasks, "note");
        const QStringList values = column(tasks, role);
        QStringList out;
        for (qsizetype i = 0; i < notes.size(); ++i) {
            if (notes.at(i) == u"Plans"_s)
                out.append(values.at(i));
        }
        return out;
    };

    tasks.setView(u"today"_s);
    QCOMPARE(plans("group"), (QStringList{u"Overdue"_s, u"Today"_s}));
    // Under a day's heading only a time is worth saying; an overdue one says its day.
    QCOMPARE(column(tasks, "due").last(), locale.toString(QTime(14, 0), QLocale::ShortFormat));
    QCOMPARE(plans("overdue"), (QStringList{u"true"_s, u"false"_s}));
    QCOMPARE(column(tasks, "note").last(), u"Plans"_s);

    tasks.setView(u"upcoming"_s);
    const QStringList groups = column(tasks, "group");
    QCOMPARE(groups.at(0), u"Tomorrow"_s);
    QCOMPARE(groups.at(1), locale.toString(today.addDays(3), u"dddd, MMMM d"_s));
    // A day in another year says the year.
    QVERIFY(groups.at(2).endsWith(QString::number(today.addDays(400).year())));
    QCOMPARE(column(tasks, "repeats").at(1), u"true"_s);
    QCOMPARE(column(tasks, "due").first(), QString());

    tasks.setView(u"anytime"_s);
    QVERIFY(!column(tasks, "title").contains(u"Buy rope"_s));

    // Narrowed to a tag.
    tasks.setTag(u"calls"_s);
    tasks.setView(u"all"_s);
    QCOMPARE(column(tasks, "title"), (QStringList{u"Call Soren"_s, u"Buy rope"_s}));
    // Or to a priority, as the list's priority filter does.
    tasks.setTag({});
    tasks.setPriority(1);
    QCOMPARE(column(tasks, "title"), QStringList{u"Call Soren"_s});
    QCOMPARE(column(tasks, "priority"), QStringList{u"1"_s});
    QCOMPARE(VaultController::priorityName(1), u"Urgent"_s);
    tasks.setPriority(-1);

    // Ordered as chosen in Settings; other than by day, the list has no headings.
    m_settings->setTasksSort(u"priority"_s);
    QCOMPARE(column(tasks, "title").first(), u"Call Soren"_s);
    QCOMPARE(column(tasks, "group").first(), QString());
    m_settings->setTasksSort(u"due"_s);
    QVERIFY(!column(tasks, "group").first().isEmpty());
}

void TestVaultController::addsToDosToTheInbox()
{
    QVERIFY(m_vault->openPath(m_root));
    const QVariantMap read = m_vault->readQuickTask(u"call Soren tomorrow 3pm #calls"_s);
    QCOMPARE(read.value(u"title"_s).toString(), u"call Soren #calls"_s);
    QVERIFY(read.value(u"when"_s).toString().startsWith(u"Tomorrow, "_s));
    QVERIFY(!m_vault->addQuickTask(u"   "_s));

    // The inbox is made on the first, and added to after.
    QVERIFY(m_vault->addQuickTask(u"call Soren tomorrow 3pm #calls"_s));
    QVERIFY(m_vault->addQuickTask(u"buy rope"_s));
    const QString inbox = readFile(m_root + u"/Inbox.md"_s);
    QVERIFY2(inbox.startsWith(u"- [ ] call Soren #calls @due "_s), qPrintable(inbox));
    QVERIFY(inbox.endsWith(u"15:00\n- [ ] buy rope\n"_s));
    m_vault->tasks()->setView(u"anytime"_s);
    QVERIFY(column(*m_vault->tasks(), "title").contains(u"buy rope"_s));

    // Shown and being edited, it is added through the editor, keeping what was typed.
    m_vault->setCurrent(u"Inbox.md"_s);
    m_vault->setSaveDelay(60000);
    m_vault->edit(m_vault->currentText() + u"Notes for later.\n"_s);
    QVERIFY(m_vault->addQuickTask(u"water plants every week"_s));
    QVERIFY(
        m_vault->currentText().contains(u"Notes for later.\n- [ ] water plants @weekly @due "_s));
    QVERIFY(!m_vault->unsaved());

    // A vault can name its own inbox.
    QString error;
    QVERIFY(notefile::write(m_root + u"/.jot/vault.yaml"_s, u"format: 1\ninbox: Ashfall/To do\n"_s,
                            &error));
    QVERIFY(m_vault->addQuickTask(u"outline act two"_s));
    QCOMPARE(readFile(m_root + u"/Ashfall/To do.md"_s), u"- [ ] outline act two\n"_s);

    // An inbox that cannot be read says so, rather than leaving the to-do nowhere.
    QFile broken(m_root + u"/Ashfall/To do.md"_s);
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("\xff\xfe not text\n");
    broken.close();
    m_vault->setCurrent({});
    QVERIFY(!m_vault->addQuickTask(u"outline act three"_s));
    QVERIFY(m_vault->problem().contains(u"Ashfall/To do.md"_s));
}

void TestVaultController::importsFromJoplinAfterSayingWhatItWouldDo()
{
    QVERIFY(m_vault->openPath(m_root));
    const int before = m_vault->noteCount();
    const QString jex = m_dir->filePath(u"export.jex"_s);
    QFile file(jex);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(tar({{u"n1.md"_s, item(u"From Joplin"_s, u"Hello."_s,
                                      u"id: fedcba9876543210fedcba9876543210\n"
                                      u"user_created_time: 2026-10-01T09:00:00.000Z\n"
                                      u"user_updated_time: 2026-10-02T10:00:00.000Z\n"
                                      u"encryption_applied: 0\ntype_: 1"_s)}}));
    file.close();

    const QVariantMap planned = m_vault->importJoplin(QUrl::fromLocalFile(jex), u"Inbox"_s, true);
    QVERIFY(planned.value(u"ok"_s).toBool());
    QCOMPARE(planned.value(u"created"_s).toInt(), 1);
    QCOMPARE(m_vault->noteCount(), before);

    const QSignalSpy changed(m_vault.get(), &VaultController::notesChanged);
    const QVariantMap done = m_vault->importJoplin(QUrl::fromLocalFile(jex), u"Inbox"_s, false);
    QVERIFY(done.value(u"ok"_s).toBool());
    // The lists show it straight away.
    QCOMPARE(m_vault->noteCount(), before + 1);
    QVERIFY(changed.count() > 0);
    QVERIFY(QFileInfo::exists(m_root + u"/Inbox/From Joplin.md"_s));

    const QVariantMap again = m_vault->importJoplin(QUrl::fromLocalFile(jex), u"Inbox"_s, true);
    QCOMPARE(again.value(u"unchanged"_s).toInt(), 1);
    QCOMPARE(again.value(u"created"_s).toInt(), 0);

    const QVariantMap bad =
        m_vault->importJoplin(QUrl::fromLocalFile(m_dir->filePath(u"missing.jex"_s)), {}, true);
    QVERIFY(!bad.value(u"ok"_s).toBool());
    QVERIFY(!bad.value(u"error"_s).toString().isEmpty());
}

void TestVaultController::importsFromJoplinInTheBackground()
{
    QVERIFY(m_vault->openPath(m_root));
    const int before = m_vault->noteCount();
    const QString jex = m_dir->filePath(u"export.jex"_s);
    QFile file(jex);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(tar({{u"n1.md"_s, item(u"First"_s, u"One."_s,
                                      u"id: 00000000000000000000000000000001\n"
                                      u"encryption_applied: 0\ntype_: 1"_s)},
                    {u"n2.md"_s, item(u"Second"_s, u"Two."_s,
                                      u"id: 00000000000000000000000000000002\n"
                                      u"encryption_applied: 0\ntype_: 1"_s)}}));
    file.close();

    QSignalSpy finished(m_vault.get(), &VaultController::joplinImportFinished);
    QSignalSpy progress(m_vault.get(), &VaultController::joplinImportChanged);
    m_vault->startJoplinImport(QUrl::fromLocalFile(jex), u"Inbox"_s, false);
    QVERIFY(m_vault->importingJoplin());
    // A second one waits for the first.
    m_vault->startJoplinImport(QUrl::fromLocalFile(jex), u"Inbox"_s, false);
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QVERIFY(!m_vault->importingJoplin());
    const QVariantMap done = finished.first().first().toMap();
    QVERIFY(done.value(u"ok"_s).toBool());
    QCOMPARE(done.value(u"created"_s).toInt(), 2);
    QCOMPARE(m_vault->joplinImportDone(), 2);
    QCOMPARE(m_vault->joplinImportTotal(), 2);
    QVERIFY(progress.count() >= 3);
    QCOMPARE(m_vault->noteCount(), before + 2);

    // One that cannot be read says so the same way.
    finished.clear();
    m_vault->startJoplinImport(QUrl::fromLocalFile(m_dir->filePath(u"missing.jex"_s)), {}, true);
    QVERIFY(finished.count() == 1 || finished.wait(10000));
    QVERIFY(!finished.first().first().toMap().value(u"ok"_s).toBool());
}

void TestVaultController::typingWhileImportingIsKept()
{
    QVERIFY(m_vault->openPath(m_root));
    const QString jex = m_dir->filePath(u"export.jex"_s);
    const auto write = [&](const QString &body, const QString &updated) {
        QFile file(jex);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(tar({{u"n1.md"_s, item(u"From Joplin"_s, body,
                                          u"id: fedcba9876543210fedcba9876543210\n"
                                          u"user_created_time: 2026-10-01T09:00:00.000Z\n"
                                          u"user_updated_time: "_s +
                                              updated + u"\nencryption_applied: 0\ntype_: 1"_s)}}));
    };
    QSignalSpy finished(m_vault.get(), &VaultController::joplinImportFinished);
    const auto importInTheBackground = [&] {
        finished.clear();
        m_vault->startJoplinImport(QUrl::fromLocalFile(jex), {}, false);
        // Typed after the import started, so it is not saved before it.
        m_vault->edit(m_vault->currentText() + u"Typed meanwhile.\n"_s);
        QVERIFY(finished.wait(10000));
        QVERIFY(finished.first().first().toMap().value(u"ok"_s).toBool());
    };

    // Nothing typed is saved while the import runs, as with autosave off.
    m_settings->setAutosave(false);
    const auto autosaveBack = qScopeGuard([this] { m_settings->setAutosave(true); });

    // A note the import does not touch keeps what was typed, still to be saved.
    write(u"First.\n\nMiddle.\n\nEnd."_s, u"2026-10-02T10:00:00.000Z"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    importInTheBackground();
    QVERIFY(m_vault->currentText().endsWith(u"Typed meanwhile.\n"_s));
    QVERIFY(m_vault->unsaved());
    m_vault->saveNow();

    // The note the import changes merges the two, where they changed different lines.
    const QString path = u"From Joplin.md"_s;
    m_vault->setCurrent(path);
    write(u"Second.\n\nMiddle.\n\nEnd."_s, u"2026-10-03T10:00:00.000Z"_s);
    importInTheBackground();
    QVERIFY(m_vault->currentText().contains(u"Second."_s));
    QVERIFY(m_vault->currentText().contains(u"Typed meanwhile."_s));
}

void TestVaultController::anImportShowsWhatItWroteToTheNoteOpen()
{
    QVERIFY(m_vault->openPath(m_root));
    const QString jex = m_dir->filePath(u"export.jex"_s);
    const auto write = [&](const QString &body, const QString &updated) {
        QFile file(jex);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(tar({{u"n1.md"_s, item(u"From Joplin"_s, body,
                                          u"id: fedcba9876543210fedcba9876543210\n"
                                          u"user_created_time: 2026-10-01T09:00:00.000Z\n"
                                          u"user_updated_time: "_s +
                                              updated + u"\nencryption_applied: 0\ntype_: 1"_s)}}));
    };
    write(u"First."_s, u"2026-10-02T10:00:00.000Z"_s);
    QVERIFY(m_vault->importJoplin(QUrl::fromLocalFile(jex), {}, false).value(u"ok"_s).toBool());
    const QString path = u"From Joplin.md"_s;
    m_vault->setCurrent(path);

    // Changed in Joplin only: the editor shows the new text, and typing builds on it.
    write(u"Second."_s, u"2026-10-03T10:00:00.000Z"_s);
    QCOMPARE(m_vault->importJoplin(QUrl::fromLocalFile(jex), {}, false).value(u"updated"_s).toInt(),
             1);
    QVERIFY(m_vault->currentText().contains(u"Second."_s));
    m_vault->edit(m_vault->currentText() + u"Typed in Jot.\n"_s);
    m_vault->saveNow();
    const QString saved = readFile(m_root + u'/' + path);
    QVERIFY(saved.contains(u"Second."_s) && saved.contains(u"Typed in Jot."_s));

    // Typing not yet saved is saved before the import, which then keeps it.
    m_vault->edit(m_vault->currentText() + u"Still typing.\n"_s);
    write(u"Third."_s, u"2026-10-04T10:00:00.000Z"_s);
    const QVariantMap kept = m_vault->importJoplin(QUrl::fromLocalFile(jex), {}, false);
    QCOMPARE(kept.value(u"keptEdits"_s).toStringList(), QStringList{path});
    QVERIFY(readFile(m_root + u'/' + path).contains(u"Still typing."_s));
    QVERIFY(m_vault->currentText().contains(u"Still typing."_s));
}

void TestVaultController::anImportThatFailsPartwayStillShowsWhatItWrote()
{
    QVERIFY(m_vault->openPath(m_root));
    const QString jex = m_dir->filePath(u"export.jex"_s);
    const QString times = u"user_created_time: 2026-10-01T09:00:00.000Z\nencryption_applied: 0\n"_s;
    const QString locked = u"0123456789abcdef0123456789abcdef"_s;
    // A loose note, then one in a notebook the import will find it cannot write in.
    const auto write = [&](const QString &body, const QString &updated) {
        QFile file(jex);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(tar({
            {u"n1.md"_s, item(u"From Joplin"_s, body,
                              u"id: fedcba9876543210fedcba9876543210\n"_s + times +
                                  u"user_updated_time: "_s + updated + u"\ntype_: 1"_s)},
            {u"b1.md"_s,
             item(u"Locked"_s, {}, u"id: "_s + locked + u"\n"_s + times + u"type_: 2"_s)},
            {u"n2.md"_s,
             item(u"Inside"_s, u"y"_s,
                  u"id: 00112233445566778899aabbccddeeff\nparent_id: "_s + locked + u"\n"_s +
                      times + u"user_updated_time: "_s + updated + u"\ntype_: 1"_s)},
        }));
    };
    write(u"First."_s, u"2026-10-02T10:00:00.000Z"_s);
    QVERIFY(m_vault->importJoplin(QUrl::fromLocalFile(jex), {}, false).value(u"ok"_s).toBool());
    m_vault->setCurrent(u"From Joplin.md"_s);

    QFile folder(m_root + u"/Locked"_s);
    QVERIFY(folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
    const auto unlock = qScopeGuard(
        [&] { folder.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
    QFile probe(m_root + u"/Locked/probe"_s);
    if (probe.open(QIODevice::WriteOnly))
        QSKIP("permissions are not enforced here, as when tests run as root");

    write(u"Second."_s, u"2026-10-03T10:00:00.000Z"_s);
    QVERIFY(!m_vault->importJoplin(QUrl::fromLocalFile(jex), {}, false).value(u"ok"_s).toBool());
    // The open note was rewritten before the failure, and the editor shows it.
    QVERIFY(readFile(m_root + u"/From Joplin.md"_s).contains(u"Second."_s));
    QVERIFY(m_vault->currentText().contains(u"Second."_s));
}

void TestVaultController::nothingIsImportedOverTypingThatCannotBeSaved()
{
    QVERIFY(m_vault->openPath(m_root));
    const QString jex = m_dir->filePath(u"export.jex"_s);
    QFile file(jex);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(tar({{u"n1.md"_s, item(u"From Joplin"_s, u"x"_s,
                                      u"id: fedcba9876543210fedcba9876543210\n"
                                      u"user_created_time: 2026-10-01T09:00:00.000Z\n"
                                      u"user_updated_time: 2026-10-02T10:00:00.000Z\n"
                                      u"encryption_applied: 0\ntype_: 1"_s)}}));
    file.close();

    // The note being edited is in a folder it cannot be saved in.
    const QString path = u"Inbox/Groceries.md"_s;
    m_vault->setCurrent(path);
    QFile folder(m_root + u"/Inbox"_s);
    QVERIFY(folder.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
    const auto unlock = qScopeGuard(
        [&] { folder.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
    QFile probe(m_root + u"/Inbox/probe"_s);
    if (probe.open(QIODevice::WriteOnly))
        QSKIP("permissions are not enforced here, as when tests run as root");

    m_vault->edit(m_vault->currentText() + u"- [ ] typed in Jot\n"_s);
    const QVariantMap result = m_vault->importJoplin(QUrl::fromLocalFile(jex), {}, false);
    QVERIFY(!result.value(u"ok"_s).toBool());
    QVERIFY(m_vault->currentText().contains(u"typed in Jot"_s));
    QVERIFY(m_vault->unsaved());
    QVERIFY(!QFileInfo::exists(m_root + u"/From Joplin.md"_s));
}

QTEST_MAIN(TestVaultController)
#include "tst_vaultcontroller.moc"
