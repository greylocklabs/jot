#include "jot/Footnote.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// Where code spans are in `line`, so marks in them are left alone.
QList<std::pair<qsizetype, qsizetype>> codeSpans(QStringView line)
{
    static const QRegularExpression span(uR"((`+).+?\1)"_s);
    QList<std::pair<qsizetype, qsizetype>> spans;
    for (const QRegularExpressionMatch &m : span.globalMatchView(line))
        spans.append({m.capturedStart(), m.capturedEnd()});
    return spans;
}

bool isFenceLine(QStringView line)
{
    const QStringView trimmed = line.trimmed();
    return trimmed.startsWith(u"```") || trimmed.startsWith(u"~~~");
}

} // namespace

QString footnoteKey(QStringView label)
{
    return label.toString().toLower();
}

std::optional<FootnoteDefinition> readFootnoteDefinition(QStringView line)
{
    static const QRegularExpression definition(uR"(^ {0,3}\[\^([^\]\s]+)\]:[ \t]?)"_s);
    const QRegularExpressionMatch m = definition.matchView(line);
    if (!m.hasMatch())
        return std::nullopt;
    return FootnoteDefinition{m.captured(1), line.sliced(m.capturedEnd()).trimmed().toString(),
                              m.capturedEnd()};
}

QList<FootnoteRef> footnoteRefs(QStringView line)
{
    QList<FootnoteRef> refs;
    const auto spans = codeSpans(line);
    const auto inCode = [&](qsizetype at) {
        return std::ranges::any_of(
            spans, [at](const auto &span) { return at >= span.first && at < span.second; });
    };
    const qsizetype from = readFootnoteDefinition(line) ? line.indexOf(u"]:") + 2 : qsizetype(0);
    static const QRegularExpression labeled(uR"(\[\^([^\]\s]+)\](?!:))"_s);
    for (const QRegularExpressionMatch &m : labeled.globalMatchView(line, from)) {
        if (!inCode(m.capturedStart()))
            refs.append({m.capturedStart(), m.capturedEnd(), m.captured(1), {}});
    }
    // An inline note's brackets may hold others, as a link's.
    for (qsizetype at = line.indexOf(u"^[", from); at >= 0; at = line.indexOf(u"^[", at + 1)) {
        if (inCode(at))
            continue;
        int depth = 0;
        qsizetype end = -1;
        for (qsizetype i = at + 1; i < line.size(); ++i) {
            if (line.at(i) == u'\\') {
                ++i;
            } else if (line.at(i) == u'[') {
                ++depth;
            } else if (line.at(i) == u']' && --depth == 0) {
                end = i + 1;
                break;
            }
        }
        if (end < 0 || end - at <= 3)
            continue;
        refs.append({at, end, {}, line.sliced(at + 2, end - at - 3).toString()});
        at = end - 1;
    }
    std::ranges::sort(refs, {}, &FootnoteRef::start);
    // A mark inside another, as `[^a]` inside an inline note, is that note's text.
    qsizetype end = 0;
    refs.removeIf([&end](const FootnoteRef &ref) {
        if (ref.start < end)
            return true;
        end = ref.end;
        return false;
    });
    return refs;
}

std::optional<FootnoteQuery> footnoteAt(QStringView text, qsizetype position)
{
    if (position < 2 || position > text.size())
        return std::nullopt;
    for (qsizetype at = position - 1; at >= 1; --at) {
        const QChar c = text.at(at);
        if (c == u'^' && text.at(at - 1) == u'[')
            return FootnoteQuery{at + 1, text.sliced(at + 1, position - at - 1).toString()};
        if (c == u']' || c == u'[' || c.isSpace())
            return std::nullopt;
    }
    return std::nullopt;
}

QStringList footnoteLabels(QStringView body)
{
    QStringList labels;
    bool fenced = false;
    for (const QStringView line : body.split(u'\n')) {
        if (isFenceLine(line))
            fenced = !fenced;
        else if (const std::optional<FootnoteDefinition> definition =
                     fenced ? std::nullopt : readFootnoteDefinition(line))
            labels.append(definition->label);
    }
    return labels;
}

namespace {

/// The definitions in `lines`, each with the indented lines that carry it on, the first of a
/// label winning; and which lines they take.
QHash<QString, QString> definitionsIn(const QList<QStringView> &lines, QList<bool> *taken = nullptr)
{
    QHash<QString, QString> definitions;
    if (taken)
        *taken = QList<bool>(lines.size(), false);
    bool fenced = false;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (isFenceLine(lines.at(i))) {
            fenced = !fenced;
            continue;
        }
        const std::optional<FootnoteDefinition> definition =
            fenced ? std::nullopt : readFootnoteDefinition(lines.at(i));
        if (!definition)
            continue;
        QString text = definition->text;
        if (taken)
            (*taken)[i] = true;
        while (i + 1 < lines.size() &&
               (lines.at(i + 1).startsWith(u"    ") || lines.at(i + 1).startsWith(u'\t'))) {
            text += u' ' + lines.at(++i).trimmed().toString();
            if (taken)
                (*taken)[i] = true;
        }
        const QString key = footnoteKey(definition->label);
        if (!definitions.contains(key))
            definitions.insert(key, text.trimmed());
    }
    return definitions;
}

} // namespace

QHash<QString, QString> footnoteDefinitions(QStringView body)
{
    return definitionsIn(body.split(u'\n'));
}

QString footnotesForReading(QStringView markdown, QStringView whole, int *count)
{
    if (count)
        *count = 0;
    const QList<QStringView> lines = markdown.split(u'\n');
    QList<bool> dropped;
    QHash<QString, QString> definitions = definitionsIn(lines, &dropped);
    if (!whole.isNull())
        definitions = definitionsIn(whole.split(u'\n'));
    if (definitions.isEmpty() && !markdown.contains(u"^["))
        return markdown.toString();

    QHash<QString, int> numbers;
    QStringList notes;
    QStringList out;
    bool fenced = false;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (dropped.at(i))
            continue;
        const QStringView line = lines.at(i);
        if (isFenceLine(line))
            fenced = !fenced;
        if (fenced || isFenceLine(line)) {
            out.append(line.toString());
            continue;
        }
        QString written;
        qsizetype from = 0;
        for (const FootnoteRef &ref : footnoteRefs(line)) {
            int number = 0;
            if (ref.isInline()) {
                notes.append(ref.text);
                number = int(notes.size());
            } else {
                const QString key = footnoteKey(ref.label);
                if (!definitions.contains(key))
                    continue;
                number = numbers.value(key);
                if (number == 0) {
                    notes.append(definitions.value(key));
                    number = int(notes.size());
                    numbers.insert(key, number);
                }
            }
            written += line.sliced(from, ref.start - from);
            written += u"[%1](jot-footnote:%1)"_s.arg(number);
            from = ref.end;
        }
        written += line.sliced(from);
        out.append(written);
    }
    QString read = out.join(u'\n');
    if (notes.isEmpty())
        return read;
    if (count)
        *count = int(notes.size());
    if (!read.endsWith(u'\n'))
        read += u'\n';
    read += u"\n---\n\n"_s;
    for (qsizetype i = 0; i < notes.size(); ++i)
        read += u"%1. %2\n"_s.arg(i + 1).arg(notes.at(i));
    return read;
}

} // namespace jot
