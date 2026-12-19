#include "jot/DataLinks.h"

#include "jot/JsonSchema.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// `[[target]]` or `[[target|label]]`, with the target as its first group.
const QRegularExpression &linkPattern()
{
    static const QRegularExpression pattern(uR"(\[\[([^\[\]|]+)(?:\|[^\[\]]*)?\]\])"_s);
    return pattern;
}

/// Every string in `value` that is one link alone, as written.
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

/// The links written in `text` that some value holds alone, each with where it is.
QList<QRegularExpressionMatch> linkMatches(const QString &kind, const QString &text)
{
    QList<QRegularExpressionMatch> found;
    const std::optional<QJsonValue> data = dataAsJson(kind, text);
    if (!data)
        return found;
    QSet<QString> links;
    collectLinks(*data, &links);
    if (links.isEmpty())
        return found;
    // A value alone: in JSON and YAML inside its quotes, as YAML reads [[ ]] bare as a list, and
    // in CSV or TSV filling its field.
    const bool delimited = kind == u"csv" || kind == u"tsv";
    const QChar delimiter = kind == u"tsv" ? u'\t' : u',';
    const auto at = [&text](qsizetype i) { return i >= 0 && i < text.size() ? text.at(i) : u'\n'; };
    for (QRegularExpressionMatchIterator it = linkPattern().globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        if (!links.contains(match.captured(0)))
            continue;
        const QChar before = at(match.capturedStart(0) - 1);
        const QChar after = at(match.capturedEnd(0));
        const bool alone = delimited ? (before == u'\n' || before == delimiter || before == u'"') &&
                                           (after == u'\n' || after == u'\r' ||
                                            after == delimiter || after == u'"')
                                     : (before == u'"' || before == u'\'') && after == before;
        if (alone)
            found.append(match);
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
    QString name = target->section(u'#', 0, 0).section(u'/', -1);
    if (name.endsWith(u".md"_s, Qt::CaseInsensitive))
        name.chop(3);
    return name.isEmpty() ? *target : name;
}

QList<DataLink> dataLinks(const QString &kind, const QString &text)
{
    QList<DataLink> links;
    for (const QRegularExpressionMatch &match : linkMatches(kind, text)) {
        const int line = int(QStringView(text).first(match.capturedStart(0)).count(u'\n')) + 1;
        links.append({match.captured(1).trimmed(), line});
    }
    return links;
}

QString rewriteDataLinks(const QString &kind, const QString &text,
                         const std::function<std::optional<QString>(const QString &raw)> &rewrite)
{
    QString result = text;
    const QList<QRegularExpressionMatch> matches = linkMatches(kind, text);
    // From the end, so each change leaves the places of those before it alone.
    for (auto it = matches.crbegin(); it != matches.crend(); ++it) {
        const std::optional<QString> to = rewrite(it->captured(1).trimmed());
        if (to && *to != it->captured(1).trimmed())
            result.replace(it->capturedStart(1), it->capturedLength(1), *to);
    }
    return result;
}

} // namespace jot
