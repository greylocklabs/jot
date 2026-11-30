#include "jot/SlashCommand.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestSlashCommand : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void findsASlashAtTheStartOrAfterASpace_data();
    void findsASlashAtTheStartOrAfterASpace();
};

void TestSlashCommand::findsASlashAtTheStartOrAfterASpace_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("start");
    QTest::addColumn<QString>("typed");
    // The cursor is at the line's end.
    QTest::newRow("line start") << u"/"_s << 0 << QString();
    QTest::newRow("typing") << u"/head"_s << 0 << u"head"_s;
    QTest::newRow("after a space") << u"Pack the /to-do"_s << 9 << u"to-do"_s;
    QTest::newRow("indented") << u"  /code"_s << 2 << u"code"_s;
    QTest::newRow("in a word") << u"and/or"_s << -1 << QString();
    QTest::newRow("a path") << u"see Notes/Plan"_s << -1 << QString();
    QTest::newRow("a space typed") << u"/a b"_s << -1 << QString();
    QTest::newRow("in code") << u"run `ls /tmp"_s << -1 << QString();
    QTest::newRow("after code") << u"`x` /date"_s << 4 << u"date"_s;
    QTest::newRow("a callout's type") << u"/callout ti"_s << 0 << u"callout ti"_s;
    QTest::newRow("callout and a space") << u"so /callout "_s << 3 << u"callout "_s;
}

void TestSlashCommand::findsASlashAtTheStartOrAfterASpace()
{
    QFETCH(QString, line);
    QFETCH(int, start);
    const std::optional<SlashQuery> query = slashAt(line, line.size());
    if (start < 0) {
        QVERIFY(!query);
        return;
    }
    QVERIFY(query);
    QCOMPARE(int(query->start), start);
    QTEST(query->text, "typed");
}

QTEST_GUILESS_MAIN(TestSlashCommand)
#include "tst_slashcommand.moc"
