#include "jot/DataLinks.h"

#include "jot/JsonSchema.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// `[[target]]` or `[[target|label]]`, with the target as its first group.
const QRegularExpression &linkPattern()
{
    static const QRegularExpression pattern(uR"(\[\[([^\[\]|]+)(?:\|[^\[\]]*)?\]\])"_s);
    return pattern;
}

/// Every string in `value` that is one link alone, without what pads it.
void collectLinks(const QJsonValue &value, QSet<QString> *links)
{
    if (value.isString()) {
        const QString text = value.toString().trimmed();
        if (wholeLinkTarget(text))
            links->insert(text);
    } else if (value.isArray()) {
        for (const QJsonValue &each : value.toArray())
            collectLinks(each, links);
    } else if (value.isObject()) {
        for (const QJsonValue &each : value.toObject())
            collectLinks(each, links);
    }
}

/// A link standing alone as a value, and how the value around it is written.
struct Found
{
    QRegularExpressionMatch match;
    /// The link as the value holds it, with its quoting undone.
    QString link;
    /// The quote around the value: `"` or `'`, or none for a bare CSV or TSV field.
    QChar quote;
    /// Where the value's field starts and ends, padding included, for a bare field to quote.
    qsizetype fieldStart = 0;
    qsizetype fieldEnd = 0;
};

/// `text` as written inside `quote` in a file of `kind`, its escapes undone.
QString unquoted(const QString &kind, QChar quote, const QString &text)
{
    if (quote == u'\'')
        return QString(text).replace(u"''"_s, u"'"_s);
    if (quote != u'"')
        return text;
    if (kind == u"csv" || kind == u"tsv")
        return QString(text).replace(u"\"\""_s, u"\""_s);
    return QString(text).replace(u"\\\""_s, u"\""_s).replace(u"\\\\"_s, u"\\"_s);
}

/// `text` written to go inside `quote` in a file of `kind`.
QString quoted(const QString &kind, QChar quote, const QString &text)
{
    if (quote == u'\'')
        return QString(text).replace(u"'"_s, u"''"_s);
    if (quote != u'"')
        return text;
    if (kind == u"csv" || kind == u"tsv")
        return QString(text).replace(u"\""_s, u"\"\""_s);
    return QString(text).replace(u"\\"_s, u"\\\\"_s).replace(u"\""_s, u"\\\""_s);
}

/// The links written in `text` that some value holds alone: in JSON and YAML inside its quotes,
/// as YAML reads [[ ]] bare as a list, and in CSV or TSV filling its field, spaces around it
/// allowed either way.
QList<Found> linkMatches(const QString &kind, const QString &text)
{
    QList<Found> found;
    const std::optional<QJsonValue> data = dataAsJson(kind, text);
    if (!data)
        return found;
    QSet<QString> links;
    collectLinks(*data, &links);
    if (links.isEmpty())
        return found;
    const bool delimited = kind == u"csv" || kind == u"tsv";
    const QChar delimiter = kind == u"tsv" ? u'\t' : u',';
    const auto at = [&text](qsizetype i) { return i >= 0 && i < text.size() ? text.at(i) : u'\n'; };
    const auto padding = [&delimiter](QChar c) {
        return c == u' ' || (c == u'\t' && delimiter != u'\t');
    };
    // Where a quoted CSV or TSV field is open, as a newline inside one is no record's end. As the
    // table reads it: a quote opens a field only at its start, two inside are one, and a lone
    // one closes it; a quote anywhere else is the field's text.
    QList<bool> inQuotes;
    if (delimited) {
        inQuotes.resize(text.size());
        bool open = false;
        bool fieldStart = true;
        for (qsizetype i = 0; i < text.size(); ++i) {
            const QChar c = text.at(i);
            inQuotes[i] = open;
            if (open) {
                if (c != u'"')
                    continue;
                if (at(i + 1) == u'"') {
                    inQuotes[++i] = true;
                    continue;
                }
                open = false;
            } else if (c == u'"' && fieldStart) {
                open = true;
                inQuotes[i] = true;
                fieldStart = false;
            } else if (c == delimiter || c == u'\n' || c == u'\r') {
                fieldStart = true;
            } else if (!padding(c)) {
                fieldStart = false;
            }
        }
    }
    for (QRegularExpressionMatchIterator it = linkPattern().globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        qsizetype before = match.capturedStart(0) - 1;
        while (padding(at(before)))
            --before;
        qsizetype after = match.capturedEnd(0);
        while (padding(at(after)))
            ++after;
        const QChar open = at(before);
        const QChar close = at(after);
        // A quote doubled to escape it, as CSV and YAML's single quotes write one, is the value's
        // text, so the quotes around a link must each stand alone.
        const auto single = [&](qsizetype i) { return at(i - 1) != at(i) && at(i + 1) != at(i); };
        // A quote after a backslash, in JSON or YAML's double quotes, is the value's text too.
        const auto unescaped = [&](qsizetype i) {
            qsizetype slashes = 0;
            while (at(i - 1 - slashes) == u'\\')
                ++slashes;
            return slashes % 2 == 0;
        };
        // The quotes must open and close the value itself, not sit inside a longer one written in
        // the other quotes: after a key, a list's dash, a comma, a bracket or a line's start, and
        // before a comma, a bracket, a comment or the line's end.
        const auto opensValue = [&](qsizetype i) {
            qsizetype b = i - 1;
            while (padding(at(b)))
                --b;
            const QChar c = at(b);
            return c == u'\n' || c == u'\r' ||
                   (delimited ? c == delimiter : QStringView(u":-,[{").contains(c));
        };
        const auto closesValue = [&](qsizetype i) {
            qsizetype a = i + 1;
            while (padding(at(a)))
                ++a;
            const QChar c = at(a);
            return c == u'\n' || c == u'\r' ||
                   (delimited ? c == delimiter : QStringView(u",]}#").contains(c));
        };
        QChar quote;
        bool alone = false;
        if (delimited) {
            const bool start = open == u'\n' || open == u'\r' || open == delimiter;
            const bool end = close == u'\n' || close == u'\r' || close == delimiter;
            alone = (start && end && !inQuotes.at(match.capturedStart(0))) ||
                    (open == u'"' && close == u'"' && single(before) && single(after) &&
                     opensValue(before) && closesValue(after));
            quote = open == u'"' ? u'"' : QChar();
        } else if (open == u'\'' && kind == u"yaml") {
            alone = close == open && single(before) && single(after) && opensValue(before) &&
                    closesValue(after);
            quote = open;
        } else {
            alone = open == u'"' && close == open && unescaped(before) && opensValue(before) &&
                    closesValue(after);
            quote = open;
        }
        if (!alone)
            continue;
        const QString link = unquoted(kind, quote, match.captured(0));
        if (links.contains(link))
            found.append({match, link, quote, before + 1, after});
    }
    return found;
}

} // namespace

std::optional<QString> wholeLinkTarget(const QString &value)
{
    const QRegularExpressionMatch match = linkPattern().match(value.trimmed());
    if (!match.hasMatch() || match.capturedLength(0) != value.trimmed().size())
        return std::nullopt;
    const QString target = match.captured(1).trimmed();
    return target.isEmpty() ? std::nullopt : std::optional(target);
}

QString linkLabel(const QString &value)
{
    const QString text = value.trimmed();
    const qsizetype bar = text.indexOf(u'|');
    if (bar >= 0 && text.endsWith(u"]]"_s))
        return text.mid(bar + 1, text.size() - bar - 3).trimmed();
    const std::optional<QString> target = wholeLinkTarget(text);
    if (!target)
        return value;
    QString name =
        QUrl::fromPercentEncoding(target->section(u'#', 0, 0).section(u'/', -1).toUtf8());
    if (name.endsWith(u".md"_s, Qt::CaseInsensitive))
        name.chop(3);
    return name.isEmpty() ? *target : name;
}

QList<DataLink> dataLinks(const QString &kind, const QString &text)
{
    QList<DataLink> links;
    for (const Found &each : linkMatches(kind, text)) {
        const int line = int(QStringView(text).first(each.match.capturedStart(0)).count(u'\n')) + 1;
        links.append({*wholeLinkTarget(each.link), line});
    }
    return links;
}

QString rewriteDataLinks(const QString &kind, const QString &text,
                         const std::function<std::optional<QString>(const QString &raw)> &rewrite)
{
    QString result = text;
    const QList<Found> found = linkMatches(kind, text);
    const bool delimited = kind == u"csv" || kind == u"tsv";
    const QChar delimiter = kind == u"tsv" ? u'\t' : u',';
    // From the end, so each change leaves the places of those before it alone.
    for (auto it = found.crbegin(); it != found.crend(); ++it) {
        const QString raw = *wholeLinkTarget(it->link);
        const std::optional<QString> to = rewrite(raw);
        if (!to || *to == raw)
            continue;
        // The link as the value will hold it, its label kept.
        const qsizetype bar = it->link.indexOf(u'|');
        const QString link = u"[["_s + *to + (bar >= 0 ? it->link.mid(bar) : u"]]"_s);
        // A bare field that the new link cannot sit in unquoted is quoted whole.
        if (delimited && it->quote.isNull() &&
            (link.contains(delimiter) || link.contains(u'"') || link.contains(u'\n'))) {
            result.replace(it->fieldStart, it->fieldEnd - it->fieldStart,
                           u'"' + quoted(kind, u'"', link) + u'"');
            continue;
        }
        result.replace(it->match.capturedStart(0), it->match.capturedLength(0),
                       quoted(kind, it->quote, link));
    }
    return result;
}

} // namespace jot
