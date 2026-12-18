#include "AppTheme.h"

#include "greylock/Color.h"
#include "jot/Callout.h"
#include "jot/CodeColors.h"

#include <QCoreApplication>
#include <QFontMetricsF>
#include <QTextBoundaryFinder>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace jot {

AppTheme::AppTheme(QObject *parent) : QObject(parent)
{
    // The values here come from the same theme file as the shared ones, so they change with them.
    connect(&theme(), &greylock::ui::Theme::changed, this, &AppTheme::changed);
    connect(&theme(), &greylock::ui::Theme::textScaleChanged, this, &AppTheme::textScaleChanged);
}

AppTheme *AppTheme::instance()
{
    static AppTheme *appTheme = new AppTheme(QCoreApplication::instance());
    return appTheme;
}

AppTheme *AppTheme::create(QQmlEngine *, QJSEngine *)
{
    AppTheme *appTheme = instance();
    QJSEngine::setObjectOwnership(appTheme, QJSEngine::CppOwnership);
    return appTheme;
}

QColor AppTheme::sticker(double hue, Part part) const
{
    const greylock::ThemeSpec::Calendar &c = spec().calendar;
    switch (part) {
    case Part::Ink: {
        // The theme's sticker ink, unless it is too faint on this hue; then its text or page.
        const QColor fill = sticker(hue, Part::Fill);
        const QColor ink = greylock::color::fromOklch({c.inkLightness, c.inkChroma, hue});
        if (greylock::color::contrastRatio(ink, fill) >= 4.5)
            return ink;
        return greylock::color::contrastRatio(theme().text(), fill) >=
                       greylock::color::contrastRatio(theme().bg(), fill)
                   ? theme().text()
                   : theme().bg();
    }
    case Part::Edge: return greylock::color::fromOklch({c.edgeLightness, c.edgeChroma, hue});
    case Part::Fill: break;
    }
    return greylock::color::fromOklch({c.lightness, c.chroma, hue});
}

DiagramStyle AppTheme::diagramColors() const
{
    // Sticker-colored like calendars: the accent's hue first, then hues 135 degrees on, so
    // neighboring sections differ and all eight do.
    const double hue = greylock::color::toOklch(theme().accent()).hue;
    DiagramStyle style;
    for (int i = 0; i < 8; ++i)
        style.series.append(sticker(std::fmod(hue + i * 135.0, 360.0), Part::Fill));
    style.onLight = spec().dark ? theme().bg() : theme().text();
    style.onDark = spec().dark ? theme().text() : theme().bg();
    return style;
}

DiagramStyle AppTheme::diagramStyle(const QString &family, int pixelSize) const
{
    DiagramStyle style = diagramColors();
    style.background = theme().bg();
    style.text = theme().text();
    style.muted = theme().textMuted();
    // Boxes take the code blocks' color, so they stand off the page in every theme.
    style.surface = theme().surfaceAlt();
    style.surfaceAlt = theme().surface();
    style.border = theme().border();
    style.accent = theme().accent();
    style.danger = theme().danger();
    style.fontFamily = family.isEmpty() ? theme().fontFamily() : family;
    style.monoFamily = theme().monoFontFamily();
    style.pixelSize = pixelSize;
    return style;
}

QString AppTheme::noteFontFamily(const QString &choice) const
{
    if (choice == u"mono")
        return spec().type.monoFamily.isEmpty() ? QStringLiteral("monospace")
                                                : spec().type.monoFamily;
    if (choice == u"serif")
        return spec().type.displayFamily.isEmpty() ? QStringLiteral("serif")
                                                   : spec().type.displayFamily;
    return editorFontFamily();
}

qreal AppTheme::columnWidth(int characters, const QFont &font, bool exact) const
{
    if (characters <= 0)
        return 1e5;
    const QFontMetricsF metrics(font);
    if (exact)
        return std::ceil(characters * metrics.horizontalAdvance(u'0'));
    // An average character of English prose, from a line of it, with 4% to spare so that lines a
    // little wider than average still fit.
    static const QString prose =
        QStringLiteral("Spent the morning on the schedule for the spring concert, which pushes "
                       "the run-through into March; ask by Friday.");
    constexpr qreal spare = 1.04;
    return std::ceil(characters * metrics.horizontalAdvance(prose) / prose.size() * spare);
}

qreal AppTheme::widestUnbreakable(const QString &text, const QFont &font) const
{
    const QFontMetricsF metrics(font);
    QTextBoundaryFinder breaks(QTextBoundaryFinder::Line, text);
    qreal widest = 0;
    qsizetype from = 0;
    for (qsizetype at = breaks.toNextBoundary(); at >= 0; at = breaks.toNextBoundary()) {
        widest = std::max(widest, metrics.horizontalAdvance(text.mid(from, at - from).trimmed()));
        from = at;
    }
    return widest;
}

int AppTheme::fittingPixelSize(const QString &text, const QFont &font, qreal width,
                               int smallest) const
{
    const int full = font.pixelSize() > 0 ? font.pixelSize() : smallest;
    const qreal widest = widestUnbreakable(text, font);
    if (widest <= width || widest <= 0)
        return full;
    return std::clamp(int(std::floor(full * width / widest)), std::min(smallest, full), full);
}

QColor AppTheme::calloutColor(const QString &kind) const
{
    const std::optional<Callout> read = readCallout(u"> [!"_s + kind + u"]"_s);
    return jot::calloutColor(spec(), read ? read->kind : CalloutKind::Note);
}

QColor AppTheme::priorityColor(int priority) const
{
    const CodeColors code = codeColors(spec());
    switch (priority) {
    case 1: return theme().danger();
    case 2: return code.number;
    case 3: return code.type;
    case 4: return theme().textMuted();
    default: return Qt::transparent;
    }
}

QVariant AppTheme::typeIcon(const QVariantMap &looks, const QVariantMap &item) const
{
    const QVariantMap look =
        looks.value(item.value(u"type"_s).toString().trimmed().toLower()).toMap();
    if (look.isEmpty())
        return QVariant::fromValue(nullptr);
    const QString icon = look.value(u"icon"_s).toString();
    return QVariantMap{{u"name"_s, icon.isEmpty() ? u"note"_s : icon},
                       {u"color"_s, typeColor(look.value(u"color"_s).toString())}};
}

QColor AppTheme::typeColor(const QString &color) const
{
    static const QHash<QString, int> hues{{u"red"_s, 2},      {u"orange"_s, 28}, {u"yellow"_s, 48},
                                          {u"green"_s, 130},  {u"teal"_s, 172},  {u"blue"_s, 212},
                                          {u"purple"_s, 268}, {u"pink"_s, 328}};
    const QString name = color.trimmed().toLower();
    if (const auto hue = hues.find(name); hue != hues.end()) {
        const QColor base = theme().accent().toHsl();
        return QColor::fromHslF(float(hue.value()) / 360.0f, std::max(base.hslSaturationF(), 0.45f),
                                base.lightnessF());
    }
    if (name.startsWith(u'#') && QColor::isValidColorName(name))
        return QColor::fromString(name);
    return theme().textMuted();
}

} // namespace jot
