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
}

void TestDataLinks::rewritesOnlyThoseLinks()
{
    const QString yaml = u"- note: \"[[Dune|the book]]\"\n  said: \"read [[Dune]]\"\n"_s;
    const QString after = rewriteDataLinks(u"yaml"_s, yaml, [](const QString &raw) {
        return raw == u"Dune" ? std::optional(u"Dune Messiah"_s) : std::nullopt;
    });
    QCOMPARE(after, u"- note: \"[[Dune Messiah|the book]]\"\n  said: \"read [[Dune]]\"\n"_s);
}

QTEST_GUILESS_MAIN(TestDataLinks)
#include "tst_datalinks.moc"
