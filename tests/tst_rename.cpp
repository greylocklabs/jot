#include "jot/Rename.h"

#include "jot/Layout.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestRename : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void retargetsInTheStyleWritten_data();
    void retargetsInTheStyleWritten();
    void rewritesLinksThatReachedTheNote();
    void leavesOtherLinksAndCodeAlone();
    void keepsTheMovedNotesOwnPathsWorking();
    void reportsWhatItWrote();
    void followsLinksIntoItsAttachments();
    void parenthesesStayInsideTheLink();
    void movesANotebookAndKeepsItsLinksWorking();
    void refusesToMoveANotebookIntoItself();
    void aMovedNotebookKeepsItsEmoji();
    void rewritesLinksInTextMovedToAnotherNote();
    void rewritesDataFilesLinks();
    void rewritesFrontMatterLinks();

private:
    void write(const QString &path, const QString &text);
    QString read(const QString &path);
    void open();

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Vault> m_vault;
    std::unique_ptr<VaultIndex> m_index;
};

void TestRename::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    m_vault = std::make_unique<Vault>(m_dir->filePath(u"vault"_s));
    QVERIFY(QDir().mkpath(m_vault->root()));
}

void TestRename::cleanup()
{
    m_index.reset();
}

void TestRename::write(const QString &path, const QString &text)
{
    QVERIFY(QDir().mkpath(QFileInfo(m_vault->absolute(path)).path()));
    QString error;
    QVERIFY2(notefile::write(m_vault->absolute(path), text, &error), qPrintable(error));
}

QString TestRename::read(const QString &path)
{
    QString error;
    return notefile::read(m_vault->absolute(path), &error).value_or(error);
}

void TestRename::open()
{
    m_index = std::make_unique<VaultIndex>(*m_vault, m_dir->filePath(u"index.sqlite"_s));
    QString error;
    QVERIFY2(m_index->open(&error), qPrintable(error));
    m_index->refresh();
}

void TestRename::retargetsInTheStyleWritten_data()
{
    QTest::addColumn<QString>("raw");
    QTest::addColumn<QString>("source");
    QTest::addColumn<QString>("to");
    QTest::addColumn<QString>("expected");
    QTest::newRow("beside") << u"Mara.md"_s << u"Scene.md"_s << u"Cast/Mara.md"_s
                            << u"Cast/Mara.md"_s;
    QTest::newRow("up") << u"../Mara.md"_s << u"Acts/Scene.md"_s << u"Cast/Mara.md"_s
                        << u"../Cast/Mara.md"_s;
    QTest::newRow("no extension") << u"Mara"_s << u"Scene.md"_s << u"Cast/Mara.md"_s
                                  << u"Cast/Mara"_s;
    QTest::newRow("heading") << u"Mara.md#voice"_s << u"Scene.md"_s << u"Cast/Mara Vey.md"_s
                             << u"Cast/Mara Vey.md#voice"_s;
    QTest::newRow("from the root")
        << u"/Mara.md"_s << u"Acts/Scene.md"_s << u"Cast/Mara.md"_s << u"/Cast/Mara.md"_s;
    // A hash in the new name is the name's own; the heading after it stays an anchor.
    QTest::newRow("hash in the name") << u"Mara.md#voice"_s << u"Scene.md"_s
                                      << u"Cast/Chapter #1.md"_s << u"Cast/Chapter %231.md#voice"_s;
}

void TestRename::retargetsInTheStyleWritten()
{
    QFETCH(QString, raw);
    QFETCH(QString, source);
    QFETCH(QString, to);
    QFETCH(QString, expected);
    QCOMPARE(retarget(raw, source, to), expected);
}

void TestRename::rewritesLinksThatReachedTheNote()
{
    write(u"Mara.md"_s, u"mara\n"_s);
    write(u"Scene.md"_s,
          u"---\ntitle: Scene [x](Mara.md)\n---\n[Mara](Mara.md), [her](Mara.md#voice), "
          u"[root](/Mara.md)\nand [the ferrywoman](Mara.md)\n"_s);
    write(u"Acts/One.md"_s, u"[up](../Mara.md)\n"_s);
    open();

    QString error;
    const std::optional<QStringList> rewritten =
        renameNote(*m_vault, *m_index, u"Mara.md"_s, u"Cast/Mara Vey.md"_s, &error);
    QVERIFY2(rewritten, qPrintable(error));
    QCOMPARE(*rewritten, (QStringList{u"Acts/One.md"_s, u"Scene.md"_s}));
    // Front matter is the user's, not a link.
    QCOMPARE(read(u"Scene.md"_s),
             u"---\ntitle: Scene [x](Mara.md)\n---\n[Mara](Cast/Mara%20Vey.md), "
             u"[her](Cast/Mara%20Vey.md#voice), [root](/Cast/Mara%20Vey.md)\n"
             u"and [the ferrywoman](Cast/Mara%20Vey.md)\n"_s);
    QCOMPARE(read(u"Acts/One.md"_s), u"[up](../Cast/Mara%20Vey.md)\n"_s);
    QCOMPARE(m_index->backlinks(u"Cast/Mara Vey.md"_s).size(), 5);
    QVERIFY(m_index->unresolved().isEmpty());
}

void TestRename::leavesOtherLinksAndCodeAlone()
{
    write(u"Mara.md"_s, u"mara\n"_s);
    write(u"Old/Mara.md"_s, u"another Mara\n"_s);
    write(u"Scene.md"_s,
          u"[o](Old/Mara.md) `[m](Mara.md)`\n```\n[m](Mara.md)\n```\n[m](Mara.md) [[Mara]]\n"_s);
    open();

    QString error;
    QVERIFY(renameNote(*m_vault, *m_index, u"Mara.md"_s, u"Mara Vey.md"_s, &error));
    // Code, and a wikilink, which is only words, stay as written.
    QCOMPARE(read(u"Scene.md"_s),
             u"[o](Old/Mara.md) `[m](Mara.md)`\n```\n[m](Mara.md)\n```\n[m](Mara%20Vey.md) "
             u"[[Mara]]\n"_s);
}

void TestRename::keepsTheMovedNotesOwnPathsWorking()
{
    write(u"Mara.md"_s, u"[ferry](Places/Ferry.md), [by name](Ferry.md), [self](Mara.md#top)\n"_s);
    write(u"Places/Ferry.md"_s, u"ferry\n"_s);
    open();

    QString error;
    QVERIFY(renameNote(*m_vault, *m_index, u"Mara.md"_s, u"Cast/Mara.md"_s, &error));
    QCOMPARE(
        read(u"Cast/Mara.md"_s),
        u"[ferry](../Places/Ferry.md), [by name](../Places/Ferry.md), [self](Mara.md#top)\n"_s);
    QVERIFY(m_index->unresolved().isEmpty());
}

void TestRename::followsLinksIntoItsAttachments()
{
    write(u"Mara.md"_s, u"![sketch](Mara.assets/sketch.png)\n"_s);
    write(u"Mara.assets/sketch.png"_s, u"png"_s);
    write(u"Places/Scene.md"_s, u"![s](../Mara.assets/sketch.png) and [Mara](../Mara.md)\n"_s);
    // Linking only the attachment, not the note.
    write(u"Gallery.md"_s, u"![s](Mara.assets/sketch.png)\n"_s);
    write(u"Other.md"_s, u"![x](Other.assets/x.png)\n"_s);
    write(u"Other.assets/x.png"_s, u"png"_s);
    open();

    QString error;
    const std::optional<QStringList> written =
        renameNote(*m_vault, *m_index, u"Mara.md"_s, u"Cast/Mara Vell.md"_s, &error);
    QVERIFY2(written, qPrintable(error));
    QCOMPARE(*written, (QStringList{u"Gallery.md"_s, u"Places/Scene.md"_s}));
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Cast/Mara Vell.assets/sketch.png"_s)));
    QCOMPARE(read(u"Cast/Mara Vell.md"_s), u"![sketch](Mara%20Vell.assets/sketch.png)\n"_s);
    QCOMPARE(read(u"Places/Scene.md"_s),
             u"![s](../Cast/Mara%20Vell.assets/sketch.png) and [Mara](../Cast/Mara%20Vell.md)\n"_s);
    QCOMPARE(read(u"Gallery.md"_s), u"![s](Cast/Mara%20Vell.assets/sketch.png)\n"_s);
    QCOMPARE(read(u"Other.md"_s), u"![x](Other.assets/x.png)\n"_s);
    QVERIFY(m_index->unresolved().isEmpty());
}

void TestRename::reportsWhatItWrote()
{
    write(u"Mara.md"_s, u"mara\n"_s);
    write(u"Scene.md"_s, u"[m](Mara.md)\n"_s);
    open();

    QStringList expected;
    QString error;
    QVERIFY(
        renameNote(*m_vault, *m_index, u"Mara.md"_s, u"Mara Vey.md"_s, &error,
                   [&expected](const QString &path, const QString &) { expected.append(path); }));
    QCOMPARE(expected, QStringList{u"Scene.md"_s});

    write(u"Taken.md"_s, u"x\n"_s);
    m_index->update({u"Taken.md"_s});
    QVERIFY(!renameNote(*m_vault, *m_index, u"Mara Vey.md"_s, u"Taken.md"_s, &error));
    QVERIFY(error.contains(u"already exists"_s));
    QCOMPARE(read(u"Scene.md"_s), u"[m](Mara%20Vey.md)\n"_s);
}

void TestRename::parenthesesStayInsideTheLink()
{
    write(u"Plan.md"_s, u"plan\n"_s);
    write(u"Scene.md"_s, u"[x](Plan.md) and [y](<Plan.md>)\n"_s);
    open();

    QString error;
    QVERIFY(renameNote(*m_vault, *m_index, u"Plan.md"_s, u"Plan (draft).md"_s, &error));
    QCOMPARE(read(u"Scene.md"_s), u"[x](<Plan (draft).md>) and [y](<Plan (draft).md>)\n"_s);
    QCOMPARE(m_index->backlinks(u"Plan (draft).md"_s).size(), 2);
    // And it can be renamed again from there.
    QVERIFY(renameNote(*m_vault, *m_index, u"Plan (draft).md"_s, u"Plan.md"_s, &error));
    QCOMPARE(read(u"Scene.md"_s), u"[x](<Plan.md>) and [y](<Plan.md>)\n"_s);
}

void TestRename::movesANotebookAndKeepsItsLinksWorking()
{
    write(u"Pitch.md"_s,
          u"[Mara](Cast/Mara.md), [Soren](Cast/Soren.md), [deep](Cast/Minor/Tam.md)\n"_s);
    write(u"Board.md"_s, u"![face](Cast/Mara.assets/face.png)\n"_s);
    write(u"Cast/Mara.md"_s,
          u"[brother](Soren.md), [pitch](../Pitch.md), ![](Mara.assets/face.png)\n"_s);
    write(u"Cast/Soren.md"_s, u"soren\n"_s);
    write(u"Cast/Minor/Tam.md"_s, u"[mara](../Mara.md)\n"_s);
    write(u"Cast/Mara.assets/face.png"_s, u"png"_s);
    // Data that only looks like links is left as it is.
    const QString data = u"name,log\nMara,\"[pitch](../Pitch.md) [[Pitch]]\"\n"_s;
    write(u"Cast/lines.csv"_s, data);
    open();

    // Deeper, so paths that lead out of the notebook have further to go.
    QString error;
    const std::optional<QStringList> written =
        moveNotebook(*m_vault, *m_index, u"Cast"_s, u"Story/People"_s, &error);
    QVERIFY2(written, qPrintable(error));

    QVERIFY(!QFileInfo::exists(m_vault->absolute(u"Cast"_s)));
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Story/People/Mara.assets/face.png"_s)));
    QCOMPARE(read(u"Pitch.md"_s), u"[Mara](Story/People/Mara.md), [Soren](Story/People/Soren.md), "
                                  "[deep](Story/People/Minor/Tam.md)\n"_s);
    // Inside, paths between its own notes still work; the one out has a level more.
    // Its own picture moved with it, so that link stays; one from outside follows it.
    QCOMPARE(read(u"Story/People/Mara.md"_s),
             u"[brother](Soren.md), [pitch](../../Pitch.md), ![](Mara.assets/face.png)\n"_s);
    QCOMPARE(read(u"Board.md"_s), u"![face](Story/People/Mara.assets/face.png)\n"_s);
    QCOMPARE(read(u"Story/People/lines.csv"_s), data);
    QCOMPARE(read(u"Story/People/Minor/Tam.md"_s), u"[mara](../Mara.md)\n"_s);
    QCOMPARE(*written, (QStringList{u"Board.md"_s, u"Pitch.md"_s, u"Story/People/Mara.md"_s}));

    QCOMPARE(m_index->resolve(u"Story/People/Soren"_s, {}), u"Story/People/Soren.md"_s);
    QVERIFY(!m_index->note(u"Cast/Mara.md"_s));
    QCOMPARE(m_index->notesIn(u"Story"_s).size(), 4);
}

void TestRename::refusesToMoveANotebookIntoItself()
{
    write(u"Cast/Mara.md"_s, u"mara\n"_s);
    open();
    QString error;
    QVERIFY(!moveNotebook(*m_vault, *m_index, u"Cast"_s, u"Cast/Old"_s, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(QFileInfo::exists(m_vault->absolute(u"Cast/Mara.md"_s)));

    QVERIFY(m_vault->createFolder({}, u"Cast"_s, &error));
    QCOMPARE(*m_vault->createFolder({}, u"Cast"_s, &error), u"Cast 3"_s);
    // Names are cleaned as note file names are, so none comes out hidden.
    QCOMPARE(*m_vault->createFolder({}, u".hidden"_s, &error), u"hidden"_s);
    QVERIFY(!m_vault->moveFolder(u"Cast"_s, u"Cast 2"_s, &error));
}

void TestRename::aMovedNotebookKeepsItsEmoji()
{
    write(u"Cast/Minor/Tam.md"_s, u"tam\n"_s);
    Layout layout;
    layout.setEmoji(u"Cast"_s, u"a"_s);
    layout.setEmoji(u"Cast/Minor"_s, u"b"_s);
    QString error;
    QVERIFY(layout.write(*m_vault, &error));
    open();

    QVERIFY2(moveNotebook(*m_vault, *m_index, u"Cast"_s, u"Story/People"_s, &error),
             qPrintable(error));
    QCOMPARE(
        Layout::read(*m_vault).value().emojis(),
        (QHash<QString, QString>{{u"Story/People"_s, u"a"_s}, {u"Story/People/Minor"_s, u"b"_s}}));
}

void TestRename::rewritesLinksInTextMovedToAnotherNote()
{
    write(u"Mara.md"_s, u"mara\n"_s);
    write(u"Acts/One.md"_s, u"one\n"_s);
    write(u"Acts/Two.md"_s, u"two\n"_s);
    open();
    const QString text = u"See [Mara](../Mara.md), [two](Two.md#end), [web](https://x.org), "
                         u"[root](/Mara.md) and [gone](Nowhere.md)."_s;
    // Moved to a note at the top, paths from the old folder are written from the new one.
    QCOMPARE(linksMovedTo(*m_index, text, u"Acts/One.md"_s, u"Notes.md"_s),
             u"See [Mara](Mara.md), [two](Acts/Two.md#end), [web](https://x.org), "
             u"[root](/Mara.md) and [gone](Nowhere.md)."_s);
    // In the same folder, nothing changes.
    QCOMPARE(linksMovedTo(*m_index, text, u"Acts/One.md"_s, u"Acts/Three.md"_s), text);
}

void TestRename::rewritesFrontMatterLinks()
{
    write(u"Places/The Harbor.md"_s, u"harbor\n"_s);
    write(u"Cast/Mira.md"_s, u"mira\n"_s);
    write(u"Scenes/Arrival.md"_s,
          u"---\ntype: scene\nlocation: \"[[The Harbor]]\"\ncharacters: [\"[[../Cast/Mira]]\"]\n"
          u"aside: \"by [[The Harbor]] at dawn\"\n---\nThe ferry comes in.\n"_s);
    open();
    // A value that is one link is a link, at its line; one inside longer words is not.
    const QList<NoteLink> links = m_index->backlinks(u"Places/The Harbor.md"_s);
    QCOMPARE(links.size(), 1);
    QCOMPARE(links.first().source, u"Scenes/Arrival.md"_s);
    QCOMPARE(links.first().line, 3);
    QCOMPARE(m_index->backlinks(u"Cast/Mira.md"_s).size(), 1);

    // Renamed, a name follows the new name; the words stay as written.
    QString error;
    QVERIFY2(renameNote(*m_vault, *m_index, u"Places/The Harbor.md"_s,
                        u"Places/Saltmarsh Harbor.md"_s, &error),
             qPrintable(error));
    QCOMPARE(read(u"Scenes/Arrival.md"_s),
             u"---\ntype: scene\nlocation: \"[[Saltmarsh Harbor]]\"\n"
             u"characters: [\"[[../Cast/Mira]]\"]\naside: \"by [[The Harbor]] at dawn\"\n---\n"
             u"The ferry comes in.\n"_s);
    QCOMPARE(m_index->backlinks(u"Places/Saltmarsh Harbor.md"_s).size(), 1);

    // Moving the notebook a linked note is in redoes a path to it.
    QVERIFY(moveNotebook(*m_vault, *m_index, u"Cast"_s, u"People"_s, &error));
    QVERIFY2(read(u"Scenes/Arrival.md"_s).contains(u"[\"[[../People/Mira]]\"]"_s),
             qPrintable(read(u"Scenes/Arrival.md"_s)));
    // And moving the note keeps its own paths leading where they did.
    QVERIFY(renameNote(*m_vault, *m_index, u"Scenes/Arrival.md"_s, u"Arrival.md"_s, &error));
    QVERIFY2(read(u"Arrival.md"_s).contains(u"[\"[[People/Mira]]\"]"_s),
             qPrintable(read(u"Arrival.md"_s)));
    QVERIFY(read(u"Arrival.md"_s).contains(u"location: \"[[Saltmarsh Harbor]]\""_s));
    QVERIFY(m_index->unresolved().isEmpty());
}

void TestRename::rewritesDataFilesLinks()
{
    write(u"Books/Dune.md"_s, u"dune\n"_s);
    write(u"Lists/reading.yaml"_s, u"- title: Dune\n  note: \"[[Dune]]\"\n- title: Again\n  note: "
                                   u"\"[[../Books/Dune|again]]\"\n"
                                   u"- title: Said\n  note: \"read [[Dune]] twice\"\n"_s);
    write(u"Lists/films.json"_s, u"[{\"name\": \"Dune\", \"book\": \"[[/Books/Dune.md]]\"}]\n"_s);
    open();
    QCOMPARE(m_index->backlinks(u"Books/Dune.md"_s).size(), 3);

    // A name stays a name, a path a path in its style, and text inside a longer value is words.
    QString error;
    const std::optional<QStringList> rewritten =
        renameNote(*m_vault, *m_index, u"Books/Dune.md"_s, u"Sci-fi/Dune Messiah.md"_s, &error);
    QVERIFY2(rewritten, qPrintable(error));
    QCOMPARE(*rewritten, (QStringList{u"Lists/films.json"_s, u"Lists/reading.yaml"_s}));
    QCOMPARE(
        read(u"Lists/reading.yaml"_s),
        u"- title: Dune\n  note: \"[[Dune Messiah]]\"\n- title: Again\n"
        u"  note: \"[[../Sci-fi/Dune Messiah|again]]\"\n- title: Said\n  note: \"read [[Dune]] twice\"\n"_s);
    QCOMPARE(read(u"Lists/films.json"_s),
             u"[{\"name\": \"Dune\", \"book\": \"[[/Sci-fi/Dune Messiah.md]]\"}]\n"_s);
    QCOMPARE(m_index->backlinks(u"Sci-fi/Dune Messiah.md"_s).size(), 3);

    // A name with # or % keeps them escaped, so they read as part of the name.
    QVERIFY(renameNote(*m_vault, *m_index, u"Sci-fi/Dune Messiah.md"_s, u"Sci-fi/Issue #5.md"_s,
                       &error));
    QVERIFY2(read(u"Lists/reading.yaml"_s).contains(u"\"[[Issue %235]]\""_s),
             qPrintable(read(u"Lists/reading.yaml"_s)));
    QCOMPARE(m_index->backlinks(u"Sci-fi/Issue #5.md"_s).size(), 3);

    // So do brackets and a bar, which would end the link or start a label.
    QVERIFY(renameNote(*m_vault, *m_index, u"Sci-fi/Issue #5.md"_s, u"Sci-fi/Chapter [1].md"_s,
                       &error));
    QVERIFY2(read(u"Lists/reading.yaml"_s).contains(u"\"[[Chapter %5B1%5D]]\""_s),
             qPrintable(read(u"Lists/reading.yaml"_s)));
    QCOMPARE(m_index->backlinks(u"Sci-fi/Chapter [1].md"_s).size(), 3);
    QVERIFY(renameNote(*m_vault, *m_index, u"Sci-fi/Chapter [1].md"_s, u"Sci-fi/Issue #5.md"_s,
                       &error));

    // A data file moved keeps its paths leading where they did.
    QVERIFY(renameNote(*m_vault, *m_index, u"Lists/reading.yaml"_s, u"reading.yaml"_s, &error));
    QVERIFY(read(u"reading.yaml"_s).contains(u"\"[[Sci-fi/Issue %235|again]]\""_s));
    QVERIFY(m_index->unresolved().isEmpty());

    // So does moving the notebook a linked note is in, or the one the file is in.
    QVERIFY(moveNotebook(*m_vault, *m_index, u"Sci-fi"_s, u"Novels"_s, &error));
    QVERIFY2(read(u"reading.yaml"_s).contains(u"\"[[Novels/Issue %235|again]]\""_s),
             qPrintable(read(u"reading.yaml"_s)));
    QVERIFY(read(u"Lists/films.json"_s).contains(u"[[/Novels/Issue %235.md]]"_s));
    QVERIFY(read(u"reading.yaml"_s).contains(u"\"[[Issue %235]]\""_s));
    QVERIFY(moveNotebook(*m_vault, *m_index, u"Lists"_s, u"Old/Lists"_s, &error));
    QVERIFY(read(u"Old/Lists/films.json"_s).contains(u"[[/Novels/Issue %235.md]]"_s));
    QVERIFY(m_index->unresolved().isEmpty());
}

QTEST_GUILESS_MAIN(TestRename)
#include "tst_rename.moc"
