#include "greylock/Translations.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QTest>
#include <QTranslator>

using namespace Qt::StringLiterals;

class TestTranslations : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void installsTheEnglishWording();
    void countsInEnglish();
};

void TestTranslations::installsTheEnglishWording()
{
    // The wording compiled from translations/jot_en.ts travels inside the app.
    QVERIFY(QFile::exists(u":/i18n/jot_en.qm"_s));
    greylock::installTranslations(*QCoreApplication::instance());
    const QList<QTranslator *> installed =
        QCoreApplication::instance()->findChildren<QTranslator *>();
    QCOMPARE(installed.size(), 1);
    QVERIFY(installed.first()->filePath().endsWith(u".qm"_s));
}

void TestTranslations::countsInEnglish()
{
    // A count of one reads in the singular, as the English wording gives each count its forms.
    greylock::installTranslations(*QCoreApplication::instance());
    QCOMPARE(QCoreApplication::translate("NoteList", "%n notes chosen", nullptr, 1),
             u"1 note chosen"_s);
    QCOMPARE(QCoreApplication::translate("NoteList", "%n notes chosen", nullptr, 3),
             u"3 notes chosen"_s);

    // And every count in the code has them, or one would read "1 notes".
    QFile english(QStringLiteral(JOT_ENGLISH_TS));
    QVERIFY(english.open(QIODevice::ReadOnly));
    const QString ts = QString::fromUtf8(english.readAll());
    static const QRegularExpression counted(
        u"<message numerus=\"yes\">\\s*<source>(.*?)</source>\\s*<translation([^>]*)>(.*?)</translation>"_s,
        QRegularExpression::DotMatchesEverythingOption);
    int counts = 0;
    for (const QRegularExpressionMatch &message : counted.globalMatch(ts)) {
        ++counts;
        QVERIFY2(!message.captured(2).contains(u"unfinished"_s) &&
                     !message.captured(3).contains(u"<numerusform></numerusform>"_s),
                 qPrintable(u"no English forms for: "_s + message.captured(1)));
    }
    QVERIFY(counts > 0);
}

QTEST_GUILESS_MAIN(TestTranslations)
#include "tst_translations.moc"
