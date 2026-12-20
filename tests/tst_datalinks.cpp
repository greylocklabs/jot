#include "jot/DataLinks.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestDataLinks : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsAWholeLink();
    void findsLinksThatAreWholeValues();
    void rewritesOnlyThoseLinks();
};

void TestDataLinks::readsAWholeLink()
{
    QCOMPARE(wholeLinkTarget(u"[[Mara Vey]]"_s), u"Mara Vey"_s);
    QCOMPARE(wholeLinkTarget(u" [[../Cast/Mara Vey|Mara]] "_s), u"../Cast/Mara Vey"_s);
    QVERIFY(!wholeLinkTarget(u"see [[Mara]]"_s));
    QVERIFY(!wholeLinkTarget(u"[[A]] and [[B]]"_s));
    QVERIFY(!wholeLinkTarget(u"[Mara](Mara.md)"_s));
    QCOMPARE(linkLabel(u"[[../Cast/Mara Vey.md#voice]]"_s), u"Mara Vey"_s);
    QCOMPARE(linkLabel(u"[[Mara Vey|the ferrywoman]]"_s), u"the ferrywoman"_s);
    QCOMPARE(linkLabel(u"plain"_s), u"plain"_s);
}

void TestDataLinks::findsLinksThatAreWholeValues()
{
    // Quoted in YAML, as a note's link properties are; unquoted, [[ ]] is a list in a list.
    const QString yaml =
        u"- title: Dune\n  note: \"[[Dune]]\"\n  also: [[Dune]]\n"
        u"- title: Kindred\n  note: 'see [[Kindred]]'\n  more: \"[[Books/Kindred|k]]\"\n"_s;
    QCOMPARE(dataLinks(u"yaml"_s, yaml),
             (QList<DataLink>{{u"Dune"_s, 2}, {u"Books/Kindred"_s, 6}}));
    QCOMPARE(dataLinks(u"json"_s, u"[{\"a\": \"[[Dune]]\"},\n {\"a\": [\"[[Kindred]]\"]}]"_s),
             (QList<DataLink>{{u"Dune"_s, 1}, {u"Kindred"_s, 2}}));
    QCOMPARE(dataLinks(u"csv"_s, u"title,note\nDune,[[Dune]]\nKindred,\"[[Kindred]]\"\n"_s),
             (QList<DataLink>{{u"Dune"_s, 2}, {u"Kindred"_s, 3}}));
    QVERIFY(dataLinks(u"yaml"_s, u"not: [valid"_s).isEmpty());
    // Spaces around a link are padding, as the table reads the value.
    QCOMPARE(dataLinks(u"csv"_s, u"title,note\nDune, [[Dune]]\n"_s),
             (QList<DataLink>{{u"Dune"_s, 2}}));
    QCOMPARE(dataLinks(u"json"_s, u"[{\"a\": \" [[Dune]] \"}]"_s),
             (QList<DataLink>{{u"Dune"_s, 1}}));
    // A link inside a longer value, between quotes escaped as text, is words, even when the same
    // link stands alone elsewhere.
    QCOMPARE(
        dataLinks(u"json"_s, u"[{\"a\": \"[[Dune]]\", \"b\": \"see \\\"[[Dune]]\\\" now\"}]"_s),
        (QList<DataLink>{{u"Dune"_s, 1}}));
    QCOMPARE(dataLinks(u"yaml"_s, u"- a: '[[Dune]]'\n  b: 'see ''[[Dune]]'' now'\n"_s),
             (QList<DataLink>{{u"Dune"_s, 1}}));
    QCOMPARE(dataLinks(u"csv"_s, u"a,b\n[[Dune]],\"see \"\"[[Dune]]\"\" now\"\n"_s),
             (QList<DataLink>{{u"Dune"_s, 2}}));
    // Nor on a line of its own inside a field quoted over several lines.
    QCOMPARE(dataLinks(u"csv"_s, u"a,b\n[[Dune]],\"see\n[[Dune]]\nnow\"\n"_s),
             (QList<DataLink>{{u"Dune"_s, 2}}));
    // A quote inside a field that does not start with one is its text, and quotes nothing after it.
    QCOMPARE(dataLinks(u"csv"_s, u"a,b\nHer 5\" kite,x\nDune,[[Dune]]\n"_s),
             (QList<DataLink>{{u"Dune"_s, 3}}));
    // Nor does one after a field's leading space, which the table reads as text too.
    QCOMPARE(dataLinks(u"csv"_s, u"name,note\na, \"oops\n[[Mara]]\n"_s),
             (QList<DataLink>{{u"Mara"_s, 3}}));
    // Nor between the other quotes, inside a longer value written in one.
    QCOMPARE(
        dataLinks(
            u"yaml"_s,
            u"- a: \"[[Dune]]\"\n  b: 'see \"[[Dune]]\" now'\n  c: \"say '[[Dune]]' twice\"\n"_s),
        (QList<DataLink>{{u"Dune"_s, 1}}));
    // A whole value is one in a flow list, before a comment, and as a list's item.
    QCOMPARE(
        dataLinks(
            u"yaml"_s,
            u"- a: [\"[[Dune]]\", '[[Kindred]]']\n  b: \"[[Dune]]\" # note\n- \"[[Dune]]\"\n"_s)
            .size(),
        4);
    // A quote escaped inside the value is read without its escape.
    QCOMPARE(dataLinks(u"yaml"_s, u"- note: '[[Mara''s Diary]]'\n"_s),
             (QList<DataLink>{{u"Mara's Diary"_s, 1}}));
}

void TestDataLinks::rewritesOnlyThoseLinks()
{
    const QString yaml = u"- note: \"[[Dune|the book]]\"\n  said: \"read [[Dune]]\"\n"_s;
    const QString after = rewriteDataLinks(u"yaml"_s, yaml, [](const QString &raw) {
        return raw == u"Dune" ? std::optional(u"Dune Messiah"_s) : std::nullopt;
    });
    QCOMPARE(after, u"- note: \"[[Dune Messiah|the book]]\"\n  said: \"read [[Dune]]\"\n"_s);

    // A new target is written for the quoting around it, so the file still reads.
    const auto to = [](const QString &name) {
        return [name](const QString &) { return std::optional(name); };
    };
    QCOMPARE(rewriteDataLinks(u"yaml"_s, u"- note: '[[Dune]]'\n"_s, to(u"Mara's Diary"_s)),
             u"- note: '[[Mara''s Diary]]'\n"_s);
    QCOMPARE(rewriteDataLinks(u"json"_s, u"[{\"a\": \"[[Dune]]\"}]"_s, to(u"The \"Book\""_s)),
             u"[{\"a\": \"[[The \\\"Book\\\"]]\"}]"_s);
    QCOMPARE(rewriteDataLinks(u"csv"_s, u"title,note\nDune, [[Dune]]\n"_s, to(u"Smith, John"_s)),
             u"title,note\nDune,\"[[Smith, John]]\"\n"_s);
    QCOMPARE(rewriteDataLinks(u"csv"_s, u"t,n\nD,\"[[Dune]]\"\n"_s, to(u"Say \"hi\""_s)),
             u"t,n\nD,\"[[Say \"\"hi\"\"]]\"\n"_s);
}

QTEST_GUILESS_MAIN(TestDataLinks)
#include "tst_datalinks.moc"
