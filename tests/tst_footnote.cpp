#include "jot/Footnote.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestFootnote : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void findsMarksOutsideCode();
    void readsDefinitions();
    void numbersThemForReading();
    void leavesNotesWithoutFootnotesAlone();
};

void TestFootnote::findsMarksOutsideCode()
{
    const QString line = u"Rope[^1] and `[^code]` and a lamp^[Oil, [not] gas.] and [^Two]."_s;
    const QList<FootnoteRef> refs = footnoteRefs(line);
    QCOMPARE(refs.size(), 3);
    QCOMPARE(refs.at(0).label, u"1"_s);
    QCOMPARE(line.mid(refs.at(0).start, refs.at(0).end - refs.at(0).start), u"[^1]"_s);
    QVERIFY(refs.at(1).isInline());
    QCOMPARE(refs.at(1).text, u"Oil, [not] gas."_s);
    QCOMPARE(refs.at(2).label, u"Two"_s);
    // A mark inside an inline note is that note's text.
    const QList<FootnoteRef> nested = footnoteRefs(u"See^[as [^a] says] here"_s);
    QCOMPARE(nested.size(), 1);
    QVERIFY(nested.first().isInline());
    QCOMPARE(footnotesForReading(u"See^[as [^a] says].\n\n[^a]: A.\n"_s),
             u"See[1](jot-footnote:1).\n\n\n---\n\n1. as [^a] says\n"_s);
    // A definition's own label is not a mark, though one in its text is.
    const QList<FootnoteRef> inDefinition = footnoteRefs(u"[^1]: See [^2]."_s);
    QCOMPARE(inDefinition.size(), 1);
    QCOMPARE(inDefinition.first().label, u"2"_s);
}

void TestFootnote::readsDefinitions()
{
    const std::optional<FootnoteDefinition> definition =
        readFootnoteDefinition(u"[^rope]: Hemp, mostly."_s);
    QVERIFY(definition);
    QCOMPARE(definition->label, u"rope"_s);
    QCOMPARE(definition->text, u"Hemp, mostly."_s);
    QVERIFY(!readFootnoteDefinition(u"[link]: https://example.org"_s));
    QCOMPARE(footnoteLabels(u"[^a]: x\n```\n[^b]: code\n```\n[^c]: y"_s),
             (QStringList{u"a"_s, u"c"_s}));
    QCOMPARE(footnoteKey(u"Two"_s), footnoteKey(u"two"_s));
    // A definition's text may start on the indented line after it.
    const QHash<QString, QString> texts =
        footnoteDefinitions(u"[^a]:\n    Carried on\n    here.\n[^b]: One line.\n"_s);
    QCOMPARE(texts.value(u"a"_s), u"Carried on here."_s);
    QCOMPARE(texts.value(u"b"_s), u"One line."_s);
}

void TestFootnote::numbersThemForReading()
{
    const QString note = u"First[^b] then[^a], again[^b], inline^[Said so.] and[^none].\n\n"
                         u"[^a]: The a.\n[^b]: The b,\n    carried on.\n"_s;
    QCOMPARE(footnotesForReading(note),
             u"First[1](jot-footnote:1) then[2](jot-footnote:2), again[1](jot-footnote:1), "
             u"inline[3](jot-footnote:3) and[^none].\n\n\n---\n\n"
             u"1. The b, carried on.\n2. The a.\n3. Said so.\n"_s);
    // Part of a note finds its definitions in the whole.
    QCOMPARE(footnotesForReading(u"Seen[^a].\n"_s, note),
             u"Seen[1](jot-footnote:1).\n\n---\n\n1. The a.\n"_s);
}

void TestFootnote::leavesNotesWithoutFootnotesAlone()
{
    const QString note = u"No notes [here] at ^ all.\n```\n[^a]: code\n```\n"_s;
    QCOMPARE(footnotesForReading(note), note);
}

QTEST_GUILESS_MAIN(TestFootnote)
#include "tst_footnote.moc"
