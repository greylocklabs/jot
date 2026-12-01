#include "VaultCommands.h"

#include "JexBuilder.h"
#include "JoplinDatabaseBuilder.h"
#include "jot/Layout.h"
#include "jot/NoteHistory.h"

#include <QDir>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include <limits>

using namespace jot;
using namespace Qt::StringLiterals;

class TestVaultCommands : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void findsLinksThatReachNothing();
    void trashesAndBringsBack();
    void showsAndRestoresPastVersions();
    void changesToDos();
    void makesDailyNotesAndRenames();
    void init();
    void cleanup();

    void statusSaysWhatTheVaultHolds();
    void leavesOutWhatIsHidden();
    void listsNotesNewestOrByTitle();
    void listsWhichNotesAreFavorites();
    void searchesWithFilters();
    void makesNotesWithAPipedBody();
    void showsANoteByTitleAliasOrPath();
    void listsWhatIsLeftToDo();
    void readsADashAsNot();
    void syncsOnce();
    void addsAToDoToTheInbox();
    void opensANoteInTheApp();
    void listsTagsWithTheirNotes();
    void importsAJoplinExportAfterADryRun();

private:
    int run(const std::function<int(cli::VaultCommands &)> &command);
    QJsonDocument json() const { return QJsonDocument::fromJson(m_out.toUtf8()); }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Vault> m_vault;
    std::unique_ptr<VaultIndex> m_index;
    QString m_out;
    QString m_err;
};

void TestVaultCommands::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    // Joplin is looked for in home and the config folder, which must never be the real ones.
    qputenv("HOME", m_dir->filePath(u"home"_s).toUtf8());
    qputenv("XDG_CONFIG_HOME", m_dir->filePath(u"home/.config"_s).toUtf8());
    qputenv("XDG_STATE_HOME", m_dir->filePath(u"home/.local/state"_s).toUtf8());
    const QString root = m_dir->filePath(u"Notes"_s);
    const QString sample = QStringLiteral(JOT_SAMPLE_VAULT);
    QDirIterator files(sample, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString from = files.next();
        const QString to = root + from.mid(sample.size());
        QVERIFY(QDir().mkpath(QFileInfo(to).path()));
        QVERIFY(QFile::copy(from, to));
    }
    // Its settings too, as the folder has them, but none of the history or stats kept beside.
    QVERIFY(QDir().mkpath(root + u"/.jot"_s));
    QVERIFY(QFile::copy(sample + u"/.jot/vault.yaml"_s, root + u"/.jot/vault.yaml"_s));
    m_vault = std::make_unique<Vault>(root);
    m_index = std::make_unique<VaultIndex>(*m_vault, m_dir->filePath(u"index.sqlite"_s));
    QString error;
    QVERIFY(m_index->open(&error));
    m_index->refresh();
}

void TestVaultCommands::cleanup()
{
    m_index.reset();
}

int TestVaultCommands::run(const std::function<int(cli::VaultCommands &)> &command)
{
    m_out.clear();
    m_err.clear();
    QTextStream out(&m_out);
    QTextStream err(&m_err);
    cli::VaultCommands commands(*m_vault, *m_index, out, err);
    const int code = command(commands);
    out.flush();
    err.flush();
    return code;
}

void TestVaultCommands::leavesOutWhatIsHidden()
{
    QFile layout(m_vault->absolute(u".jot/layout.yaml"_s));
    QVERIFY(layout.open(QIODevice::WriteOnly));
    layout.write("hidden:\n  - Recipes\n");
    layout.close();
    QCOMPARE(run([](auto &c) { return c.status(u"/cache/index.sqlite"_s, true); }), 0);
    const QJsonObject status = json().object();
    QCOMPARE(status.value(u"notes"_s).toInt(), 13);
    QCOMPARE(status.value(u"notebooks"_s).toInt(), 5);
    QCOMPARE(status.value(u"openTasks"_s).toInt(), 6);
}

void TestVaultCommands::statusSaysWhatTheVaultHolds()
{
    QCOMPARE(run([](auto &c) { return c.status(u"/cache/index.sqlite"_s, true); }), 0);
    const QJsonObject status = json().object();
    QCOMPARE(status.value(u"notes"_s).toInt(), 15);
    QCOMPARE(status.value(u"notebooks"_s).toInt(), 6);
    QCOMPARE(status.value(u"openTasks"_s).toInt(), 8);
    QVERIFY(!status.contains(u"openTaskNotes"_s));
    QVERIFY(status.value(u"writable"_s).toBool());

    QCOMPARE(run([](auto &c) { return c.status(u"/cache/index.sqlite"_s, false); }), 0);
    QVERIFY2(m_out.contains(u"15 notes in 6 notebooks"_s), qPrintable(m_out));
    QVERIFY2(m_out.contains(u"8 open"_s), qPrintable(m_out));
}

void TestVaultCommands::listsNotesNewestOrByTitle()
{
    QCOMPARE(run([](auto &c) { return c.list(u"Recipes"_s, u"title"_s, true); }), 0);
    const QJsonArray notes = json().array();
    QCOMPARE(notes.size(), 2);
    QCOMPARE(notes.at(0).toObject().value(u"title"_s).toString(), u"Pancakes"_s);
    QCOMPARE(notes.at(0).toObject().value(u"tags"_s).toArray().first().toString(), u"food"_s);

    QCOMPARE(run([](auto &c) { return c.list({}, {}, false); }), 0);
    QCOMPARE(m_out.count(u'\n'), 15);
    // A notebook lists its own notes, as the app does, not those of the notebooks in it.
    QCOMPARE(run([](auto &c) { return c.list(u"Ashfall"_s, {}, true); }), 0);
    QCOMPARE(json().array().size(), 3);
    QCOMPARE(run([](auto &c) { return c.list(u"Nowhere"_s, {}, false); }), 1);
    QVERIFY(m_err.contains(u"no notebook called Nowhere"_s));
    QCOMPARE(run([](auto &c) { return c.list({}, u"titel"_s, false); }), 2);
    QCOMPARE(run([](auto &c) { return c.list({}, u"created"_s, false); }), 0);
    QCOMPARE(run([](auto &c) { return c.list(u"../.."_s, {}, false); }), 2);
}

void TestVaultCommands::listsWhichNotesAreFavorites()
{
    Layout layout;
    layout.setFavorite(u"Recipes/Sourdough.md"_s, true);
    QString error;
    QVERIFY(layout.write(*m_vault, &error));
    QCOMPARE(run([](auto &c) { return c.list(u"Recipes"_s, u"title"_s, true); }), 0);
    const QJsonArray notes = json().array();
    // In the order asked for; a favorite is not put first.
    QCOMPARE(notes.at(0).toObject().value(u"title"_s).toString(), u"Pancakes"_s);
    QVERIFY(!notes.at(0).toObject().value(u"favorite"_s).toBool());
    QVERIFY(notes.at(1).toObject().value(u"favorite"_s).toBool());
}

void TestVaultCommands::searchesWithFilters()
{
    QCOMPARE(run([](auto &c) { return c.search(u"ferry in:Ashfall/Characters"_s, true); }), 0);
    const QJsonArray hits = json().array();
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first().toObject().value(u"path"_s).toString(),
             u"Ashfall/Characters/Mara Vey.md"_s);
    QVERIFY(!hits.first().toObject().value(u"snippet"_s).toString().contains(u"<mark>"_s));

    QCOMPARE(run([](auto &c) { return c.search(u"zzzz"_s, false); }), 0);
    QVERIFY(m_err.contains(u"Nothing matches."_s));
    QCOMPARE(run([](auto &c) { return c.search(QString(), false); }), 2);

    // A search that finds more than --limit says so, and lists that many.
    QCOMPARE(run([](auto &c) { return c.search(u"the"_s, true, 1); }), 0);
    QCOMPARE(json().array().size(), 1);
    QVERIFY2(m_err.contains(u"only the first 1 notes are listed"_s), qPrintable(m_err));
    QCOMPARE(run([](auto &c) { return c.search(u"the"_s, true, 0); }), 2);
    // The largest limit lists them all, and says nothing of more.
    QCOMPARE(run([](auto &c) { return c.search(u"the"_s, true, std::numeric_limits<int>::max()); }),
             0);
    QVERIFY(json().array().size() > 1);
    QVERIFY2(!m_err.contains(u"only the first"_s), qPrintable(m_err));

    // What it cannot read is pointed out, and nothing searched.
    QCOMPARE(run([](auto &c) { return c.search(u"ferry mood:happy"_s, false); }), 2);
    QVERIFY2(m_err.contains(u"jot: mood:happy: No note has a mood key"_s), qPrintable(m_err));
    QVERIFY(m_out.isEmpty());
    // NOT leaves notes out.
    QCOMPARE(run([](auto &c) { return c.search(u"ferry NOT in:Ashfall/Characters"_s, true); }), 0);
    for (const QJsonValue &hit : json().array())
        QVERIFY(!hit[u"path"_s].toString().startsWith(u"Ashfall/Characters/"_s));
}

void TestVaultCommands::makesNotesWithAPipedBody()
{
    QCOMPARE(run([](auto &c) {
                 return c.create(u"Ferry checklist"_s, u"Ashfall"_s, u"Bring a lantern."_s, true);
             }),
             0);
    QCOMPARE(json().object().value(u"path"_s).toString(), u"Ashfall/Ferry checklist.md"_s);
    QString error;
    const QString text =
        *notefile::read(m_vault->absolute(u"Ashfall/Ferry checklist.md"_s), &error);
    QVERIFY(text.startsWith(u"---\ncreated: "_s));
    QVERIFY(text.endsWith(u"---\n\nBring a lantern.\n"_s));
    QCOMPARE(m_index->search(u"lantern"_s).size(), 1);
    QCOMPARE(run([](auto &c) { return c.create(u"  "_s, {}, {}, false); }), 2);
    // A notebook outside the vault is refused before anything is written.
    QCOMPARE(run([](auto &c) { return c.create(u"Escape"_s, u"../../elsewhere"_s, {}, false); }),
             2);
    QVERIFY(!QFileInfo::exists(m_dir->filePath(u"elsewhere"_s)));
}

void TestVaultCommands::makesDailyNotesAndRenames()
{
    // Today's daily note, made once and given by its path.
    QCOMPARE(run([](auto &c) { return c.daily({}, true); }), 0);
    const QString today = u"Daily/%1.md"_s.arg(QDate::currentDate().toString(Qt::ISODate));
    QCOMPARE(json().object().value(u"path"_s).toString(), today);
    QVERIFY(json().object().value(u"made"_s).toBool());
    QCOMPARE(run([](auto &c) { return c.daily(u"today"_s, true); }), 0);
    QVERIFY(!json().object().value(u"made"_s).toBool());
    QCOMPARE(run([](auto &c) { return c.daily(u"tomorrow"_s, false); }), 0);
    QVERIFY(m_out.trimmed().endsWith(
        u"Daily/%1.md"_s.arg(QDate::currentDate().addDays(1).toString(Qt::ISODate))));
    QCOMPARE(run([](auto &c) { return c.daily(u"someday soon"_s, false); }), 2);

    // A note renamed keeps its links working, and so does a notebook.
    QCOMPARE(run([](auto &c) { return c.rename(u"Mara Vey"_s, u"Mara Vale"_s, true); }), 0);
    QCOMPARE(json().object().value(u"to"_s).toString(), u"Ashfall/Characters/Mara Vale.md"_s);
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Ashfall/Characters/Mara Vale.md"_s)));
    QCOMPARE(run([](auto &c) { return c.rename(u"Recipes"_s, u"Cooking"_s, false); }), 0);
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Cooking/Pancakes.md"_s)));
    QCOMPARE(run([](auto &c) { return c.rename(u"Nobody"_s, u"Someone"_s, false); }), 1);
    QCOMPARE(run([](auto &c) { return c.rename(u"Cooking"_s, u"a/b"_s, false); }), 2);
    // Its own name is no rename; a name the file cannot hold goes in the title key, and out.
    QCOMPARE(run([](auto &c) { return c.rename(u"Mara Vale"_s, u"Mara Vale"_s, true); }), 0);
    QCOMPARE(json().object().value(u"to"_s).toString(), u"Ashfall/Characters/Mara Vale.md"_s);
    QCOMPARE(run([](auto &c) { return c.rename(u"Mara Vale"_s, u"Who: Mara?"_s, true); }), 0);
    const QString who = json().object().value(u"to"_s).toString();
    QString error;
    QVERIFY(notefile::read(m_vault->absolute(who), &error)->contains(u"title: \"Who: Mara?\""_s) ||
            notefile::read(m_vault->absolute(who), &error)->contains(u"title: 'Who: Mara?'"_s));
    QCOMPARE(run([](auto &c) { return c.rename(u"Who: Mara?"_s, u"Mara Vey"_s, true); }), 0);
    QVERIFY(!notefile::read(m_vault->absolute(u"Ashfall/Characters/Mara Vey.md"_s), &error)
                 ->contains(u"title:"_s));
    // A notebook's name is one every disk takes.
    QCOMPARE(run([](auto &c) { return c.rename(u"Cooking"_s, u"Pots: pans"_s, false); }), 0);
    QVERIFY(!QFileInfo::exists(m_vault->absolute(u"Pots: pans"_s)));
    QVERIFY(!QFileInfo::exists(m_vault->absolute(u"Cooking"_s)));
    // Only a note named exactly, as a near one may not be what was meant.
    QCOMPARE(run([](auto &c) { return c.rename(u"mara ve"_s, u"Someone"_s, false); }), 1);
    // Nor one of two with the name, which its path picks.
    QVERIFY(QDir().mkpath(m_vault->absolute(u"Elsewhere"_s)));
    QVERIFY(
        notefile::write(m_vault->absolute(u"Elsewhere/Mara Vey.md"_s), u"Another.\n"_s, &error));
    m_index->update({u"Elsewhere/Mara Vey.md"_s});
    QCOMPARE(run([](auto &c) { return c.rename(u"Mara Vey"_s, u"Someone"_s, false); }), 1);
    QCOMPARE(run([](auto &c) { return c.rename(u"Elsewhere/Mara Vey"_s, u"Someone"_s, true); }), 0);
    QCOMPARE(json().object().value(u"to"_s).toString(), u"Elsewhere/Someone.md"_s);
    // A vault from a newer Jot is only read.
    QVERIFY(notefile::write(m_vault->absolute(u".jot/vault.yaml"_s), u"format: 99\n"_s, &error));
    QCOMPARE(run([](auto &c) { return c.rename(u"Someone"_s, u"Who: else?"_s, false); }), 1);
    QVERIFY(m_err.contains(u"newer Jot"_s));
    QVERIFY(!notefile::read(m_vault->absolute(u"Elsewhere/Someone.md"_s), &error)
                 ->contains(u"title:"_s));
}

void TestVaultCommands::changesToDos()
{
    QString error;
    QVERIFY(notefile::write(m_vault->absolute(u"Calls.md"_s),
                            u"- [ ] Call Soren\n- [ ] Call Mara\n- [ ] Buy rope\n"_s, &error));
    m_index->update({u"Calls.md"_s});
    const auto read = [this] {
        QString error;
        return notefile::read(m_vault->absolute(u"Calls.md"_s), &error).value_or(error);
    };
    // By its words when only one says them, or by path:line.
    QCOMPARE(run([](auto &c) { return c.changeTask(u"tick"_s, u"rope"_s, {}, false); }), 0);
    QVERIFY(read().contains(u"- [x] Buy rope @done"_s));
    QCOMPARE(run([](auto &c) { return c.changeTask(u"tick"_s, u"call"_s, {}, false); }), 1);
    QVERIFY(m_err.contains(u"2 to-dos say call"_s));
    QCOMPARE(run([](auto &c) {
                 return c.changeTask(u"retitle"_s, u"Calls.md:1"_s, u"Call Soren back"_s, false);
             }),
             0);
    QVERIFY(read().startsWith(u"- [ ] Call Soren back\n"_s));
    QCOMPARE(run([](auto &c) { return c.changeTask(u"cancel"_s, u"mara"_s, {}, false); }), 0);
    QVERIFY(read().contains(u"- [-] Call Mara @cancelled"_s));
    // Cancelled again, it is open; ticked ones untick.
    QCOMPARE(run([](auto &c) { return c.changeTask(u"cancel"_s, u"mara"_s, {}, false); }), 0);
    QVERIFY(read().contains(u"- [ ] Call Mara\n"_s));
    QCOMPARE(run([](auto &c) { return c.changeTask(u"untick"_s, u"rope"_s, {}, false); }), 0);
    QVERIFY(read().contains(u"- [ ] Buy rope\n"_s));
    QCOMPARE(run([](auto &c) { return c.changeTask(u"rm"_s, u"rope"_s, {}, false); }), 0);
    QVERIFY(!read().contains(u"rope"_s));
    QCOMPARE(run([](auto &c) { return c.changeTask(u"frob"_s, u"x"_s, {}, false); }), 2);
    // Words left unquoted are not taken as fewer words.
    QCOMPARE(run([](auto &c) { return c.changeTask(u"tick"_s, u"call"_s, u"soren"_s, false); }), 2);
    // A place outside the vault, or in Jot's own folder, is not a note's.
    for (const QString &outside : {u"../Outside.md"_s, u".jot/Inside.md"_s}) {
        QFile file(m_vault->absolute(outside));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("- [ ] Keep me\n");
        file.close();
        QCOMPARE(run([&outside](auto &c) {
                     return c.changeTask(u"rm"_s, outside + u":1"_s, {}, false);
                 }),
                 1);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("- [ ] Keep me\n"));
        file.close();
        QVERIFY(file.remove());
    }
}

void TestVaultCommands::findsLinksThatReachNothing()
{
    QCOMPARE(run([](auto &c) { return c.checkLinks(true); }), 1);
    const QJsonArray found = json().array();
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.first()[u"path"_s].toString(), u"Welcome.md"_s);
    QCOMPARE(found.first()[u"link"_s].toString(), u"Ideas/Someday.md"_s);
    // Made, it is found, and nothing is left.
    QFile made(m_vault->absolute(u"Ideas/Someday.md"_s));
    QVERIFY(QDir().mkpath(m_vault->absolute(u"Ideas"_s)));
    QVERIFY(made.open(QIODevice::WriteOnly));
    made.close();
    m_index->update({u"Ideas/Someday.md"_s});
    QCOMPARE(run([](auto &c) { return c.checkLinks(false); }), 0);
    // An attachment nothing links to is listed, though it breaks nothing.
    QFile left(m_vault->absolute(u"Ashfall/Places/The Ferry.assets/old-route.pdf"_s));
    QVERIFY(left.open(QIODevice::WriteOnly));
    left.write("pdf");
    left.close();
    QCOMPARE(run([](auto &c) { return c.checkLinks(true); }), 0);
    QCOMPARE(json().array().size(), 1);
    QVERIFY(json().array().first()[u"attachment"_s].toBool());
    QCOMPARE(json().array().first()[u"path"_s].toString(),
             u"Ashfall/Places/The Ferry.assets/old-route.pdf"_s);
}

void TestVaultCommands::trashesAndBringsBack()
{
    // Removed, a note goes to the trash, which lists it and brings it back.
    QCOMPARE(run([](auto &c) { return c.remove(u"Pancakes"_s, false); }), 0);
    QVERIFY(!QFileInfo::exists(m_vault->absolute(u"Recipes/Pancakes.md"_s)));
    QCOMPARE(run([](auto &c) { return c.listTrash({}, true); }), 0);
    QCOMPARE(json().array().first()[u"path"_s].toString(), u"Recipes/Pancakes.md"_s);
    QCOMPARE(run([](auto &c) { return c.restoreFromTrash(u"Recipes/Pancakes.md"_s, false); }), 0);
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Recipes/Pancakes.md"_s)));
    QCOMPARE(run([](auto &c) { return c.restoreFromTrash(u"nothing like it"_s, false); }), 1);
    // A notebook too.
    QCOMPARE(run([](auto &c) { return c.remove(u"Recipes"_s, false); }), 0);
    QVERIFY(!QFileInfo::exists(m_vault->absolute(u"Recipes"_s)));
    QCOMPARE(run([](auto &c) { return c.remove(u"Nobody"_s, false); }), 1);
    QCOMPARE(run([](auto &c) { return c.remove(u"welcom"_s, false); }), 1);
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Welcome.md"_s)));
}

void TestVaultCommands::showsAndRestoresPastVersions()
{
    QString error;
    const NoteHistory history(*m_vault);
    QVERIFY(history.add(u"Welcome.md"_s, u"Long ago.\n"_s,
                        QDateTime(QDate(2026, 1, 1), QTime(9, 0)), &error));
    QCOMPARE(run([](auto &c) { return c.history(u"Welcome"_s, 0, false, true); }), 0);
    QCOMPARE(json().array().size(), 1);
    QCOMPARE(run([](auto &c) { return c.history(u"Welcome"_s, 1, false, false); }), 0);
    QCOMPARE(m_out, u"Long ago.\n"_s);
    // Put back, what it said is kept as a version first.
    QCOMPARE(run([](auto &c) { return c.history(u"Welcome"_s, 1, true, false); }), 0);
    QCOMPARE(notefile::read(m_vault->absolute(u"Welcome.md"_s), &error).value_or(error),
             u"Long ago.\n"_s);
    QCOMPARE(history.versions(u"Welcome.md"_s).size(), 2);
    QCOMPARE(run([](auto &c) { return c.history(u"Welcome"_s, 9, false, false); }), 1);
}

void TestVaultCommands::showsANoteByTitleAliasOrPath()
{
    for (const QString &name :
         {u"Mara Vey"_s, u"the Ferrywoman"_s, u"mara v"_s, u"Ashfall/Characters/Mara Vey.md"_s}) {
        QCOMPARE(run([&name](auto &c) { return c.show(name); }), 0);
        QVERIFY2(m_out.contains(u"waxed ledger"_s), qPrintable(name));
    }
    QCOMPARE(run([](auto &c) { return c.show(u"qqqq"_s); }), 1);
}

void TestVaultCommands::listsWhatIsLeftToDo()
{
    QCOMPARE(run([](auto &c) { return c.listTasks(true); }), 0);
    const QJsonArray tasks = json().array();
    QCOMPARE(tasks.size(), 8);
    QCOMPARE(tasks.first().toObject().value(u"title"_s).toString(), u"Groceries"_s);
    QCOMPARE(tasks.first().toObject().value(u"priority"_s).toInt(), 3);
    QCOMPARE(tasks.last().toObject().value(u"title"_s).toString(), u"Restock the maple syrup"_s);
    QCOMPARE(tasks.last().toObject().value(u"note"_s).toString(), u"Pancakes"_s);
    QCOMPARE(tasks.last().toObject().value(u"line"_s).toInt(), 8);

    // A due that is not a date is never overdue.
    QString error;
    QVERIFY(!isOverdue(u"someday"_s, QDate(2026, 10, 15)));
    QVERIFY(isOverdue(u"2026-10-14T09:00:00Z"_s, QDate(2026, 10, 15)));
    QVERIFY(!isOverdue(u"2026-10-15"_s, QDate(2026, 10, 15)));

    // Views and tags, with their marks or without.
    QVERIFY(notefile::write(m_vault->absolute(u"Calls.md"_s),
                            u"- [ ] Call Soren #calls @due 2020-01-01\n- [ ] Call Mara\n"_s,
                            &error));
    m_index->update({u"Calls.md"_s});
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"today"_s, u"#calls"_s); }), 0);
    QCOMPARE(json().array().size(), 1);
    QCOMPARE(json().array().first()[u"due"_s].toString(), u"2020-01-01"_s);
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"anytime"_s, u"calls"_s); }), 0);
    QVERIFY(json().array().isEmpty());
    // And of a priority, or none.
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"all"_s, {}, u"p1"_s); }), 0);
    QVERIFY(json().array().isEmpty());
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"all"_s, {}, u"none"_s); }), 0);
    QVERIFY(json().array().size() >= 2);
    for (const QJsonValue &each : json().array())
        QCOMPARE(each[u"priority"_s].toInt(), 0);
    QCOMPARE(run([](auto &c) { return c.listTasks(false, u"all"_s, {}, u"urgent"_s); }), 2);
    QCOMPARE(run([](auto &c) { return c.listTasks(false, u"later"_s); }), 2);
    // The words :Jot todos takes: a view first, a priority, and the rest a search.
    QString view;
    QString priority;
    QCOMPARE(cli::readToDoWords({u"today"_s, u"#calls"_s, u"p1"_s, u"soren"_s}, &view, &priority),
             u"#calls soren"_s);
    QCOMPARE(view, u"today"_s);
    QCOMPARE(priority, u"p1"_s);
    view = u"all"_s;
    priority.clear();
    QCOMPARE(cli::readToDoWords({u"today"_s}, &view, &priority), u"today"_s);
    QCOMPARE(view, u"all"_s);
    // One NOT or OR joins to is the search's.
    view.clear();
    QCOMPARE(cli::readToDoWords({u"NOT"_s, u"p1"_s}, &view, &priority), u"NOT p1"_s);
    QCOMPARE(cli::readToDoWords({u"p1"_s, u"OR"_s, u"p2"_s}, &view, &priority), u"p1 OR p2"_s);
    QVERIFY(priority.isEmpty());
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"all"_s, {}, {}, u"NOT p1"_s); }), 0);
    QVERIFY(!json().array().isEmpty());
    for (const QJsonValue &each : json().array())
        QVERIFY(each[u"priority"_s].toInt() != 1);
    // Or those a search finds, which the options narrow.
    QCOMPARE(run([](auto &c) { return c.listTasks(true, {}, {}, {}, u"soren OR mara"_s); }), 0);
    QCOMPARE(json().array().size(), 2);
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"today"_s, {}, {}, u"call"_s); }), 0);
    QCOMPARE(json().array().size(), 1);
    QCOMPARE(run([](auto &c) { return c.listTasks(false, {}, {}, {}, u"p:9"_s); }), 2);
    QCOMPARE(run([](auto &c) { return c.listTasks(false, {}, {}, {}, u"zzzz"_s); }), 0);
    QVERIFY(m_err.contains(u"Nothing matches."_s));

    // Done ones, under the day they were done.
    QVERIFY(notefile::write(m_vault->absolute(u"Calls.md"_s),
                            u"- [x] Call Soren @done 2026-10-27\n- [x] Call Mara\n"_s, &error));
    m_index->update({u"Calls.md"_s});
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"done"_s); }), 0);
    QCOMPARE(json().array().first()[u"title"_s].toString(), u"Call Soren"_s);
    QCOMPARE(json().array().first()[u"done"_s].toString(), u"2026-10-27"_s);
    QVERIFY(json().array().first()[u"checked"_s].toBool());
    QCOMPARE(run([](auto &c) { return c.listTasks(false, u"done"_s); }), 0);
    QVERIFY2(m_out.contains(u"2026-10-27\n  [x] Call Soren\n"_s), qPrintable(m_out));
    // A search finds done ones when asked for them, or with --view done.
    QCOMPARE(run([](auto &c) { return c.listTasks(false, {}, {}, {}, u"is:done soren"_s); }), 0);
    QVERIFY2(m_out.contains(u"  [x] Call Soren\n"_s), qPrintable(m_out));
    QCOMPARE(run([](auto &c) { return c.listTasks(false, u"done"_s, {}, {}, u"mara"_s); }), 0);
    QVERIFY2(m_out.contains(u"  [x] Call Mara\n"_s), qPrintable(m_out));

    // Cancelled ones have a view of their own, under the day they were cancelled.
    QVERIFY(notefile::write(m_vault->absolute(u"Fair.md"_s),
                            u"- [-] Skip the fair @cancelled 2026-10-28\n"_s, &error));
    m_index->update({u"Fair.md"_s});
    QCOMPARE(run([](auto &c) { return c.listTasks(false, u"cancelled"_s); }), 0);
    QVERIFY2(m_out.contains(u"2026-10-28\n  [-] Skip the fair\n"_s), qPrintable(m_out));
    QCOMPARE(run([](auto &c) { return c.listTasks(false, u"done"_s); }), 0);
    QVERIFY2(!m_out.contains(u"Skip the fair"_s), qPrintable(m_out));
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"cancelled"_s); }), 0);
    QCOMPARE(json().array().first()[u"title"_s].toString(), u"Skip the fair"_s);
    QVERIFY(json().array().first()[u"cancelled"_s].toBool());
    QCOMPARE(run([](auto &c) { return c.listTasks(false, {}, {}, {}, u"is:done fair"_s); }), 0);
    QVERIFY2(m_out.contains(u"  [-] Skip the fair\n"_s), qPrintable(m_out));
    QVERIFY2(!m_out.contains(u"[ ]"_s), qPrintable(m_out));
}

void TestVaultCommands::readsADashAsNot()
{
    const QList<QCommandLineOption> options{QCommandLineOption(u"json"_s),
                                            QCommandLineOption(u"vault"_s, {}, u"folder"_s),
                                            QCommandLineOption(QStringList{u"f"_s, u"follow"_s})};
    QCOMPARE(cli::negationsAsWords({u"jot"_s, u"--vault"_s, u"-x"_s, u"search"_s, u"ferry"_s,
                                    u"-draft"_s, u"--json"_s, u"-f"_s},
                                   options),
             (QStringList{u"jot"_s, u"--vault"_s, u"-x"_s, u"search"_s, u"ferry"_s, u"NOT"_s,
                          u"draft"_s, u"--json"_s, u"-f"_s}));
    // A phrase stays one; after --, and in other commands, nothing changes.
    QCOMPARE(
        cli::negationsAsWords({u"jot"_s, u"tasks"_s, u"-old dock"_s, u"--"_s, u"-a"_s}, options),
        (QStringList{u"jot"_s, u"tasks"_s, u"NOT"_s, u"\"old dock\""_s, u"--"_s, u"-a"_s}));
    QCOMPARE(cli::negationsAsWords({u"jot"_s, u"ls"_s, u"-draft"_s}, options),
             (QStringList{u"jot"_s, u"ls"_s, u"-draft"_s}));
}

void TestVaultCommands::syncsOnce()
{
    QCOMPARE(run([](auto &c) { return c.sync({}, false); }), 1);
    QVERIFY(m_err.contains(u"does not sync"_s));
    const QString nas = m_dir->filePath(u"nas"_s);
    QVERIFY(QDir().mkpath(nas));
    const QString remote = u"folder:"_s + nas;
    QCOMPARE(run([&remote](auto &c) { return c.sync(remote, true); }), 0);
    QVERIFY(json()[u"pushed"_s].toArray().contains(u"Inbox/Groceries.md"_s));
    QVERIFY(QFileInfo::exists(nas + u"/Inbox/Groceries.md"_s));

    // What arrives is indexed at once.
    QString error;
    QVERIFY(notefile::write(nas + u"/Arrived.md"_s, u"# Arrived\n"_s, &error));
    QCOMPARE(run([&remote](auto &c) { return c.sync(remote, false); }), 0);
    QVERIFY2(m_out.contains(u"1 brought here"_s), qPrintable(m_out));
    QVERIFY(m_index->note(u"Arrived.md"_s));
    // A folder that is not there says so.
    QCOMPARE(
        run([this](auto &c) { return c.sync(u"folder:"_s + m_dir->filePath(u"gone"_s), false); }),
        1);
    QVERIFY(m_err.contains(u"could not sync"_s));
}

void TestVaultCommands::addsAToDoToTheInbox()
{
    QCOMPARE(run([](auto &c) { return c.addTask(u"pay rent today #home"_s, true); }), 0);
    QCOMPARE(json()[u"path"_s].toString(), u"Inbox.md"_s);
    QCOMPARE(json()[u"due"_s].toString(), QDate::currentDate().toString(Qt::ISODate));
    QCOMPARE(run([](auto &c) { return c.addTask(u"buy rope"_s, false); }), 0);
    QCOMPARE(m_out, u"Inbox.md: - [ ] buy rope\n"_s);
    QString error;
    QCOMPARE(*notefile::read(m_vault->absolute(u"Inbox.md"_s), &error),
             u"- [ ] pay rent #home @due %1\n- [ ] buy rope\n"_s.arg(
                 QDate::currentDate().toString(Qt::ISODate)));
    // The index knows them at once.
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"today"_s, u"home"_s); }), 0);
    QCOMPARE(json().array().size(), 1);
    // The inbox view has both, and nothing from other notes.
    QCOMPARE(run([](auto &c) { return c.listTasks(true, u"inbox"_s); }), 0);
    QStringList inbox;
    for (const QJsonValue &each : json().array())
        inbox.append(each[u"title"_s].toString());
    QCOMPARE(inbox, (QStringList{u"pay rent #home"_s, u"buy rope"_s}));
    QCOMPARE(run([](auto &c) { return c.addTask({}, false); }), 2);
    // A vault from a newer Jot is only read.
    QVERIFY(QDir().mkpath(m_vault->absolute(u".jot"_s)));
    QVERIFY(notefile::write(m_vault->absolute(u".jot/vault.yaml"_s), u"format: 99\n"_s, &error));
    QCOMPARE(run([](auto &c) { return c.addTask(u"buy rope"_s, false); }), 1);
    QVERIFY(m_err.contains(u"newer Jot"_s));
    QCOMPARE(notefile::read(m_vault->absolute(u"Inbox.md"_s), &error)->count(u"buy rope"_s), 1);
}

void TestVaultCommands::opensANoteInTheApp()
{
    QString program;
    QStringList arguments;
    const auto launch = [&](const QString &p, const QStringList &a) {
        program = p;
        arguments = a;
        return true;
    };
    QCOMPARE(run([&](auto &c) { return c.open(u"ferrywoman"_s, u"/usr/bin/jot-gui"_s, launch); }),
             0);
    QCOMPARE(program, u"/usr/bin/jot-gui"_s);
    QCOMPARE(arguments, (QStringList{u"--vault"_s, m_vault->root(), u"--note"_s,
                                     u"Ashfall/Characters/Mara Vey.md"_s}));
    QCOMPARE(run([&](auto &c) { return c.open(u"qqqq"_s, u"/usr/bin/jot-gui"_s, launch); }), 1);
    QCOMPARE(run([&](auto &c) { return c.open(u"mara"_s, {}, launch); }), 1);
    QVERIFY(m_err.contains(u"not installed"_s));
    QCOMPARE(run([](auto &c) {
                 return c.open(u"mara"_s, u"/x"_s,
                               [](const QString &, const QStringList &) { return false; });
             }),
             1);
    QVERIFY(m_err.contains(u"could not start /x"_s));
}

void TestVaultCommands::listsTagsWithTheirNotes()
{
    QCOMPARE(run([](auto &c) { return c.listTags(true); }), 0);
    QHash<QString, int> notes;
    for (const QJsonValue &tag : json().array())
        notes.insert(tag[u"tag"_s].toString(), tag[u"notes"_s].toInt());
    QCOMPARE(notes.value(u"food"_s), 2);
    // A tag counts the notes with tags nested in it too.
    QVERIFY(notes.value(u"cast"_s) >= notes.value(u"cast/lead"_s) + 1);

    QCOMPARE(run([](auto &c) { return c.listTags(false); }), 0);
    QVERIFY2(m_out.contains(u"food  2"_s), qPrintable(m_out));

    // A tag only others are nested in is listed too.
    QString error;
    QVERIFY(notefile::write(m_vault->absolute(u"Idea.md"_s), u"#draft/old\n"_s, &error));
    m_index->refresh();
    QCOMPARE(run([](auto &c) { return c.listTags(false); }), 0);
    QVERIFY2(m_out.contains(u"draft  1\n"_s), qPrintable(m_out));
    QVERIFY2(m_out.contains(u"draft/old  1\n"_s), qPrintable(m_out));
}

void TestVaultCommands::importsAJoplinExportAfterADryRun()
{
    const QString times = u"user_created_time: 2026-10-01T09:00:00.000Z\n"
                          u"user_updated_time: 2026-10-02T10:00:00.000Z\nencryption_applied: 0\n"_s;
    const QString notebook = u"0123456789abcdef0123456789abcdef"_s;
    const QString jex = m_dir->filePath(u"travel.jex"_s);
    QFile file(jex);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(tar({
        {notebook + u".md"_s,
         item(u"Travel"_s, {},
              u"id: "_s + notebook + u"\n"_s + times + u"parent_id: \ntype_: 2"_s)},
        {u"n1.md"_s, item(u"Packing list"_s, u"- [ ] passport"_s,
                          u"id: fedcba9876543210fedcba9876543210\nparent_id: "_s + notebook +
                              u"\n"_s + times + u"latitude: 40.6\nlongitude: -73.9\ntype_: 1"_s)},
    }));
    file.close();

    QCOMPARE(run([&](auto &c) { return c.importJoplin(jex, u"From Joplin"_s, true, true); }), 0);
    const QJsonObject planned = json().object();
    QVERIFY(planned[u"dryRun"_s].toBool());
    QCOMPARE(planned[u"notes"_s].toArray().first()[u"outcome"_s].toString(), u"created"_s);
    QCOMPARE(planned[u"notes"_s].toArray().first()[u"path"_s].toString(),
             u"From Joplin/Travel/Packing list.md"_s);
    QVERIFY(!QFileInfo::exists(m_vault->absolute(u"From Joplin"_s)));

    QCOMPARE(run([&](auto &c) { return c.importJoplin(jex, u"From Joplin"_s, false, false); }), 0);
    QVERIFY2(m_out.contains(u"1 new note"_s), qPrintable(m_out));
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"From Joplin/Travel/Packing list.md"_s)));
    QString error;
    const QString text =
        notefile::read(m_vault->absolute(u"From Joplin/Travel/Packing list.md"_s), &error)
            .value_or(QString());
    QVERIFY(!text.contains(u"40.6"_s));
    // The index has it straight away, so ls and search find it.
    QCOMPARE(run([](auto &c) { return c.list(u"From Joplin/Travel"_s, {}, true); }), 0);
    QCOMPARE(json().array().size(), 1);

    QCOMPARE(run([&](auto &c) { return c.importJoplin(jex, u"From Joplin"_s, false, false); }), 0);
    QVERIFY2(m_out.contains(u"1 note unchanged since the last import"_s), qPrintable(m_out));

    QCOMPARE(run([](auto &c) { return c.importJoplin({}, {}, false, false); }), 2);
    // Named nothing, it reads the Joplin on this computer.
    const QString database = m_dir->filePath(u"home/.config/joplin-desktop/database.sqlite"_s);
    QVERIFY(QDir().mkpath(QFileInfo(database).path()));
    QCOMPARE(
        makeJoplinDatabase(
            database,
            {u"INSERT INTO notes (id, title, body) VALUES "
             "('00112233445566778899aabbccddeef0', 'Desk', 'Newer')"_s,
             u"INSERT INTO revisions (id, item_id, item_updated_time, body_diff) VALUES ('r1', "
             "'00112233445566778899aabbccddeef0', 1791796500000, "
             "'[{\"diffs\":[[1,\"Older\"]],\"start1\":0,\"start2\":0,\"length1\":0,"
             "\"length2\":5}]')"_s}),
        QString());
    QCOMPARE(run([](auto &c) { return c.importJoplin({}, {}, true, true); }), 0);
    QCOMPARE(json().object()[u"notes"_s].toArray().first()[u"path"_s].toString(), u"Desk.md"_s);
    QCOMPARE(json().object()[u"versions"_s].toInt(), 1);
    QCOMPARE(run([](auto &c) { return c.importJoplin({}, {}, true, false); }), 0);
    QVERIFY2(m_out.contains(u"Would import from the Joplin app on this computer"_s),
             qPrintable(m_out));
    QVERIFY2(m_out.contains(u"1 past version"_s), qPrintable(m_out));
    QCOMPARE(run([](auto &c) { return c.importJoplin(u"/no/such.jex"_s, {}, false, false); }), 1);
    QCOMPARE(run([&](auto &c) { return c.importJoplin(jex, u"../outside"_s, false, false); }), 2);

    // "." is the top of the vault, so its paths match an import without --notebook.
    const QString other = m_dir->filePath(u"other.jex"_s);
    QFile otherFile(other);
    QVERIFY(otherFile.open(QIODevice::WriteOnly));
    otherFile.write(tar(
        {{u"n2.md"_s, item(u"Loose note"_s, u"x"_s,
                           u"id: 00112233445566778899aabbccddeeff\n"_s + times + u"type_: 1"_s)}}));
    otherFile.close();
    QCOMPARE(run([&](auto &c) { return c.importJoplin(other, u"From Joplin/.."_s, true, true); }),
             0);
    QCOMPARE(json().object()[u"notes"_s].toArray().first()[u"path"_s].toString(),
             u"Loose note.md"_s);
}

QTEST_GUILESS_MAIN(TestVaultCommands)
#include "tst_vaultcommands.moc"
