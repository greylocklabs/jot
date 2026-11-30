#include "jot/Callout.h"

#include "greylock/ThemeSpec.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestCallout : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsGitHubAndObsidianCallouts_data();
    void readsGitHubAndObsidianCallouts();
    void leavesOtherQuotesAlone();
    void keepsTitlesApartForReading();
    void colorsEachKindApart();
    void foldsObsidianCallouts();
};

void TestCallout::readsGitHubAndObsidianCallouts_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("type");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("fold");
    QTest::addColumn<int>("depth");
    QTest::newRow("github") << u"> [!NOTE]"_s << int(CalloutKind::Note) << u"note"_s << u"Note"_s
                            << QString() << 1;
    QTest::newRow("caution") << u">[!CAUTION]  "_s << int(CalloutKind::Caution) << u"caution"_s
                             << u"Caution"_s << QString() << 1;
    QTest::newRow("titled") << u"> [!tip] Packing"_s << int(CalloutKind::Tip) << u"tip"_s
                            << u"Packing"_s << QString() << 1;
    QTest::newRow("folded") << u"> [!warning]- Later"_s << int(CalloutKind::Warning) << u"warning"_s
                            << u"Later"_s << u"-"_s << 1;
    QTest::newRow("open") << u"> [!faq]+"_s << int(CalloutKind::Important) << u"faq"_s << u"Faq"_s
                          << u"+"_s << 1;
    QTest::newRow("obsidian type") << u"> [!bug] Crash"_s << int(CalloutKind::Caution) << u"bug"_s
                                   << u"Crash"_s << QString() << 1;
    QTest::newRow("unknown type") << u"> [!recipe]"_s << int(CalloutKind::Note) << u"recipe"_s
                                  << u"Recipe"_s << QString() << 1;
    QTest::newRow("nested") << u"> > [!success]"_s << int(CalloutKind::Tip) << u"success"_s
                            << u"Success"_s << QString() << 2;
}

void TestCallout::readsGitHubAndObsidianCallouts()
{
    QFETCH(QString, line);
    const std::optional<Callout> callout = readCallout(line);
    QVERIFY(callout);
    QTEST(int(callout->kind), "kind");
    QTEST(callout->type, "type");
    QTEST(callout->shownTitle(), "title");
    QTEST(callout->fold.isNull() ? QString() : QString(callout->fold), "fold");
    QTEST(callout->depth, "depth");
    QCOMPARE(line.mid(callout->markerStart, 2), u"[!"_s);
}

void TestCallout::leavesOtherQuotesAlone()
{
    QVERIFY(!readCallout(u"> A quote"_s));
    QVERIFY(!readCallout(u"[!NOTE]"_s));
    QVERIFY(!readCallout(u"> see [!NOTE]"_s));
    QVERIFY(!readCallout(u"> [!] empty"_s));
    QCOMPARE(quoteDepth(u"> > deep"_s), 2);
    QCOMPARE(quoteDepth(u"plain > not"_s), 0);
}

void TestCallout::keepsTitlesApartForReading()
{
    QCOMPARE(calloutsForReading(u"> [!TIP] Packing\n> rope\n"_s),
             u"> [!TIP] Packing\n>\n> rope\n"_s);
    QCOMPARE(calloutsForReading(u"> > [!note]\n> > a"_s), u"> > [!note]\n>>\n> > a"_s);
    // Code is left as it is, and a callout with nothing under it needs nothing.
    QCOMPARE(calloutsForReading(u"```\n> [!NOTE]\nx\n```\n"_s), u"```\n> [!NOTE]\nx\n```\n"_s);
    QCOMPARE(calloutsForReading(u"> [!NOTE]"_s), u"> [!NOTE]"_s);
    // A quote after one is kept apart from it; text after one needs nothing.
    const QString end(kCalloutEnd);
    QCOMPARE(calloutsForReading(u"> [!NOTE]\n> a\n\n> b\n"_s),
             u"> [!NOTE]\n>\n> a\n\n"_s + end + u"\n\n> b\n"_s);
    QCOMPARE(calloutsForReading(u"> [!NOTE]\n> a\n\nb\n"_s), u"> [!NOTE]\n>\n> a\n\nb\n"_s);
}

void TestCallout::colorsEachKindApart()
{
    greylock::ThemeSpec theme;
    theme.colors.accent = QColor(u"#f472b6"_s);
    theme.colors.danger = QColor(u"#ef4444"_s);
    QCOMPARE(calloutColor(theme, CalloutKind::Caution), theme.colors.danger);
    QList<QColor> seen;
    for (const CalloutKind kind : {CalloutKind::Note, CalloutKind::Tip, CalloutKind::Important,
                                   CalloutKind::Warning, CalloutKind::Caution}) {
        const QColor color = calloutColor(theme, kind);
        QVERIFY(color.isValid());
        QVERIFY(!seen.contains(color));
        seen.append(color);
    }
}

void TestCallout::foldsObsidianCallouts()
{
    const QString body = u"> [!NOTE]\n> stays\n\n> [!tip]- Later\n> one\n> > two\n\n"
                         u"> [!tip]+ Later\n> three\nafter\n\n```\n> [!tip]- code\n> x\n```\n"
                         u"> [!faq]-\n"_s;
    const QList<CalloutFold> folds = calloutFolds(body, {u"> Later (2)"_s});
    QCOMPARE(folds.size(), 2);
    QCOMPARE(folds.at(0).key, u"> Later"_s);
    QVERIFY(folds.at(0).closed);
    QCOMPARE(body.mid(folds.at(0).position, 15), u"> [!tip]- Later"_s);
    QCOMPARE(body.mid(folds.at(0).start, folds.at(0).end - folds.at(0).start),
             u"> one\n> > two\n"_s);
    // The same title again is told apart, past any key already taken.
    QCOMPARE(folds.at(1).key, u"> Later (3)"_s);
    QVERIFY(!folds.at(1).closed);
    QCOMPARE(body.mid(folds.at(1).start, folds.at(1).end - folds.at(1).start), u"> three\n"_s);
}

QTEST_GUILESS_MAIN(TestCallout)
#include "tst_callout.moc"
