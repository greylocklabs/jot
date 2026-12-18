#include "AppTheme.h"
#include "DesktopTextScale.h"

#include "greylock/Color.h"
#include "greylock/ThemeLoader.h"
#include "greylock/ui/Theme.h"

#include <QFont>
#include <QFontMetricsF>
#include <QSet>
#include <QSignalSpy>
#include <QTest>

#include <algorithm>
#include <cmath>

using namespace jot;
using namespace Qt::StringLiterals;

/// Jot's own theme values, on top of core's shared Theme, which core's tests cover.
class TestAppTheme : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void changesWithTheSharedTheme();
    void noteFontsFallBackToGenericFamilies();
    void everyBuiltInThemeReads();
    void readsTheDesktopsTextSize();
    void measuresWhatALineCannotBreak();
    void showsASuggestionsNoteType();
};

void TestAppTheme::changesWithTheSharedTheme()
{
    greylock::ui::Theme &theme = *greylock::ui::Theme::instance();
    AppTheme &appTheme = *AppTheme::instance();
    QSignalSpy changed(&appTheme, &AppTheme::changed);
    QSignalSpy scaled(&appTheme, &AppTheme::textScaleChanged);
    QVERIFY(theme.load(u"minimal"_s).isEmpty());
    QCOMPARE(changed.size(), 1);
    theme.setUserTextScale(1.5);
    QCOMPARE(scaled.size(), 1);
    QCOMPARE(appTheme.emojiSize(), 24);
    theme.setUserTextScale(1);
    QVERIFY(theme.load(u"callie"_s).isEmpty());
}

void TestAppTheme::noteFontsFallBackToGenericFamilies()
{
    greylock::ui::Theme &theme = *greylock::ui::Theme::instance();
    const AppTheme &appTheme = *AppTheme::instance();
    QVERIFY(theme.load(u"minimal"_s).isEmpty());
    // Minimal names no mono or display family of its own.
    QCOMPARE(appTheme.noteFontFamily(u"mono"_s), u"monospace"_s);
    QCOMPARE(appTheme.noteFontFamily(u"serif"_s), u"serif"_s);
    QCOMPARE(appTheme.noteFontFamily({}), appTheme.editorFontFamily());
    QVERIFY(theme.load(u"callie"_s).isEmpty());
    QCOMPARE(appTheme.noteFontFamily(u"serif"_s), theme.displayFontFamily());
}

void TestAppTheme::everyBuiltInThemeReads()
{
    greylock::ui::Theme &theme = *greylock::ui::Theme::instance();
    const AppTheme &appTheme = *AppTheme::instance();
    for (const QString &id : greylock::ThemeLoader::builtInIds()) {
        QVERIFY2(theme.load(id).isEmpty(), qPrintable(id));
        // Vi's mode labels read on their stickers.
        QVERIFY2(greylock::color::contrastRatio(appTheme.insertModeText(), appTheme.insertMode()) >=
                     4.5,
                 qPrintable(id));
        QVERIFY2(greylock::color::contrastRatio(appTheme.visualModeText(), appTheme.visualMode()) >=
                     4.5,
                 qPrintable(id));
        // Diagram sections get eight colors of their own, each with text that reads on it.
        const DiagramStyle diagram = appTheme.diagramStyle({}, 15);
        QSet<QString> distinct;
        for (const QColor &fill : diagram.series)
            distinct.insert(fill.name());
        QCOMPARE(distinct.size(), 8);
        for (const QColor &fill : diagram.series) {
            const double reads = std::max(greylock::color::contrastRatio(diagram.onLight, fill),
                                          greylock::color::contrastRatio(diagram.onDark, fill));
            QVERIFY2(reads >= 4.5, qPrintable(id + u": "_s + fill.name()));
        }
    }
    QVERIFY(theme.load(u"callie"_s).isEmpty());
}

void TestAppTheme::readsTheDesktopsTextSize()
{
    QCOMPARE(DesktopTextScale::scaleFrom(std::nullopt, QString()), 1.0);
    // GNOME's Large Text, KDE's font a size up, and both.
    QCOMPARE(DesktopTextScale::scaleFrom(1.25, QString()), 1.25);
    QCOMPARE(DesktopTextScale::scaleFrom(1.0, u"Noto Sans,12,-1,5,50,0,0,0,0,0"_s), 1.2);
    QCOMPARE(DesktopTextScale::scaleFrom(1.25, u"Noto Sans,12"_s), 1.5);
    // What makes no sense is the usual size, and the scale stays in bounds.
    QCOMPARE(DesktopTextScale::scaleFrom(0.0, u"Noto Sans"_s), 1.0);
    QCOMPARE(DesktopTextScale::scaleFrom(5.0, QString()), 3.0);
}

void TestAppTheme::measuresWhatALineCannotBreak()
{
    const AppTheme &theme = *AppTheme::instance();
    QFont font;
    font.setPixelSize(28);
    const QFontMetricsF metrics(font);
    // The widest word, without the space after it.
    QCOMPARE(theme.widestUnbreakable(u"Ferry Crossings at dawn"_s, font),
             metrics.horizontalAdvance(u"Crossings"_s));
    // Text written without spaces breaks between its characters, so no stretch is the whole.
    const QString japanese = QStringLiteral("\u6E21\u3057\u8239\u306E\u671D");
    QVERIFY(theme.widestUnbreakable(japanese, font) < metrics.horizontalAdvance(japanese) / 2);

    // Its own size when the widest word fits; smaller, but not below the smallest, when not.
    const qreal word = metrics.horizontalAdvance(u"Crossings"_s);
    QCOMPARE(theme.fittingPixelSize(u"Crossings"_s, font, word + 1, 20), 28);
    const int fitted = theme.fittingPixelSize(u"Crossings"_s, font, word * 0.8, 20);
    QVERIFY(fitted < 28 && fitted >= 20);
    QCOMPARE(theme.fittingPixelSize(u"Crossings"_s, font, word * 0.1, 20), 20);
    QCOMPARE(theme.fittingPixelSize(japanese, font, metrics.horizontalAdvance(japanese) / 2, 20),
             28);
}

void TestAppTheme::showsASuggestionsNoteType()
{
    const AppTheme &theme = *AppTheme::instance();
    const QVariantMap person{
        {u"name"_s, u"Person"_s}, {u"icon"_s, u"person"_s}, {u"color"_s, u"blue"_s}};
    const QVariantMap plain{
        {u"name"_s, u"Plain"_s}, {u"icon"_s, QString()}, {u"color"_s, QString()}};
    const QVariantMap looks{{u"person"_s, person}, {u"plain"_s, plain}};

    // Matched as the vault keys its types, whatever the case or spacing.
    const QVariantMap icon = theme.typeIcon(looks, {{u"type"_s, u" Person "_s}}).toMap();
    QCOMPARE(icon.value(u"name"_s).toString(), u"person"_s);
    QCOMPARE(icon.value(u"color"_s).value<QColor>(), theme.typeColor(u"blue"_s));
    QCOMPARE(theme.typeIcon(looks, {{u"type"_s, u"plain"_s}}).toMap().value(u"name"_s).toString(),
             u"note"_s);
    // Untyped notes and types the vault does not know show none, as null for QML.
    QVERIFY(theme.typeIcon(looks, {{u"text"_s, u"Mara"_s}}).isNull());
    QVERIFY(theme.typeIcon(looks, {{u"type"_s, u"place"_s}}).isNull());
}

QTEST_MAIN(TestAppTheme)
#include "tst_apptheme.moc"
