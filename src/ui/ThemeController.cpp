#include "ThemeController.h"

#include "greylock/Color.h"
#include "greylock/ThemeLoader.h"
#include "jot/Callout.h"
#include "jot/CodeColors.h"
#include "jot/Logging.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QTextBoundaryFinder>
#include <QTimer>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace jot {

ThemeController::ThemeController(QObject *parent)
    : QObject(parent), m_spec(greylock::ThemeLoader::defaultTheme()),
      m_watcher(new QFileSystemWatcher(this))
{
    // Bundled so the default theme looks the same everywhere; a theme may still
    // name any installed family.
    for (const char *font :
         {":/jot/fonts/Nunito-Variable.ttf", ":/jot/fonts/Fraunces-Variable.ttf"}) {
        if (QFontDatabase::addApplicationFont(QString::fromLatin1(font)) < 0)
            qCWarning(lcTheme) << "could not load the bundled font" << font;
    }
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        // Editors often save by writing a new file and renaming it, which briefly
        // removes the watched path, so reload a moment later and re-watch.
        QTimer::singleShot(100, this, &ThemeController::reloadWatchedFile);
    });
}

void ThemeController::setDesktopTextScale(qreal scale)
{
    scale = std::clamp(scale, 0.5, 3.0);
    if (qFuzzyCompare(scale, m_desktopTextScale))
        return;
    m_desktopTextScale = scale;
    Q_EMIT textScaleChanged();
}

void ThemeController::setUserTextScale(qreal scale)
{
    scale = std::clamp(scale, 0.5, 3.0);
    if (qFuzzyCompare(scale, m_userTextScale))
        return;
    m_userTextScale = scale;
    Q_EMIT textScaleChanged();
}

ThemeController *ThemeController::instance()
{
    static ThemeController *theme = new ThemeController(QCoreApplication::instance());
    return theme;
}

ThemeController *ThemeController::create(QQmlEngine *, QJSEngine *)
{
    ThemeController *theme = instance();
    QJSEngine::setObjectOwnership(theme, QJSEngine::CppOwnership);
    return theme;
}

QStringList ThemeController::load(const QString &idOrPath)
{
    const greylock::ThemeLoadResult result = greylock::ThemeLoader::load(idOrPath);
    if (!result.ok())
        return result.errors;

    if (!m_watchedPath.isEmpty())
        m_watcher->removePath(m_watchedPath);
    m_watchedPath = greylock::ThemeLoader::isPath(idOrPath) ? QFileInfo(idOrPath).absoluteFilePath()
                                                            : QString();
    if (!m_watchedPath.isEmpty())
        m_watcher->addPath(m_watchedPath);

    m_spec = result.theme;
    m_warnings = result.warnings;
    qCInfo(lcTheme) << "loaded theme" << m_spec.name << "from" << idOrPath;
    for (const QString &warning : m_warnings)
        qCInfo(lcTheme) << "theme warning:" << warning;
    Q_EMIT changed();
    return {};
}

void ThemeController::reloadWatchedFile()
{
    if (m_watchedPath.isEmpty())
        return;
    if (!m_watcher->files().contains(m_watchedPath) && QFileInfo::exists(m_watchedPath))
        m_watcher->addPath(m_watchedPath);

    const greylock::ThemeLoadResult result =
        greylock::ThemeLoader::loadFile(m_watchedPath, greylock::ThemeLoader::defaultTheme());
    if (!result.ok()) {
        // A half-typed edit should not wipe the look; keep the last good theme.
        for (const QString &error : result.errors)
            qCWarning(lcTheme).noquote() << m_watchedPath << "not applied:" << error;
        return;
    }
    m_spec = result.theme;
    m_warnings = result.warnings;
    qCInfo(lcTheme) << "reloaded theme" << m_spec.name;
    Q_EMIT changed();
}

QColor ThemeController::tint(const QColor &color, qreal alpha) const
{
    QColor tinted = color;
    tinted.setAlphaF(float(alpha));
    return tinted;
}

QColor ThemeController::buttonEdge() const
{
    const QColor accent = m_spec.colors.accent.toHsl();
    const QColor accentEdge = m_spec.colors.accentEdge.toHsl();
    const double darkening =
        accent.lightnessF() > 0
            ? std::clamp<double>(accentEdge.lightnessF() / accent.lightnessF(), 0.0, 1.0)
            : 1.0;
    const QColor face = m_spec.colors.surfaceAlt.toHsl();
    double lightness = face.lightnessF() * darkening;
    // On a dark background a plain button's face is barely lighter than it, and an edge darker
    // still would vanish: it stays a step above the background, under the face.
    const double ground = m_spec.colors.background.toHsl().lightnessF();
    if (ground < face.lightnessF())
        lightness = std::min<double>(face.lightnessF(), std::max(lightness, ground + 0.06));
    return QColor::fromHslF(face.hslHueF(), face.hslSaturationF(), float(lightness)).toRgb();
}

QColor ThemeController::dangerEdge() const
{
    return m_spec.colors.danger.darker(140);
}

QColor ThemeController::sticker(double hue, Part part) const
{
    const greylock::ThemeSpec::Calendar &c = m_spec.calendar;
    switch (part) {
    case Part::Ink: {
        // The theme's sticker ink, unless it is too faint on this hue; then its text or page.
        const QColor fill = sticker(hue, Part::Fill);
        const QColor ink = greylock::color::fromOklch({c.inkLightness, c.inkChroma, hue});
        if (greylock::color::contrastRatio(ink, fill) >= 4.5)
            return ink;
        return greylock::color::contrastRatio(text(), fill) >=
                       greylock::color::contrastRatio(bg(), fill)
                   ? text()
                   : bg();
    }
    case Part::Edge: return greylock::color::fromOklch({c.edgeLightness, c.edgeChroma, hue});
    case Part::Fill: break;
    }
    return greylock::color::fromOklch({c.lightness, c.chroma, hue});
}

DiagramStyle ThemeController::diagramColors() const
{
    // Sticker-colored like calendars: the accent's hue first, then hues 135 degrees on, so
    // neighboring sections differ and all eight do.
    const double hue = greylock::color::toOklch(accent()).hue;
    DiagramStyle style;
    for (int i = 0; i < 8; ++i)
        style.series.append(sticker(std::fmod(hue + i * 135.0, 360.0), Part::Fill));
    style.onLight = m_spec.dark ? bg() : text();
    style.onDark = m_spec.dark ? text() : bg();
    return style;
}

QColor ThemeController::dangerText() const
{
    // Whichever of the theme's own text and background reads better on the red.
    const QColor &red = m_spec.colors.danger;
    const QColor &text = m_spec.colors.text, &ground = m_spec.colors.background;
    return greylock::color::contrastRatio(text, red) >= greylock::color::contrastRatio(ground, red)
               ? text
               : ground;
}

QColor ThemeController::shadowColor() const
{
    QColor shadow = m_spec.shadow.color;
    shadow.setAlphaF(float(m_spec.shadow.opacity));
    return shadow;
}

double ThemeController::contrast(const QColor &a, const QColor &b) const
{
    return greylock::color::contrastRatio(a, b);
}

QVariantList ThemeController::swatches() const
{
    const greylock::ThemeSpec::Colors &c = m_spec.colors;
    const std::pair<const char *, QColor> tokens[] = {
        {"background", c.background},  {"surface", c.surface},      {"surface-alt", c.surfaceAlt},
        {"hairline", c.hairline},      {"border", c.border},        {"text", c.text},
        {"text-muted", c.textMuted},   {"text-faint", c.textFaint}, {"accent", c.accent},
        {"accent-text", c.accentText}, {"danger", c.danger},        {"edge", c.edge},
        {"accent-edge", c.accentEdge},
    };
    QVariantList list;
    for (const auto &[name, color] : tokens)
        list.append(QVariantMap{{QStringLiteral("name"), QLatin1String(name)},
                                {QStringLiteral("color"), color}});
    return list;
}

int ThemeController::easingBounce() const
{
    return m_spec.motion.bounce > 0 ? QEasingCurve::OutBack : QEasingCurve::OutCubic;
}

QString ThemeController::noteFontFamily(const QString &choice) const
{
    if (choice == u"mono")
        return m_spec.type.monoFamily.isEmpty() ? QStringLiteral("monospace")
                                                : m_spec.type.monoFamily;
    if (choice == u"serif")
        return m_spec.type.displayFamily.isEmpty() ? QStringLiteral("serif")
                                                   : m_spec.type.displayFamily;
    return editorFontFamily();
}

qreal ThemeController::columnWidth(int characters, const QFont &font, bool exact) const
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

qreal ThemeController::widestUnbreakable(const QString &text, const QFont &font) const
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

int ThemeController::fittingPixelSize(const QString &text, const QFont &font, qreal width,
                                      int smallest) const
{
    const int full = font.pixelSize() > 0 ? font.pixelSize() : smallest;
    const qreal widest = widestUnbreakable(text, font);
    if (widest <= width || widest <= 0)
        return full;
    return std::clamp(int(std::floor(full * width / widest)), std::min(smallest, full), full);
}

QColor ThemeController::calloutColor(const QString &kind) const
{
    const std::optional<Callout> read = readCallout(u"> [!"_s + kind + u"]"_s);
    return jot::calloutColor(m_spec, read ? read->kind : CalloutKind::Note);
}

QColor ThemeController::priorityColor(int priority) const
{
    const CodeColors code = codeColors(m_spec);
    switch (priority) {
    case 1: return danger();
    case 2: return code.number;
    case 3: return code.type;
    case 4: return textMuted();
    default: return Qt::transparent;
    }
}

QColor ThemeController::typeColor(const QString &color) const
{
    static const QHash<QString, int> hues{{u"red"_s, 2},      {u"orange"_s, 28}, {u"yellow"_s, 48},
                                          {u"green"_s, 130},  {u"teal"_s, 172},  {u"blue"_s, 212},
                                          {u"purple"_s, 268}, {u"pink"_s, 328}};
    const QString name = color.trimmed().toLower();
    if (const auto hue = hues.find(name); hue != hues.end()) {
        const QColor base = accent().toHsl();
        return QColor::fromHslF(float(hue.value()) / 360.0f, std::max(base.hslSaturationF(), 0.45f),
                                base.lightnessF());
    }
    if (name.startsWith(u'#') && QColor::isValidColorName(name))
        return QColor::fromString(name);
    return textMuted();
}

} // namespace jot
