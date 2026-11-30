#include "jot/Callout.h"

#include "greylock/Color.h"
#include "greylock/ThemeSpec.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

CalloutKind kindOf(const QString &type)
{
    // Obsidian's types and their aliases, drawn as the GitHub kind nearest in color and meaning.
    static const QHash<QString, CalloutKind> kinds{
        {u"tip"_s, CalloutKind::Tip},
        {u"hint"_s, CalloutKind::Tip},
        {u"success"_s, CalloutKind::Tip},
        {u"check"_s, CalloutKind::Tip},
        {u"done"_s, CalloutKind::Tip},
        {u"important"_s, CalloutKind::Important},
        {u"question"_s, CalloutKind::Important},
        {u"help"_s, CalloutKind::Important},
        {u"faq"_s, CalloutKind::Important},
        {u"example"_s, CalloutKind::Important},
        {u"warning"_s, CalloutKind::Warning},
        {u"attention"_s, CalloutKind::Warning},
        {u"caution"_s, CalloutKind::Caution},
        {u"failure"_s, CalloutKind::Caution},
        {u"fail"_s, CalloutKind::Caution},
        {u"missing"_s, CalloutKind::Caution},
        {u"danger"_s, CalloutKind::Caution},
        {u"error"_s, CalloutKind::Caution},
        {u"bug"_s, CalloutKind::Caution},
    };
    return kinds.value(type, CalloutKind::Note);
}

} // namespace

QString Callout::shownTitle() const
{
    if (!title.isEmpty())
        return title;
    return type.isEmpty() ? QString() : type.first(1).toUpper() + type.mid(1);
}

int quoteDepth(QStringView line)
{
    int depth = 0;
    for (const QChar c : line) {
        if (c == u'>')
            ++depth;
        else if (c != u' ' && c != u'\t')
            break;
    }
    return depth;
}

std::optional<Callout> readCallout(QStringView line)
{
    static const QRegularExpression pattern(
        uR"(^\s*((?:>\s?)+)(\[!([A-Za-z][\w-]*)\]([-+]?))[ \t]*(.*?)\s*$)"_s);
    const QRegularExpressionMatch m = pattern.matchView(line);
    if (!m.hasMatch())
        return std::nullopt;
    Callout callout;
    callout.type = m.captured(3).toLower();
    callout.kind = kindOf(callout.type);
    callout.title = m.captured(5);
    if (m.capturedLength(4) > 0)
        callout.fold = m.captured(4).front();
    callout.depth = int(m.captured(1).count(u'>'));
    callout.markerStart = m.capturedStart(2);
    callout.markerEnd = m.capturedEnd(2);
    callout.titleStart = m.capturedLength(5) > 0 ? m.capturedStart(5) : line.size();
    return callout;
}

QString calloutsForReading(QStringView markdown)
{
    QString apart;
    apart.reserve(markdown.size());
    bool fenced = false;
    bool inCallout = false;
    for (qsizetype at = 0; at < markdown.size();) {
        qsizetype end = markdown.indexOf(u'\n', at);
        end = end < 0 ? markdown.size() : end + 1;
        const QStringView line = markdown.sliced(at, end - at);
        const QStringView trimmed = line.trimmed();
        // A blank line ends the callout's quote; a quote after it would be drawn as part of it.
        if (inCallout && trimmed.isEmpty()) {
            inCallout = false;
            qsizetype next = end;
            while (next < markdown.size()) {
                qsizetype after = markdown.indexOf(u'\n', next);
                after = after < 0 ? markdown.size() : after + 1;
                if (!markdown.sliced(next, after - next).trimmed().isEmpty())
                    break;
                next = after;
            }
            if (next < markdown.size() && markdown.sliced(next).trimmed().startsWith(u'>'))
                apart += u'\n' + QString(kCalloutEnd) + u'\n';
        }
        apart += line;
        if (trimmed.startsWith(u"```") || trimmed.startsWith(u"~~~")) {
            fenced = !fenced;
        } else if (const std::optional<Callout> callout =
                       fenced ? std::nullopt : readCallout(line)) {
            inCallout = true;
            if (end < markdown.size()) {
                if (!line.endsWith(u'\n'))
                    apart += u'\n';
                apart += QString(callout->depth, u'>') + u'\n';
            }
        }
        at = end;
    }
    return apart;
}

QList<CalloutFold> calloutFolds(QStringView body, const QStringList &taken)
{
    QList<CalloutFold> folds;
    QHash<QString, int> seen;
    bool fenced = false;
    CalloutFold *open = nullptr;
    int depth = 0;
    for (qsizetype at = 0; at < body.size();) {
        qsizetype end = body.indexOf(u'\n', at);
        end = end < 0 ? body.size() : end + 1;
        QStringView line = body.sliced(at, end - at);
        if (line.endsWith(u'\n'))
            line.chop(1);
        if (open && quoteDepth(line) >= depth) {
            open->end = end;
        } else {
            open = nullptr;
            const QStringView trimmed = line.trimmed();
            if (trimmed.startsWith(u"```") || trimmed.startsWith(u"~~~"))
                fenced = !fenced;
            else if (const std::optional<Callout> callout =
                         fenced ? std::nullopt : readCallout(line);
                     callout && !callout->fold.isNull()) {
                const QString base = u"> "_s + callout->shownTitle();
                int count = ++seen[base];
                QString key = count > 1 ? u"%1 (%2)"_s.arg(base).arg(count) : base;
                while (taken.contains(key))
                    key = u"%1 (%2)"_s.arg(base).arg(count = ++seen[base]);
                folds.append({key, at, end, end, callout->fold == u'-'});
                open = &folds.last();
                depth = callout->depth;
            }
        }
        at = end;
    }
    // One with nothing under it has nothing to fold.
    folds.removeIf([](const CalloutFold &fold) { return fold.start == fold.end; });
    return folds;
}

QString calloutKindName(CalloutKind kind)
{
    switch (kind) {
    case CalloutKind::Note: return u"note"_s;
    case CalloutKind::Tip: return u"tip"_s;
    case CalloutKind::Important: return u"important"_s;
    case CalloutKind::Warning: return u"warning"_s;
    case CalloutKind::Caution: return u"caution"_s;
    }
    return u"note"_s;
}

QColor calloutColor(const greylock::ThemeSpec &theme, CalloutKind kind)
{
    if (kind == CalloutKind::Caution)
        return theme.colors.danger;
    const greylock::color::Oklch accent = greylock::color::toOklch(theme.colors.accent);
    const double hue = kind == CalloutKind::Note        ? 250
                       : kind == CalloutKind::Tip       ? 150
                       : kind == CalloutKind::Important ? 305
                                                        : 75;
    return greylock::color::fromOklch({accent.lightness, std::max(accent.chroma, 0.1), hue});
}

} // namespace jot
