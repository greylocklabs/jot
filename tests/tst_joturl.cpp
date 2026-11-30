#include "jot/JotUrl.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestJotUrl : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsOpenLinks();
    void readsCaptures();
    void leavesOtherLinks();
};

void TestJotUrl::readsOpenLinks()
{
    const std::optional<JotUrl> open =
        readJotUrl(u"jot://open?vault=%2Fhome%2Fme%2FNotes&note=Recipes%2FPancakes.md"_s);
    QVERIFY(open);
    QCOMPARE(open->kind, JotUrl::Open);
    QCOMPARE(open->vault, u"/home/me/Notes"_s);
    QCOMPARE(open->note, u"Recipes/Pancakes.md"_s);
    QCOMPARE(readJotUrl(u"jot://open?note=Pancakes"_s)->note, u"Pancakes"_s);
    QVERIFY(!readJotUrl(u"jot://open"_s));
}

void TestJotUrl::readsCaptures()
{
    const std::optional<JotUrl> capture = readJotUrl(
        u"jot://capture?title=The%20%5BBest%5D%20Rope&url=https%3A%2F%2Fexample.org%2Frope&text=Hemp%2C%20mostly."_s);
    QVERIFY(capture);
    QCOMPARE(capture->kind, JotUrl::Capture);
    QCOMPARE(capture->captured(),
             u"[The \\[Best\\] Rope](https://example.org/rope) Hemp, mostly."_s);
    QCOMPARE(readJotUrl(u"jot://capture?text=Buy%20rope"_s)->captured(), u"Buy rope"_s);
    QCOMPARE(readJotUrl(u"jot://capture?url=https%3A%2F%2Fx.org"_s)->captured(),
             u"https://x.org"_s);
}

void TestJotUrl::leavesOtherLinks()
{
    QVERIFY(!readJotUrl(u"https://example.org"_s));
    QVERIFY(!readJotUrl(u"jot://delete?note=x"_s));
}

QTEST_GUILESS_MAIN(TestJotUrl)
#include "tst_joturl.moc"
