#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTest>

using namespace Qt::StringLiterals;

class TestSettingsDoc : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void documentsEveryKey();
};

namespace {

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

} // namespace

void TestSettingsDoc::documentsEveryKey()
{
    // Every key Settings reads, as `section/key`, has a row under its section in SETTINGS.md.
    const QString source = readFile(QStringLiteral(JOT_SOURCE_DIR) + u"/src/core/Settings.cpp"_s);
    const QString doc = readFile(QStringLiteral(JOT_SOURCE_DIR) + u"/docs/SETTINGS.md"_s);
    QVERIFY(!source.isEmpty() && !doc.isEmpty());

    QSet<QString> documented;
    QString section;
    static const QRegularExpression heading(uR"(^### \[(\w+)\])"_s);
    static const QRegularExpression row(uR"(^\| `(\w+)` +\|)"_s);
    for (const QString &line : doc.split(u'\n')) {
        if (const QRegularExpressionMatch m = heading.match(line); m.hasMatch())
            section = m.captured(1);
        else if (const QRegularExpressionMatch r = row.match(line); r.hasMatch())
            documented.insert(section + u'/' + r.captured(1));
    }

    static const QRegularExpression read(uR"re(const QString k\w+ = u"(\w+/\w+)"_s;)re"_s);
    int keys = 0;
    for (auto it = read.globalMatch(source); it.hasNext();) {
        const QString key = it.next().captured(1);
        ++keys;
        QVERIFY2(documented.contains(key), qPrintable(key + u" is not in docs/SETTINGS.md"_s));
    }
    QVERIFY(keys > 30);
    QVERIFY(doc.contains(u"### [keys]"_s));
}

QTEST_GUILESS_MAIN(TestSettingsDoc)
#include "tst_settingsdoc.moc"
