#include "jot/VaultIndex.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include <utime.h>

using namespace jot;
using namespace Qt::StringLiterals;

class TestVaultIndex : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();
    void findsLinksThatFitTwoNotes();

    void readsTitlesTagsAndTasks();
    void refreshReadsOnlyWhatChanged();
    void dropsNotesThatAreGone();
    void searchesWordsAtTheStartOfWords();
    void indexesDataFilesByNameAndWords();
    void searchFiltersByTagFolderAndType();
    void searchRanksTitlesFirst();
    void searchStopsAtItsLimit();
    void searchTakesAwkwardInput();
    void searchReadsTheQueryLanguage();
    void searchFindsNotesByTheirAttachments();
    void resolvesLinksTheWayObsidianDoes();
    void backlinksFollowRenames();
    void listsUnresolvedLinks();
    void nestedTagsCountForTheirParents();
    void countsTagsWithTheParentsOfNestedOnes();
    void listsOpenTasksAndTaskNotes();
    void rebuildsAnIndexFromAnotherSchema();
    void sortsNotes();
    void readsToDoDatesAndLabels();

private:
    void write(const QString &path, const QString &text);
    void open();

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Vault> m_vault;
    std::unique_ptr<VaultIndex> m_index;
};

void TestVaultIndex::init()
{
    // The index logs what it could not store, so any warning is a failure here.
    QTest::failOnWarning(QRegularExpression(u".*"_s));
    m_dir = std::make_unique<QTemporaryDir>();
    m_vault = std::make_unique<Vault>(m_dir->filePath(u"vault"_s));
    QVERIFY(QDir().mkpath(m_vault->root()));
}

void TestVaultIndex::cleanup()
{
    m_index.reset();
}

void TestVaultIndex::write(const QString &path, const QString &text)
{
    const QString file = m_vault->absolute(path);
    QVERIFY(QDir().mkpath(QFileInfo(file).path()));
    QString error;
    QVERIFY2(notefile::write(file, text, &error), qPrintable(error));
}

void TestVaultIndex::open()
{
    m_index = std::make_unique<VaultIndex>(*m_vault, m_dir->filePath(u"index.sqlite"_s));
    QString error;
    QVERIFY2(m_index->open(&error), qPrintable(error));
    m_index->refresh();
}

void TestVaultIndex::readsTitlesTagsAndTasks()
{
    write(u"Cast/Mara.md"_s, u"---\ntitle: Mara Vey\ntags: [ashfall, \"#cast/lead\"]\n"
                             u"aliases:\n  - the Ferrywoman\ntype: character\n---\n"
                             u"Keeps the #ferry log.\n"_s);
    write(u"Errand.md"_s, u"---\ntask: Open\ndue: 2026-10-20\n---\nBuy paper\n"_s);
    write(u"Plain.md"_s, u"Just text\n"_s);
    open();

    QCOMPARE(m_index->noteCount(), 3);
    const NoteInfo mara = *m_index->note(u"Cast/Mara.md"_s);
    QCOMPARE(mara.title, u"Mara Vey"_s);
    QCOMPARE(mara.tags, (QStringList{u"ashfall"_s, u"cast/lead"_s, u"ferry"_s}));
    QCOMPARE(mara.aliases, QStringList{u"the Ferrywoman"_s});
    QCOMPARE(mara.type, u"character"_s);
    QCOMPARE(m_index->note(u"Plain.md"_s)->title, u"Plain"_s);
    QVERIFY(m_index->note(u"Plain.md"_s)->modified > 0);
    QCOMPARE(m_index->notesIn(u"Cast"_s).size(), 1);
    QCOMPARE(m_index->notesIn(u"Ca"_s).size(), 0);
    QCOMPARE(m_index->notesIn({}).size(), 3);
    QCOMPARE(m_index->noteCounts().value(u"Cast"_s), 1);
    QVERIFY(!m_index->note(u"Missing.md"_s));
}

void TestVaultIndex::refreshReadsOnlyWhatChanged()
{
    write(u"A.md"_s, u"a\n"_s);
    write(u"B.md"_s, u"b\n"_s);
    open();
    QCOMPARE(m_index->refresh(), QStringList());

    write(u"B.md"_s, u"b, changed\n"_s);
    QCOMPARE(m_index->refresh(), QStringList{u"B.md"_s});
    QCOMPARE(m_index->search(u"changed"_s).size(), 1);

    // The same size and a new time is a change too, as a quick edit can be.
    write(u"A.md"_s, u"z\n"_s);
    struct utimbuf times{1000, 1000};
    QVERIFY(::utime(QFile::encodeName(m_vault->absolute(u"A.md"_s)).constData(), &times) == 0);
    QCOMPARE(m_index->refresh(), QStringList{u"A.md"_s});
}

void TestVaultIndex::dropsNotesThatAreGone()
{
    write(u"Gone.md"_s, u"#tag [k](Kept.md)\n- [ ] task\n"_s);
    write(u"Kept.md"_s, u"kept\n"_s);
    open();
    QVERIFY(QFile::remove(m_vault->absolute(u"Gone.md"_s)));
    QCOMPARE(m_index->refresh(), QStringList{u"Gone.md"_s});
    QCOMPARE(m_index->noteCount(), 1);
    QVERIFY(m_index->tags().isEmpty());
    QVERIFY(m_index->backlinks(u"Kept.md"_s).isEmpty());
    QVERIFY(m_index->openTasks().isEmpty());
    QVERIFY(m_index->search(u"task"_s).isEmpty());
}

void TestVaultIndex::searchesWordsAtTheStartOfWords()
{
    write(u"Ferry.md"_s, u"The ferrywoman crossed the río at dawn.\n"_s);
    write(u"Other.md"_s, u"Nothing about boats.\n"_s);
    open();

    QCOMPARE(m_index->search(u"ferryw"_s).size(), 1);
    QCOMPARE(m_index->search(u"rio dawn"_s).size(), 1); // diacritics ignored, every word needed
    QCOMPARE(m_index->search(u"rio boats"_s).size(), 0);
    QCOMPARE(m_index->search(u"oman"_s).size(), 0); // words match from their start
    const SearchHit hit = m_index->search(u"dawn"_s).first();
    // Dated as the list dates notes, by when the file last changed.
    const QList<NoteInfo> notes = m_index->notesIn({});
    QCOMPARE(hit.modified, std::ranges::find(notes, hit.path, &NoteInfo::path)->modified);
    QVERIFY(hit.modified > 0);
    QCOMPARE(hit.path, u"Ferry.md"_s);
    QVERIFY2(hit.snippet.contains(u"<mark>dawn</mark>"_s), qPrintable(hit.snippet));
}

void TestVaultIndex::indexesDataFilesByNameAndWords()
{
    write(u"data/cast.json"_s, u"[{\"name\": \"Mara\", \"role\": \"ferrywoman\"}]\n"_s);
    write(u"Ferry.md"_s, u"Links to [the cast](data/cast.json) and [again](/data/cast.json).\n"_s);
    open();

    const std::optional<NoteInfo> info = m_index->note(u"data/cast.json"_s);
    QVERIFY(info);
    QCOMPARE(info->title, u"cast.json"_s);
    QVERIFY(info->tags.isEmpty());
    QCOMPARE(m_index->search(u"ferryw"_s).size(), 1);
    QCOMPARE(m_index->search(u"ferryw"_s).first().path, u"data/cast.json"_s);
    QCOMPARE(m_index->noteCounts().value(u"data"_s), 1);
    QCOMPARE(m_index->backlinks(u"data/cast.json"_s).size(), 2);
}

void TestVaultIndex::searchFiltersByTagFolderAndType()
{
    write(u"Ashfall/Mara.md"_s, u"---\ntype: Character\ntags: [cast/lead]\n---\nferry\n"_s);
    write(u"Ashfall/Soren.md"_s, u"---\ntype: character\n---\nferry #cast\n"_s);
    write(u"Notes/Errand.md"_s, u"---\ntask: open\n---\nferry ticket\n"_s);
    open();

    const auto paths = [this](const QString &query) {
        QStringList found;
        for (const SearchHit &hit : m_index->search(query))
            found.append(hit.path);
        found.sort();
        return found;
    };
    QCOMPARE(paths(u"ferry tag:cast"_s),
             (QStringList{u"Ashfall/Mara.md"_s, u"Ashfall/Soren.md"_s}));
    QCOMPARE(paths(u"tag:cast/lead"_s), QStringList{u"Ashfall/Mara.md"_s});
    QCOMPARE(paths(u"ferry in:Notes"_s), QStringList{u"Notes/Errand.md"_s});
    // Any front matter key is a filter too, its value in any case.
    QCOMPARE(paths(u"task:open"_s), QStringList{u"Notes/Errand.md"_s});
    QCOMPARE(paths(u"task:OPEN ferry"_s), QStringList{u"Notes/Errand.md"_s});
    QVERIFY(m_index->propertyKeys().contains(u"task"_s));
    QVERIFY(m_index->propertyKeys().contains(u"type"_s));
    QCOMPARE(paths(u"type:character"_s),
             (QStringList{u"Ashfall/Mara.md"_s, u"Ashfall/Soren.md"_s}));
    QCOMPARE(paths(u"in:Ash"_s), QStringList());
}

void TestVaultIndex::searchRanksTitlesFirst()
{
    write(u"Notes about many things.md"_s, u"Ferry ferry ferry, and the ferry again.\n"_s);
    write(u"Ferry.md"_s, u"A crossing.\n"_s);
    open();
    QCOMPARE(m_index->search(u"ferry"_s).first().path, u"Ferry.md"_s);
}

void TestVaultIndex::searchStopsAtItsLimit()
{
    for (int i = 0; i < 5; ++i)
        write(u"Ferry %1.md"_s.arg(i), u"ferry %1\n"_s.arg(i));
    write(u"The Ferry.md"_s, u"A crossing.\n"_s);
    open();
    // The best matches first, the title counting most, cut at the limit.
    const QList<SearchHit> three = m_index->search(u"ferry"_s, 3);
    QCOMPARE(three.size(), 3);
    QCOMPARE(m_index->search(u"ferry"_s).size(), 6);
    // Without words to rank them, by title.
    const QList<SearchHit> sorted = m_index->search(u"ferry sort:title"_s, 2);
    QCOMPARE(sorted.first().title, u"Ferry 0"_s);
    QCOMPARE(sorted.last().title, u"Ferry 1"_s);
    QCOMPARE(sorted.first().type, QString());
    QVERIFY(VaultIndex::kSearchLimit >= 10000);
}

void TestVaultIndex::searchTakesAwkwardInput()
{
    write(u"A.md"_s, u"Say \"hi\" AND NOT: (this) * near\n"_s);
    open();
    // Words that mean something to FTS5 are only words here, and nothing throws.
    for (const QString &query : {u"\"hi"_s, u"AND"_s, u"NOT:"_s, u"(this)"_s, u"*"_s, u"\""_s,
                                 u"NEAR(a b)"_s, u"tag:"_s, QString()})
        (void)m_index->search(query);
    QCOMPARE(m_index->search(u"AND NOT"_s).size(), 1);
    QCOMPARE(m_index->search(u"\"say hi\""_s).size(), 1);
}

void TestVaultIndex::searchFindsNotesByTheirAttachments()
{
    write(u"Map.md"_s, u"![](Map.assets/coast.png)\n"_s);
    write(u"Map.assets/coast.png"_s, u"png"_s);
    write(u"Trip.md"_s, u"[ticket](Trip.assets/ticket.PDF) and [list](Trip.assets/list.docx)\n"_s);
    write(u"Trip.assets/ticket.PDF"_s, u"pdf"_s);
    write(u"Trip.assets/list.docx"_s, u"docx"_s);
    // A note and a data file linked are not attachments, nor is a link to nothing.
    write(u"Notes.md"_s, u"[Map](Map.md), [rates](rates.csv) and [gone](gone.png)\n"_s);
    write(u"rates.csv"_s, u"a,b\n"_s);
    open();
    const auto sorted = [&](const QString &text) {
        QStringList found;
        for (const SearchHit &hit : m_index->search(parseSearch(text, QDate(2026, 12, 2))))
            found.append(hit.path);
        found.sort();
        return found;
    };
    QCOMPARE(sorted(u"has:attachment"_s), (QStringList{u"Map.md"_s, u"Trip.md"_s}));
    QCOMPARE(sorted(u"has:image"_s), QStringList{u"Map.md"_s});
    QCOMPARE(sorted(u"has:pdf"_s), QStringList{u"Trip.md"_s});
    QCOMPARE(sorted(u"has:.docx"_s), QStringList{u"Trip.md"_s});
    QCOMPARE(sorted(u"has:.pdf"_s), QStringList{u"Trip.md"_s});
    // The data file is listed as well, with nothing attached.
    QCOMPARE(sorted(u"-has:attachment"_s), (QStringList{u"Notes.md"_s, u"rates.csv"_s}));
    QVERIFY(sorted(u"has:video"_s).isEmpty());
}

void TestVaultIndex::searchReadsTheQueryLanguage()
{
    write(u"Ashfall/Mara.md"_s, u"---\ncreated: 2026-03-02\nstatus: draft\ntags: [cast]\n"
                                u"aliases: [The Boatman]\n---\nThe ferry crossing\n"_s);
    write(u"Ashfall/Soren.md"_s,
          u"---\ncreated: 2026-06-10\nstatus: done\n---\nA lantern and a ferry\n"_s);
    write(u"Errands.md"_s, u"---\ndue: 2026-11-30\n---\nBuy a lantern #shop\n"_s);
    open();
    const QDate today(2026, 11, 29);
    const auto paths = [&](const QString &text) {
        QStringList found;
        const SearchQuery query = parseSearch(text, today, m_index->propertyKeys());
        for (const SearchHit &hit : m_index->search(query))
            found.append(hit.path);
        return found;
    };
    const auto sorted = [&](const QString &text) {
        QStringList found = paths(text);
        found.sort();
        return found;
    };
    // OR joins the terms on either side; NOT, or -, leaves notes out.
    QCOMPARE(sorted(u"crossing OR lantern"_s),
             (QStringList{u"Ashfall/Mara.md"_s, u"Ashfall/Soren.md"_s, u"Errands.md"_s}));
    QCOMPARE(sorted(u"ferry NOT lantern"_s), QStringList{u"Ashfall/Mara.md"_s});
    QCOMPARE(sorted(u"ferry -lantern"_s), QStringList{u"Ashfall/Mara.md"_s});
    QCOMPARE(sorted(u"#shop"_s), QStringList{u"Errands.md"_s});
    QCOMPARE(sorted(u"-#cast in:Ashfall"_s), QStringList{u"Ashfall/Soren.md"_s});
    // Front matter keys, dates and ranges.
    QCOMPARE(sorted(u"status:draft OR status:done"_s),
             (QStringList{u"Ashfall/Mara.md"_s, u"Ashfall/Soren.md"_s}));
    QCOMPARE(sorted(u"created:2026-03"_s), QStringList{u"Ashfall/Mara.md"_s});
    QCOMPARE(sorted(u"created:>=2026-06 in:Ashfall"_s), QStringList{u"Ashfall/Soren.md"_s});
    QCOMPARE(sorted(u"due:..tomorrow"_s), QStringList{u"Errands.md"_s});
    QCOMPARE(sorted(u"due:today"_s), QStringList());
    // title: reads the title, from the front matter or the file's name, and the aliases.
    QCOMPARE(sorted(u"title:sor"_s), QStringList{u"Ashfall/Soren.md"_s});
    QCOMPARE(sorted(u"title:err"_s), QStringList{u"Errands.md"_s});
    QCOMPARE(sorted(u"title:rands"_s), QStringList());
    QCOMPARE(sorted(u"title:boatman"_s), QStringList{u"Ashfall/Mara.md"_s});
    QVERIFY(parseSearch(u"title:x"_s, today, m_index->propertyKeys()).problems.isEmpty());
    // What only a to-do has, no note does.
    QCOMPARE(sorted(u"is:open"_s), QStringList());
    QCOMPARE(sorted(u"p:1"_s), QStringList());
    // A key no note has is no filter, and not words either.
    QCOMPARE(paths(u"mood:happy"_s), QStringList());
    QCOMPARE(parseSearch(u"mood:happy"_s, today, m_index->propertyKeys()).problems.size(), 1);
    // In the order asked for.
    QCOMPARE(paths(u"lantern OR ferry sort:title"_s),
             (QStringList{u"Errands.md"_s, u"Ashfall/Mara.md"_s, u"Ashfall/Soren.md"_s}));
    QCOMPARE(paths(u"in:Ashfall sort:created"_s),
             (QStringList{u"Ashfall/Soren.md"_s, u"Ashfall/Mara.md"_s}));
}

void TestVaultIndex::findsLinksThatFitTwoNotes()
{
    write(u"Top.md"_s, u"top"_s);
    write(u"Ashfall/Ideas.md"_s, u"a"_s);
    write(u"Recipes/Ideas.md"_s, u"b"_s);
    write(u"Archive/Old/Ideas.md"_s, u"c"_s);
    write(u"Ashfall/Plan.md"_s, u"plan"_s);
    open();
    // Two at the same depth, neither beside the linking note, fit equally well.
    QCOMPARE(m_index->ambiguousTargets(u"Ideas"_s, u"Top.md"_s),
             (QStringList{u"Ashfall/Ideas.md"_s, u"Recipes/Ideas.md"_s}));
    QCOMPARE(m_index->ambiguousTargets(u"Ideas.md#plan"_s, u"Top.md"_s).size(), 2);
    // One beside it, a path, a name only one note has, or a web address, fit one.
    QVERIFY(m_index->ambiguousTargets(u"Ideas"_s, u"Ashfall/Plan.md"_s).isEmpty());
    QVERIFY(m_index->ambiguousTargets(u"Recipes/Ideas.md"_s, u"Top.md"_s).isEmpty());
    QVERIFY(m_index->ambiguousTargets(u"Plan"_s, u"Top.md"_s).isEmpty());
    QVERIFY(m_index->ambiguousTargets(u"https://example.org/Ideas"_s, u"Top.md"_s).isEmpty());
    // A note added since is counted.
    write(u"Ideas.md"_s, u"root"_s);
    m_index->update({u"Ideas.md"_s});
    QVERIFY(m_index->ambiguousTargets(u"Ideas"_s, u"Top.md"_s).isEmpty());
}

void TestVaultIndex::resolvesLinksTheWayObsidianDoes()
{
    write(u"Cast/Mara.md"_s, u"---\naliases: [the Ferrywoman]\n---\n"_s);
    write(u"Cast/Soren.md"_s, u"brother\n"_s);
    write(u"Old/Soren.md"_s, u"an older Soren\n"_s);
    write(u"Places/The Ferry.md"_s, u"ferry\n"_s);
    write(u"Cast/Mara.assets/sketch.png"_s, u"png\n"_s);
    write(u"Cast/Notes.md"_s, u"notes\n"_s);
    open();

    const QString from = u"Cast/Notes.md"_s;
    QCOMPARE(m_index->resolve(u"Mara"_s, from), u"Cast/Mara.md"_s);
    QCOMPARE(m_index->resolve(u"mara"_s, from), u"Cast/Mara.md"_s);
    QCOMPARE(m_index->resolve(u"Mara#Voice"_s, from), u"Cast/Mara.md"_s);
    QCOMPARE(m_index->resolve(u"Mara.md"_s, from), u"Cast/Mara.md"_s);
    // Same folder wins, then the shortest path.
    QCOMPARE(m_index->resolve(u"Soren"_s, from), u"Cast/Soren.md"_s);
    QCOMPARE(m_index->resolve(u"Soren"_s, u"Places/x.md"_s), u"Old/Soren.md"_s);
    QCOMPARE(m_index->resolve(u"Old/Soren"_s, from), u"Old/Soren.md"_s);
    QCOMPARE(m_index->resolve(u"../Places/The%20Ferry.md"_s, from), u"Places/The Ferry.md"_s);
    QCOMPARE(m_index->resolve(u"The Ferry"_s, from), u"Places/The Ferry.md"_s);
    QCOMPARE(m_index->resolve(u"Mara.assets/sketch.png"_s, from), u"Cast/Mara.assets/sketch.png"_s);
    // A leading slash is from the vault's root, never the note's folder.
    QCOMPARE(m_index->resolve(u"/Places/The%20Ferry.md"_s, from), u"Places/The Ferry.md"_s);
    QCOMPARE(m_index->resolve(u"/Cast/Mara.assets/sketch.png"_s, from),
             u"Cast/Mara.assets/sketch.png"_s);
    QCOMPARE(m_index->resolve(u"/Nobody.md"_s, from), QString());
    // A dotted note name is a note, even beside a file of that name.
    write(u"Cast/v1.2 plan.md"_s, u"plan\n"_s);
    write(u"Cast/v1.2 plan"_s, u"stray\n"_s);
    m_index->update({u"Cast/v1.2 plan.md"_s});
    QCOMPARE(m_index->resolve(u"v1.2 plan"_s, from), u"Cast/v1.2 plan.md"_s);
    // An attachment by name alone, from its own note.
    QCOMPARE(m_index->resolve(u"sketch.png"_s, u"Cast/Mara.md"_s),
             u"Cast/Mara.assets/sketch.png"_s);
    QCOMPARE(m_index->resolve(u"the ferrywoman"_s, from), u"Cast/Mara.md"_s);
    QCOMPARE(m_index->resolve(u"#Heading"_s, from), from);
    QCOMPARE(m_index->resolve(u"Nobody"_s, from), QString());
    QCOMPARE(m_index->resolve(u"Cast"_s, from), QString()); // a folder is not a note
    QCOMPARE(m_index->resolve(u"../../outside.md"_s, from), QString());
}

void TestVaultIndex::backlinksFollowRenames()
{
    write(u"Mara.md"_s, u"mara\n"_s);
    write(u"Scene.md"_s, u"line one\n[m](Mara.md) and [root](/Mara.md) but not [[Mara]]\n"_s);
    write(u"Other.md"_s, u"[her](Mara.md)\n"_s);
    open();

    QList<NoteLink> links = m_index->backlinks(u"Mara.md"_s);
    QCOMPARE(links.size(), 3);
    QCOMPARE(links.first(), (NoteLink{u"Other.md"_s, u"Mara.md"_s, u"Mara.md"_s, u"link"_s, 1}));
    QCOMPARE(links.at(1).line, 2);

    // Moved into a folder, every link still finds it by name.
    QVERIFY(QDir().mkpath(m_vault->absolute(u"Cast"_s)));
    QVERIFY(QFile::rename(m_vault->absolute(u"Mara.md"_s), m_vault->absolute(u"Cast/Mara.md"_s)));
    m_index->update({u"Mara.md"_s, u"Cast/Mara.md"_s});
    QVERIFY(m_index->backlinks(u"Mara.md"_s).isEmpty());
    links = m_index->backlinks(u"Cast/Mara.md"_s);
    QCOMPARE(links.size(), 3);
    QCOMPARE(links.first().source, u"Other.md"_s);
}

void TestVaultIndex::listsUnresolvedLinks()
{
    write(u"A.md"_s, u"[s](Someday.md) and [a](A.md)\n"_s);
    open();
    const QList<NoteLink> missing = m_index->unresolved();
    QCOMPARE(missing.size(), 1);
    QCOMPARE(missing.first().raw, u"Someday.md"_s);

    write(u"Someday.md"_s, u"now it exists\n"_s);
    m_index->update({u"Someday.md"_s});
    QVERIFY(m_index->unresolved().isEmpty());
    QCOMPARE(m_index->backlinks(u"Someday.md"_s).size(), 1);
    // A note read after others keeps its own search text.
    QCOMPARE(m_index->search(u"exists"_s).size(), 1);
    QCOMPARE(m_index->search(u"exists"_s).first().path, u"Someday.md"_s);
    // A note's links to itself are not backlinks.
    QVERIFY(m_index->backlinks(u"A.md"_s).isEmpty());
}

void TestVaultIndex::nestedTagsCountForTheirParents()
{
    write(u"A.md"_s, u"#novel/ch1\n"_s);
    write(u"B.md"_s, u"#novel\n"_s);
    write(u"C.md"_s, u"#novelette\n"_s);
    open();
    QCOMPARE(m_index->tags(), (QStringList{u"novel"_s, u"novel/ch1"_s, u"novelette"_s}));
    QCOMPARE(m_index->tagged(u"novel"_s), (QStringList{u"A.md"_s, u"B.md"_s}));
    QCOMPARE(m_index->tagged(u"NOVEL/ch1"_s), QStringList{u"A.md"_s});
}

void TestVaultIndex::countsTagsWithTheParentsOfNestedOnes()
{
    write(u"A.md"_s, u"#novel/ch10 #novel/ch2\n"_s);
    write(u"B.md"_s, u"---\ntags: [Novel/ch2, draft/old/rejected]\n---\n"_s);
    write(u"C.md"_s, u"#novelette\n"_s);
    open();
    // Parents first, numbers in order, case aside; draft and draft/old are no note's own tags.
    QCOMPARE(m_index->tagCounts(), (QList<TagCount>{{u"draft"_s, 1},
                                                    {u"draft/old"_s, 1},
                                                    {u"draft/old/rejected"_s, 1},
                                                    {u"novel"_s, 2},
                                                    {u"novel/ch2"_s, 2},
                                                    {u"novel/ch10"_s, 1},
                                                    {u"novelette"_s, 1}}));
}

void TestVaultIndex::listsOpenTasksAndTaskNotes()
{
    write(u"Shop.md"_s, u"- [ ] paper\n- [x] pens\n- [ ] ink\n"_s);
    write(u"Later.md"_s, u"---\ntask: open\n---\n"_s);
    write(u"Soon.md"_s, u"---\ntask: open\ndue: 2026-10-15\n---\n"_s);
    write(u"Done.md"_s, u"---\ntask: done\n---\n"_s);
    open();

    QCOMPARE(m_index->openTasks(),
             (QList<NoteTask>{{u"Shop.md"_s, 1, false, u"paper"_s, readTaskLine(u"paper"_s)},
                              {u"Shop.md"_s, 3, false, u"ink"_s, readTaskLine(u"ink"_s)}}));
    // Notes with task front matter are notes; only checkboxes are to-dos.
    QCOMPARE(m_index->doneTasks().size(), 1);
}

void TestVaultIndex::rebuildsAnIndexFromAnotherSchema()
{
    write(u"A.md"_s, u"a\n"_s);
    open();
    m_index.reset();
    {
        // Stand in for an index an older Jot left behind.
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"old"_s);
        db.setDatabaseName(m_dir->filePath(u"index.sqlite"_s));
        QVERIFY(db.open());
        QSqlQuery(u"PRAGMA user_version = 99"_s, db);
        db.close();
    }
    QSqlDatabase::removeDatabase(u"old"_s);
    open();
    QCOMPARE(m_index->noteCount(), 1);
}

void TestVaultIndex::sortsNotes()
{
    const qint64 day = 24LL * 3600 * 1000 * 1000000;
    const qint64 oct1 = 1790812800000LL * 1000000; // 2026-10-01
    const auto info = [](const QString &path, const QString &title, const QString &created,
                         qint64 modified) {
        NoteInfo note;
        note.path = path;
        note.title = title;
        note.created = created;
        note.modified = modified;
        return note;
    };
    QList<NoteInfo> notes = {
        info(u"b.md"_s, u"Ch 10"_s, u"2026-09-01"_s, oct1),
        info(u"a.md"_s, u"Ch 2"_s, u"2026-10-05T08:00:00Z"_s, oct1 - day),
        // Without a creation time, when it last changed stands in.
        info(u"c.md"_s, u"Alpha"_s, {}, oct1 + day),
    };
    const auto paths = [&] {
        QStringList found;
        for (const NoteInfo &note : std::as_const(notes))
            found << note.path;
        return found;
    };
    sortNotes(notes, u"updated"_s);
    QCOMPARE(paths(), (QStringList{u"c.md"_s, u"b.md"_s, u"a.md"_s}));
    sortNotes(notes, u"created"_s);
    QCOMPARE(paths(), (QStringList{u"a.md"_s, u"c.md"_s, u"b.md"_s}));
    sortNotes(notes, u"title"_s);
    QCOMPARE(paths(), (QStringList{u"c.md"_s, u"a.md"_s, u"b.md"_s}));
    // With "-" before it, each goes the other way round.
    sortNotes(notes, u"-title"_s);
    QCOMPARE(paths(), (QStringList{u"b.md"_s, u"a.md"_s, u"c.md"_s}));
    sortNotes(notes, u"-updated"_s);
    QCOMPARE(paths(), (QStringList{u"a.md"_s, u"b.md"_s, u"c.md"_s}));
}

void TestVaultIndex::readsToDoDatesAndLabels()
{
    write(u"Calls.md"_s, u"- [ ] Call Soren #calls @due 2026-10-29 14:00\n"
                         "- [x] Call Mara @done 2026-10-27\n"
                         "- [ ] Water plants @weekly @due 2026-10-30\n"_s);
    write(u"Taxes.md"_s,
          u"---\ntask: open\ndue: 2026-11-15\nrepeat: every year\npriority: P2\n---\n"_s);
    open();
    const QList<NoteTask> tasks = m_index->openTasks();
    QCOMPARE(tasks.size(), 2);
    QCOMPARE(tasks.at(0).parts.title, u"Call Soren #calls"_s);
    QCOMPARE(tasks.at(0).parts.due, u"2026-10-29T14:00"_s);
    QCOMPARE(tasks.at(1).parts.repeat, u"every week"_s);
}

QTEST_GUILESS_MAIN(TestVaultIndex)
#include "tst_vaultindex.moc"
