#include "jot/NoteScan.h"

#include "jot/TaskLine.h"
#include "jot/Vault.h"
#include "jot/WebVideo.h"

#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// A checkbox line: its mark, then its words.
const QRegularExpression &checkboxLine()
{
    static const QRegularExpression line(uR"(^\s*(?:[-*+]|\d+[.)])\s+\[([ xX-])\]\s*(.*?)\s*$)"_s);
    return line;
}

/// `line` with its code spans blanked out, so their contents match nothing.
QString withoutCodeSpans(const QString &line)
{
    QString result = line;
    qsizetype i = 0;
    while (i < result.size()) {
        if (result[i] != u'`') {
            ++i;
            continue;
        }
        qsizetype ticks = 0;
        while (i + ticks < result.size() && result[i + ticks] == u'`')
            ++ticks;
        const QString fence(ticks, u'`');
        const qsizetype close = result.indexOf(fence, i + ticks);
        if (close < 0)
            break;
        for (qsizetype j = i; j < close + ticks; ++j)
            result[j] = u' ';
        i = close + ticks;
    }
    return result;
}

bool isUrl(const QString &target)
{
    static const QRegularExpression scheme(u"^[A-Za-z][A-Za-z0-9+.-]*:"_s);
    return scheme.match(target).hasMatch();
}

const QRegularExpression &markdownPattern()
{
    static const QRegularExpression markdown(
        uR"((!?)\[(?:[^\[\]]|\[[^\[\]]*\])*\]\(\s*(<[^>]*>|[^\s)]+)(?:\s+(?:"[^"]*"|'[^']*'))?\s*\))"_s);
    return markdown;
}

/// A reference link's definition, `[label]: target "title"`, on a line of its own: the label is
/// captured first and the target, as written, second. A footnote's, `[^1]: words`, is not one.
const QRegularExpression &definitionPattern()
{
    static const QRegularExpression definition(
        uR"(^ {0,3}\[(?!\^)([^\[\]]+)\]:[ \t]*(<[^>]*>|\S+)(?:[ \t]+(?:"[^"]*"|'[^']*'|\([^)]*\)))?[ \t]*$)"_s);
    return definition;
}

/// Calls `visit` with each line of `body` that is prose rather than code: its number in the
/// file, where it starts in `body`, and its text with code spans blanked out.
void forEachProseLine(QStringView body, int firstLine,
                      const std::function<void(int, qsizetype, const QString &)> &visit)
{
    static const QRegularExpression fence(uR"(^\s{0,3}(```+|~~~+))"_s);
    QString openFence;
    int number = firstLine - 1;
    qsizetype offset = 0;
    while (offset <= body.size()) {
        qsizetype end = body.indexOf(u'\n', offset);
        if (end < 0)
            end = body.size();
        ++number;
        QString line = body.sliced(offset, end - offset).toString();
        const qsizetype start = offset;
        offset = end + 1;
        if (line.endsWith(u'\r'))
            line.chop(1);

        const QRegularExpressionMatch fenceMatch = fence.match(line);
        if (!openFence.isEmpty()) {
            if (fenceMatch.hasMatch() && fenceMatch.captured(1).front() == openFence.front() &&
                fenceMatch.captured(1).size() >= openFence.size())
                openFence.clear();
            continue;
        }
        if (fenceMatch.hasMatch()) {
            openFence = fenceMatch.captured(1);
            continue;
        }
        // Indented code, four spaces or a tab in, unless it is part of a list.
        if ((line.startsWith(u"    "_s) || line.startsWith(u'\t')) &&
            !QStringView(line).trimmed().startsWith(u'-') &&
            !QStringView(line).trimmed().startsWith(u'*'))
            continue;
        visit(number, start, line);
    }
}

const QRegularExpression &tagPattern()
{
    static const QRegularExpression tag(
        uR"((?:^|(?<=[\s(,]))#([\p{L}\p{N}_/-]*[\p{L}_/-][\p{L}\p{N}_/-]*))"_s);
    return tag;
}

} // namespace

NoteScan scanNote(QStringView body, int firstLine)
{
    const QRegularExpression &tag = tagPattern();
    static const QRegularExpression task(uR"(^\s*(?:[-*+]|\d+[.)])\s+\[([ xX-])\]\s+(.*)$)"_s);

    NoteScan scan;
    forEachProseLine(body, firstLine, [&](int number, qsizetype, const QString &line) {
        if (const QRegularExpressionMatch m = task.match(line); m.hasMatch()) {
            // Cancelled, by its box or in words, it is closed but not done; else ticked, or
            // said done in words.
            const QList<TaskMarker> markers = taskMarkers(m.captured(2));
            const auto said = [&markers](TaskMarker::Kind kind) {
                return std::ranges::any_of(
                    markers, [kind](const TaskMarker &marker) { return marker.kind == kind; });
            };
            const bool cancelled = m.captured(1) == u"-" || said(TaskMarker::Cancelled);
            const bool done = !cancelled && (m.captured(1) != u" " || said(TaskMarker::Done));
            scan.tasks.append({number, done, m.captured(2).trimmed(), cancelled});
        }

        const QString text = withoutCodeSpans(line);
        QString rest = text;
        // A reference link's definition is the link, wherever `[text][label]` uses it.
        if (const QRegularExpressionMatch m = definitionPattern().match(text); m.hasMatch()) {
            QString target = m.captured(2);
            if (target.startsWith(u'<'))
                target = target.mid(1, target.size() - 2);
            if (!target.isEmpty() && !target.startsWith(u'#') && !isUrl(target))
                scan.links.append({target, u"link"_s, number});
            return;
        }
        // Each with where it starts, so the line's links keep the order they are written in.
        QList<std::pair<qsizetype, NoteScan::Link>> found;
        for (const QRegularExpressionMatch &m : markdownPattern().globalMatch(rest)) {
            QString target = m.captured(2);
            if (target.startsWith(u'<'))
                target = target.mid(1, target.size() - 2);
            if (!target.isEmpty() && !target.startsWith(u'#') && !isUrl(target))
                found.append({m.capturedStart(),
                              {target, m.captured(1).isEmpty() ? u"link"_s : u"embed"_s, number}});
            rest.replace(m.capturedStart(), m.capturedLength(), QString(m.capturedLength(), u' '));
        }
        std::ranges::sort(found, {}, &std::pair<qsizetype, NoteScan::Link>::first);
        for (const auto &[at, link] : std::as_const(found))
            scan.links.append(link);
        for (const QRegularExpressionMatch &m : tag.globalMatch(rest)) {
            QString name = m.captured(1);
            while (name.endsWith(u'/'))
                name.chop(1);
            if (!name.isEmpty() && !scan.tags.contains(name, Qt::CaseInsensitive))
                scan.tags.append(name);
        }
    });
    return scan;
}

QList<Heading> allHeadingsOf(QStringView body)
{
    static const QRegularExpression heading(
        uR"(^ {0,3}((?:>\s?|[*+-]\s+|\d+[.)]\s+)*)(#{1,6})(?:\s+(.*?))?(?:\s+#+)?\s*$)"_s);
    // A line of = or - under a line of text makes it a heading, in a quote or a list item too:
    // the quote marks before each, and the list item's mark, set the two lines apart.
    static const QRegularExpression underline(uR"(^( *)((?:>\s?)*)( *)(=+|-+)\s*$)"_s);
    // A rule, or an underline, is no text to underline.
    static const QRegularExpression rule(uR"(^[\s>]*(?:[-*_=]\s*)+$)"_s);
    static const QRegularExpression text(
        uR"(^ {0,3}((?:>\s?)*) {0,3}((?:[*+-]|\d+[.)])\s+)?((?![#>|])\S.*)$)"_s);
    QList<Heading> found;
    int lastNumber = -1;
    qsizetype lastStart = 0;
    QString last;
    forEachProseLine(body, 1, [&](int number, qsizetype start, const QString &line) {
        if (const QRegularExpressionMatch m = heading.match(line); m.hasMatch()) {
            found.append({int(m.capturedLength(2)), m.captured(3).trimmed(), start,
                          m.capturedLength(1) > 0});
        } else if (const QRegularExpressionMatch u = underline.match(line);
                   u.hasMatch() && number == lastNumber + 1 && !rule.match(last).hasMatch()) {
            const QRegularExpressionMatch t = text.match(last);
            const auto quotes = [](const QString &marks) { return marks.count(u'>'); };
            const bool listed = t.hasMatch() && t.capturedLength(2) > 0;
            // Under a list item, only a line indented into the item underlines it; one at the
            // margin is a rule after the list.
            const qsizetype indent = u.capturedLength(1) + u.capturedLength(3);
            if (t.hasMatch() && quotes(t.captured(1)) == quotes(u.captured(2)) &&
                (listed ? indent >= 2 : indent <= 3))
                found.append({u.captured(4).front() == u'=' ? 1 : 2, t.captured(3).trimmed(),
                              lastStart, listed || quotes(u.captured(2)) > 0});
        }
        lastNumber = number;
        lastStart = start;
        last = line;
    });
    return found;
}

QList<Heading> headingsOf(QStringView body)
{
    QList<Heading> found = allHeadingsOf(body);
    found.removeIf([](const Heading &heading) { return heading.nested; });
    return found;
}

QStringList headingKeys(const QList<Heading> &headings)
{
    QStringList keys;
    QHash<QString, int> seen;
    for (const Heading &heading : headings) {
        const int count = ++seen[heading.text];
        keys.append(count == 1 ? heading.text : u"%1 (%2)"_s.arg(heading.text).arg(count));
    }
    return keys;
}

std::pair<qsizetype, qsizetype> sectionOf(QStringView body, const QList<Heading> &headings,
                                          qsizetype index)
{
    const Heading &heading = headings.at(index);
    const auto lineAfter = [body](qsizetype at) {
        const qsizetype end = body.indexOf(u'\n', at);
        return end < 0 ? body.size() : end + 1;
    };
    qsizetype start = lineAfter(heading.position);
    // A heading underlined with = or - keeps its underline.
    if (!body.sliced(heading.position).trimmed().startsWith(u'#'))
        start = lineAfter(start);
    qsizetype end = body.size();
    for (qsizetype i = index + 1; i < headings.size(); ++i) {
        if (headings.at(i).level <= heading.level) {
            end = headings.at(i).position;
            break;
        }
    }
    // Blank lines at its end stay, to keep the space before what comes next.
    while (end > start && body.at(end - 1).isSpace()) {
        const qsizetype line = body.lastIndexOf(u'\n', end - 2);
        if (!body.sliced(line + 1, end - line - 1).trimmed().isEmpty())
            break;
        end = line + 1;
    }
    if (body.sliced(start, std::max<qsizetype>(end - start, 0)).trimmed().isEmpty())
        end = start;
    return {start, std::max(start, end)};
}

namespace {

const QRegularExpression &listItemPattern()
{
    static const QRegularExpression item(
        uR"(^([ \t]*)(?:[-*+]|\d+[.)])[ \t]+(?:\[[ xX-]\][ \t]+)?(.*)$)"_s);
    return item;
}

/// `line` without the `>` marks of the quotes it is in.
QStringView unquoted(QStringView line)
{
    qsizetype at = 0;
    while (at < line.size() && (line.at(at) == u' ' || line.at(at) == u'\t'))
        ++at;
    if (at == line.size() || line.at(at) != u'>')
        return line;
    while (at < line.size() && (line.at(at) == u'>' || line.at(at) == u' ' || line.at(at) == u'\t'))
        ++at;
    return line.sliced(at);
}

} // namespace

QList<qsizetype> listItemStarts(QStringView body)
{
    QList<qsizetype> starts;
    bool fenced = false;
    for (qsizetype at = 0; at < body.size();) {
        qsizetype end = body.indexOf(u'\n', at);
        end = end < 0 ? body.size() : end + 1;
        const QStringView line = body.sliced(at, end - at).trimmed();
        if (line.startsWith(u"```") || line.startsWith(u"~~~"))
            fenced = !fenced;
        else if (!fenced &&
                 listItemPattern().matchView(unquoted(body.sliced(at, end - at))).hasMatch())
            starts.append(at);
        at = end;
    }
    return starts;
}

QList<ListFold> listFolds(QStringView body, const QStringList &taken)
{
    const QRegularExpression &item = listItemPattern();
    struct Line
    {
        qsizetype start;
        qsizetype end; // after its line break
        QStringView text;
    };
    QList<Line> lines;
    for (qsizetype at = 0; at < body.size();) {
        qsizetype end = body.indexOf(u'\n', at);
        end = end < 0 ? body.size() : end + 1;
        QStringView text = body.sliced(at, end - at);
        if (text.endsWith(u'\n'))
            text.chop(1);
        lines.append({at, end, text});
        at = end;
    }
    // A tab counts as four spaces, as Markdown reads indents.
    const auto indent = [](QStringView text) {
        int width = 0;
        for (const QChar c : text) {
            if (c == u' ')
                ++width;
            else if (c == u'\t')
                width += 4;
            else
                break;
        }
        return width;
    };
    QList<ListFold> folds;
    QHash<QString, int> seen;
    bool fenced = false;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QStringView text = lines.at(i).text;
        if (text.trimmed().startsWith(u"```") || text.trimmed().startsWith(u"~~~")) {
            fenced = !fenced;
            continue;
        }
        const QRegularExpressionMatch match =
            fenced ? QRegularExpressionMatch() : item.matchView(text);
        if (!match.hasMatch())
            continue;
        const int depth = indent(text);
        qsizetype last = -1;
        for (qsizetype j = i + 1; j < lines.size(); ++j) {
            const QStringView under = lines.at(j).text;
            if (under.trimmed().isEmpty())
                continue;
            if (indent(under) <= depth)
                break;
            last = j;
        }
        if (last < 0)
            continue;
        const QString name = u"- "_s + match.captured(2).trimmed();
        QString key;
        do {
            const int count = ++seen[name];
            key = count == 1 ? name : u"%1 (%2)"_s.arg(name).arg(count);
        } while (taken.contains(key));
        folds.append({key, lines.at(i).start, lines.at(i).end, lines.at(last).end});
    }
    return folds;
}

QList<std::pair<qsizetype, qsizetype>> inlineMath(QStringView line)
{
    static const QRegularExpression math(
        uR"((?<![\\$])\$(?![\s$])((?:\\.|[^$\\])+?)(?<![\s\\])\$(?![\d$]))"_s);
    QList<std::pair<qsizetype, qsizetype>> spans;
    if (!line.contains(u'$'))
        return spans;
    const QString prose = withoutCodeSpans(line.toString());
    for (const QRegularExpressionMatch &m : math.globalMatch(prose))
        spans.append({m.capturedStart(), m.capturedEnd()});
    return spans;
}

bool isMathFence(QStringView line, QString *math)
{
    const QStringView trimmed = line.trimmed();
    if (trimmed == u"$$")
        return true;
    if (trimmed.size() > 4 && trimmed.startsWith(u"$$") && trimmed.endsWith(u"$$")) {
        if (math)
            *math = trimmed.sliced(2, trimmed.size() - 4).trimmed().toString();
        return true;
    }
    return false;
}

bool isTocMarker(QStringView line)
{
    return line.trimmed() == u"${toc}";
}

namespace {

/// CriticMarkup read as Markdown: additions and highlights as their text, deletions struck
/// through, a substitution as both, and a comment in italics in brackets. Code is left alone.
QString criticForReading(QStringView body)
{
    static const QRegularExpression critic(
        uR"(\{\+\+(.+?)\+\+\}|\{--(.+?)--\}|\{~~(.*?)~>(.*?)~~\}|\{==(.+?)==\}|\{>>(.*?)<<\})"_s);
    if (!body.contains(u"{"_s))
        return body.toString();
    QString out;
    qsizetype copied = 0;
    forEachProseLine(body, 1, [&](int, qsizetype start, const QString &line) {
        const QString prose = withoutCodeSpans(line);
        qsizetype at = 0;
        bool changed = false;
        QString rewritten;
        for (const QRegularExpressionMatch &m : critic.globalMatch(prose)) {
            rewritten += QStringView(line).sliced(at, m.capturedStart() - at);
            const auto part = [&](int n) {
                return line.mid(m.capturedStart(n), m.capturedLength(n));
            };
            if (m.capturedLength(1) > 0)
                rewritten += part(1);
            else if (m.capturedLength(2) > 0)
                rewritten += u"~~"_s + part(2) + u"~~"_s;
            else if (m.capturedStart(3) >= 0)
                rewritten +=
                    (m.capturedLength(3) > 0 ? u"~~"_s + part(3) + u"~~ "_s : QString()) + part(4);
            else if (m.capturedLength(5) > 0)
                rewritten += part(5);
            else if (const QString comment = part(6).trimmed(); !comment.isEmpty())
                rewritten += u" *(%1)*"_s.arg(comment);
            at = m.capturedEnd();
            changed = true;
        }
        if (!changed)
            return;
        out += body.sliced(copied, start - copied);
        out += rewritten + line.mid(at);
        copied = start + line.size();
    });
    out += body.sliced(copied);
    return out;
}

/// Math as the pictures `mathUrl` gives for it: display math on a paragraph of its own, and
/// math within a line in its place. What it gives none for stays as written.
QString mathForReading(QStringView body,
                       const std::function<QString(const QString &, bool)> &mathUrl)
{
    static const QRegularExpression fence(uR"(^\s{0,3}(```+|~~~+))"_s);
    // The TeX is the picture's words, which Qt needs to place it at all, and a screen reader
    // reads. Only plain ones: Qt draws the picture again for each piece its Markdown splits the
    // words into, as it does at a backslash or an emphasis mark.
    const auto picture = [&](const QString &tex, bool display) {
        const QString url = mathUrl(tex, display);
        QString words;
        for (const QChar c : tex)
            words += c.isLetterOrNumber() || u" +-=^().,;:'/|$%"_s.contains(c) ? c : u' ';
        return url.isEmpty() ? QString() : u"![%1](<%2>)"_s.arg(words.simplified(), url);
    };
    const QStringList lines = body.toString().split(u'\n');
    QStringList out;
    QString openFence;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        if (const QRegularExpressionMatch m = fence.match(line);
            m.hasMatch() || !openFence.isEmpty()) {
            if (openFence.isEmpty())
                openFence = m.captured(1);
            else if (m.hasMatch() && m.captured(1).startsWith(openFence))
                openFence.clear();
            out << line;
            continue;
        }
        QString single;
        if (isMathFence(line, &single)) {
            qsizetype last = i;
            QString tex = single;
            if (single.isEmpty()) {
                last = i + 1;
                while (last < lines.size() && !isMathFence(lines.at(last)))
                    ++last;
                if (last == lines.size()) {
                    out << line;
                    continue;
                }
                tex = lines.mid(i + 1, last - i - 1).join(u'\n');
            }
            if (const QString drawn = picture(tex, true); !drawn.isEmpty()) {
                out << QString() << drawn << QString();
                i = last;
                continue;
            }
            out << line;
            continue;
        }
        QString rewritten;
        qsizetype at = 0;
        for (const auto &[start, end] : inlineMath(line)) {
            const QString drawn = picture(line.mid(start + 1, end - start - 2), false);
            if (drawn.isEmpty())
                continue;
            rewritten += line.mid(at, start - at) + drawn;
            at = end;
        }
        out << (at == 0 ? line : rewritten + line.mid(at));
    }
    return out.join(u'\n');
}

/// A day, "2026-11-02" or "2026-11-02T14:00", as people say it: "Nov 2", with its year when
/// that is not this one, and its time.
QString readableDay(const QString &value)
{
    const QLocale locale;
    const QDate day = QDate::fromString(value.left(10), Qt::ISODate);
    QString shown = locale.toString(
        day, day.year() == QDate::currentDate().year() ? u"MMM d"_s : u"MMM d, yyyy"_s);
    if (const QTime time = QTime::fromString(value.mid(11, 5), u"HH:mm"_s); time.isValid())
        shown += u", "_s + locale.toString(time, QLocale::ShortFormat);
    return shown;
}

} // namespace

QString readingMarkdown(QStringView original,
                        const std::function<QString(const QString &, bool)> &mathUrl)
{
    const QString accepted =
        criticForReading(mathUrl ? mathForReading(original, mathUrl) : original.toString());
    const QStringView body = accepted;
    const auto encode = [](const QString &target) {
        return QString::fromLatin1(QUrl::toPercentEncoding(target.trimmed(), "/#"));
    };
    const auto escape = [](QString label) {
        return label.replace(u'[', u"\\["_s).replace(u']', u"\\]"_s);
    };
    const QList<Heading> headings = headingsOf(body);
    QString contents;
    if (!headings.isEmpty()) {
        const int top = std::ranges::min(headings, {}, &Heading::level).level;
        contents = u"\n"_s;
        for (qsizetype i = 0; i < headings.size(); ++i)
            contents += u"%1- [%2](jot-heading:%3)\n"_s.arg(
                QString(2 * (headings.at(i).level - top), u' '), escape(headings.at(i).text),
                QString::number(i));
    }
    QString out;
    qsizetype copied = 0;
    forEachProseLine(body, 1, [&](int, qsizetype start, const QString &line) {
        if (isTocMarker(line)) {
            out += body.sliced(copied, start - copied);
            out += contents;
            copied = start + line.size();
            return;
        }
        // Each replacement by where it starts in the line, and how long a stretch it replaces.
        struct Change
        {
            qsizetype at;
            qsizetype length;
            QString text;
        };
        QList<Change> changes;
        // Matched with code spans blanked, so what is in them stays as written.
        const QString prose = withoutCodeSpans(line);
        // A reference link's definition is not shown, and a # in its target is no tag.
        if (definitionPattern().match(prose).hasMatch())
            return;
        QString rest = prose;
        // Tags, but not the # in a link's target or label, such as a heading's anchor.
        for (const QRegularExpressionMatch &m : markdownPattern().globalMatch(rest)) {
            const QString target = m.captured(2);
            const QString bare =
                target.startsWith(u'<') ? target.mid(1, target.size() - 2) : target;
            // A sound or a video is a link the reader can play, named for its file when it has
            // no words.
            if (!m.captured(1).isEmpty() &&
                (Vault::isAudioFile(bare) || Vault::isVideoFile(bare))) {
                static const QRegularExpression words(uR"(^!\[((?:[^\[\]]|\[[^\[\]]*\])*)\])"_s);
                QString label = words.match(m.captured()).captured(1);
                if (label.isEmpty())
                    label = escape(QUrl::fromPercentEncoding(bare.section(u'/', -1).toUtf8()));
                const QString scheme = Vault::isVideoFile(bare) ? u"jot-video"_s : u"jot-sound"_s;
                changes.append({m.capturedStart(), m.capturedLength(),
                                u"[%1](%2:%3)"_s.arg(label, scheme, encode(bare))});
            } else if (const std::optional<WebVideo> web =
                           m.captured(1).isEmpty() ? std::nullopt : webVideo(bare)) {
                // A YouTube or Vimeo video is a link the reader shows as a card to play, its
                // words kept for where no card fits, the site's name when it has none.
                static const QRegularExpression words(uR"(^!\[((?:[^\[\]]|\[[^\[\]]*\])*)\])"_s);
                QString label = words.match(m.captured()).captured(1);
                if (label.trimmed().isEmpty())
                    label = web->site;
                changes.append({m.capturedStart(), m.capturedLength(),
                                u"[%1](jot-web-video:%2)"_s.arg(label, encode(bare))});
            } else if (!m.captured(1).isEmpty() &&
                       isUrl(target.startsWith(u'<') ? target.mid(1) : target) &&
                       !target.contains(u"file:"_s)) {
                // An image from the web is a link to it, to open elsewhere.
                changes.append({m.capturedStart(), 1, {}});
            } else if (!m.captured(1).isEmpty() && m.captured().startsWith(u"![]("_s)) {
                // Qt draws an image only once it reads its words, so one without any is named
                // for its file.
                changes.append({m.capturedStart(), 3,
                                u"![%1]"_s.arg(escape(QUrl::fromPercentEncoding(
                                    bare.section(u'#', 0, 0).section(u'/', -1).toUtf8())))});
            }
            rest.replace(m.capturedStart(), m.capturedLength(), QString(m.capturedLength(), u' '));
        }
        // A to-do's markers, said as a reader would: 🔁 weekly, 📅 Nov 2, ✅ Nov 1, 🚩 Urgent,
        // 🚫 Nov 29. A cancelled one, which Markdown has no box for, is its words struck through
        // after a `[-]` the reader draws as its box.
        if (const QRegularExpressionMatch box = checkboxLine().match(prose); box.hasMatch()) {
            const qsizetype from = box.capturedStart(2);
            // Cancelled by its box or in words, read from the line as written, as the scan
            // reads it, code spans and all.
            const bool cancelled =
                box.captured(1) == u"-" || readTaskLine(line.mid(box.capturedStart(2))).cancelled;
            if (cancelled && box.capturedLength(2) > 0) {
                changes.append(
                    {box.capturedStart(1) - 1, from - box.capturedStart(1) + 1, u"\\[-\\] ~~"_s});
                changes.append({box.capturedEnd(2), 0, u"~~"_s});
            }
            for (const TaskMarker &marker : taskMarkers(QStringView(rest).sliced(from))) {
                const qsizetype at = from + marker.start;
                const qsizetype length = marker.end - marker.start;
                QString shown;
                if (marker.kind == TaskMarker::Repeat)
                    shown = u"🔁 "_s + line.mid(at + 1, length - 1);
                else if (marker.kind == TaskMarker::Priority)
                    shown = u"🚩 "_s + priorityName(marker.value.toInt());
                else if (marker.kind == TaskMarker::Cancelled)
                    shown = marker.value.isEmpty() ? u"🚫"_s : u"🚫 "_s + readableDay(marker.value);
                else if (marker.value.isEmpty())
                    shown = u"✅"_s;
                else
                    shown = (marker.kind == TaskMarker::Due ? u"📅 "_s : u"✅ "_s) +
                            readableDay(marker.value);
                changes.append({at, length, shown});
                rest.replace(at, length, QString(length, u' '));
            }
        }
        for (const QRegularExpressionMatch &m : tagPattern().globalMatch(rest)) {
            QString name = m.captured(1);
            while (name.endsWith(u'/'))
                name.chop(1);
            if (name.isEmpty())
                continue;
            changes.append({m.capturedStart(), name.size() + 1,
                            u"[#%1](jot-tag:%2)"_s.arg(escape(name), encode(name))});
        }
        if (changes.isEmpty())
            return;
        std::ranges::sort(changes, {}, &Change::at);
        out += body.sliced(copied, start - copied);
        qsizetype at = 0;
        for (const Change &change : std::as_const(changes)) {
            out += QStringView(line).sliced(at, change.at - at);
            out += change.text;
            at = change.at + change.length;
        }
        out += QStringView(line).sliced(at);
        copied = start + line.size();
    });
    out += body.sliced(copied);
    return out;
}

QString rewriteLinks(QStringView body,
                     const std::function<std::optional<QString>(const QString &raw)> &replace)
{
    struct Edit
    {
        qsizetype start;
        qsizetype length;
        QString text;
    };
    QList<Edit> edits;
    forEachProseLine(body, 1, [&](int, qsizetype lineStart, const QString &line) {
        const QString text = withoutCodeSpans(line);
        auto matches = markdownPattern().globalMatch(text);
        QList<QRegularExpressionMatch> found;
        while (matches.hasNext())
            found.append(matches.next());
        // A reference link's definition holds the target its uses go to.
        if (const QRegularExpressionMatch m = definitionPattern().match(text); m.hasMatch())
            found = {m};
        for (const QRegularExpressionMatch &m : std::as_const(found)) {
            QString target = m.captured(2);
            const bool bracketed = target.startsWith(u'<');
            if (bracketed)
                target = target.mid(1, target.size() - 2);
            if (target.isEmpty() || target.startsWith(u'#') || isUrl(target))
                continue;
            if (std::optional<QString> with = replace(target)) {
                // Spaces need the angle brackets, or %20, to stay one target; a parenthesis
                // would end it, so it takes the brackets.
                if (bracketed || with->contains(u')') || with->contains(u'('))
                    *with = u'<' + *with + u'>';
                else
                    with->replace(u' ', u"%20"_s);
                edits.append({lineStart + m.capturedStart(2), m.capturedLength(2), *with});
            }
        }
    });
    QString result = body.toString();
    std::ranges::sort(edits, std::greater{}, &Edit::start);
    for (const Edit &edit : std::as_const(edits))
        result.replace(edit.start, edit.length, edit.text);
    return result;
}

qsizetype lineStart(QStringView text, int line)
{
    qsizetype start = 0;
    for (int number = 1; number < line; ++number) {
        const qsizetype next = text.indexOf(u'\n', start);
        if (next < 0)
            return text.size();
        start = next + 1;
    }
    return start;
}

namespace {

/// Where the task on `line` is in `note`, if it is one that says `text` (when given): its mark,
/// and its words' start and end. When lines have moved since `line` was read, the one task
/// that says `text` is found instead; nothing when none, or more than one, does.
struct TaskPlace
{
    qsizetype mark = -1;
    qsizetype start = -1;
    qsizetype end = -1;
};

std::optional<TaskPlace> findTask(const QString &note, int line, const QString &text)
{
    const QRegularExpression &task = checkboxLine();
    const auto on = [&](int number) -> std::optional<TaskPlace> {
        const qsizetype start = lineStart(note, number);
        if (start >= note.size() && number > 1)
            return std::nullopt;
        qsizetype end = note.indexOf(u'\n', start);
        if (end < 0)
            end = note.size();
        const QRegularExpressionMatch m =
            task.matchView(QStringView(note).sliced(start, end - start));
        if (!m.hasMatch() || (!text.isEmpty() && m.captured(2) != text.trimmed()))
            return std::nullopt;
        return TaskPlace{start + m.capturedStart(1), start + m.capturedStart(2),
                         start + m.capturedEnd(2)};
    };
    std::optional<TaskPlace> found = on(line);
    if (!found && !text.isEmpty()) {
        const int lines = int(note.count(u'\n')) + 1;
        for (int number = 1; number <= lines; ++number) {
            const std::optional<TaskPlace> here = on(number);
            if (!here)
                continue;
            if (found)
                return std::nullopt;
            found = here;
        }
    }
    return found;
}

} // namespace

std::optional<QString> setTaskText(const QString &note, int line, const QString &text,
                                   const QString &now)
{
    const std::optional<TaskPlace> place = findTask(note, line, text);
    if (!place)
        return std::nullopt;
    QString changed = note;
    return changed.replace(place->start, place->end - place->start, now);
}

std::optional<QString> setTaskPriority(const QString &note, int line, const QString &text,
                                       int priority)
{
    const std::optional<TaskPlace> place = findTask(note, line, text);
    if (!place)
        return std::nullopt;
    QString words =
        withoutMarkers(note.sliced(place->start, place->end - place->start), {TaskMarker::Priority})
            .trimmed();
    if (const QString marker = priorityMarker(priority); !marker.isEmpty())
        words += u' ' + marker;
    QString changed = note;
    return changed.replace(place->start, place->end - place->start, words);
}

std::optional<QString> removeTask(const QString &note, int line, const QString &text)
{
    const std::optional<TaskPlace> place = findTask(note, line, text);
    if (!place)
        return std::nullopt;
    qsizetype start = note.lastIndexOf(u'\n', place->mark) + 1;
    qsizetype end = note.indexOf(u'\n', place->mark);
    // Its line break goes with it; on the last line, the one before it does, \r and all.
    if (end >= 0) {
        ++end;
    } else {
        end = note.size();
        if (start > 0)
            --start;
        if (start > 0 && note.at(start - 1) == u'\r')
            --start;
    }
    QString changed = note;
    return changed.remove(start, end - start);
}

std::optional<QString> setTaskDone(const QString &note, int line, bool done, const QString &text,
                                   const QDate &today)
{
    const std::optional<TaskPlace> place = findTask(note, line, text);
    const qsizetype mark = place ? place->mark : -1;
    if (mark < 0)
        return std::nullopt;
    QString changed = note;
    if (!done) {
        changed[mark] = u' ';
        // Open again, it was not done, or cancelled, on the day its marker says.
        qsizetype end = changed.indexOf(u'\n', mark);
        if (end < 0)
            end = changed.size();
        const QString line = changed.sliced(mark, end - mark);
        return changed.replace(mark, end - mark,
                               withoutMarkers(line, {TaskMarker::Done, TaskMarker::Cancelled}));
    }
    const TickEdit edit = tickedLineAt(note, mark, today);
    return changed.replace(edit.start, edit.end - edit.start, edit.text);
}

QString withoutTags(const QString &words)
{
    // Found as the scan finds them: not in code spans or links, whose text stays.
    QString masked = withoutCodeSpans(words);
    for (const QRegularExpressionMatch &m : markdownPattern().globalMatch(masked))
        masked.replace(m.capturedStart(), m.capturedLength(), QString(m.capturedLength(), u' '));
    QString out = words;
    QList<QRegularExpressionMatch> tags;
    for (const QRegularExpressionMatch &m : tagPattern().globalMatch(masked)) {
        // As the scan, a name of only slashes, as `#/`, is no tag and stays in the words.
        if (m.captured(1).count(u'/') == m.capturedLength(1))
            continue;
        tags.prepend(m);
    }
    for (const QRegularExpressionMatch &m : std::as_const(tags))
        out.remove(m.capturedStart(), m.capturedLength());
    static const QRegularExpression spaces(uR"(\s{2,})"_s);
    return out.replace(spaces, u" "_s).trimmed();
}

std::optional<TickEdit> cycledLineAt(QStringView note, qsizetype position, const QDate &today)
{
    position = std::clamp<qsizetype>(position, 0, note.size());
    const qsizetype start = position > 0 ? note.lastIndexOf(u'\n', position - 1) + 1 : 0;
    qsizetype end = note.indexOf(u'\n', position);
    if (end < 0)
        end = note.size();
    const QString line = note.sliced(start, end - start).toString();
    static const QRegularExpression box(uR"(^\s*(?:[-*+]|\d+[.)])\s+\[([ xX-])\]\s*(.*)$)"_s);
    const QRegularExpressionMatch m = box.match(line);
    if (!m.hasMatch())
        return std::nullopt;
    // Cancelled by its box or in words, as the scan reads it, it opens again.
    const QChar mark = m.captured(1).front();
    const bool cancelled = mark == u'-' || readTaskLine(m.captured(2)).cancelled;
    if (mark == u' ' && !cancelled)
        return TickEdit{start, end, completedTaskLine(line, today)};
    const std::optional<QString> next =
        cancelled ? openedTaskLine(line) : cancelledTaskLine(line, today);
    if (!next)
        return std::nullopt;
    return TickEdit{start, end, *next};
}

std::optional<QString> setTaskCycled(const QString &note, int line, const QString &text,
                                     const QDate &today)
{
    const std::optional<TaskPlace> place = findTask(note, line, text);
    if (!place)
        return std::nullopt;
    const std::optional<TickEdit> edit = cycledLineAt(note, place->mark, today);
    if (!edit)
        return std::nullopt;
    return QString(note).replace(edit->start, edit->end - edit->start, edit->text);
}

std::optional<TickEdit> openedLineAt(QStringView note, qsizetype position)
{
    position = std::clamp<qsizetype>(position, 0, note.size());
    const qsizetype start = position > 0 ? note.lastIndexOf(u'\n', position - 1) + 1 : 0;
    qsizetype end = note.indexOf(u'\n', position);
    if (end < 0)
        end = note.size();
    const std::optional<QString> line = openedTaskLine(note.sliced(start, end - start).toString());
    if (!line)
        return std::nullopt;
    return TickEdit{start, end, *line};
}

std::optional<TickEdit> cancelledLineAt(QStringView note, qsizetype position, const QDate &today)
{
    position = std::clamp<qsizetype>(position, 0, note.size());
    const qsizetype start = position > 0 ? note.lastIndexOf(u'\n', position - 1) + 1 : 0;
    qsizetype end = note.indexOf(u'\n', position);
    if (end < 0)
        end = note.size();
    const std::optional<QString> line =
        cancelledTaskLine(note.sliced(start, end - start).toString(), today);
    if (!line)
        return std::nullopt;
    return TickEdit{start, end, *line};
}

std::optional<QString> setTaskCancelled(const QString &note, int line, const QString &text,
                                        const QDate &today)
{
    const std::optional<TaskPlace> place = findTask(note, line, text);
    if (!place)
        return std::nullopt;
    const std::optional<TickEdit> edit = cancelledLineAt(note, place->mark, today);
    if (!edit)
        return std::nullopt;
    return QString(note).replace(edit->start, edit->end - edit->start, edit->text);
}

std::optional<TaskWords> taskWordsAt(QStringView note, qsizetype position)
{
    position = std::clamp<qsizetype>(position, 0, note.size());
    const qsizetype start = position > 0 ? note.lastIndexOf(u'\n', position - 1) + 1 : 0;
    qsizetype end = note.indexOf(u'\n', position);
    if (end < 0)
        end = note.size();
    const QRegularExpressionMatch m = checkboxLine().matchView(note.sliced(start, end - start));
    if (!m.hasMatch())
        return std::nullopt;
    return TaskWords{start + m.capturedStart(2), start + m.capturedEnd(2)};
}

TickEdit tickedLineAt(QStringView note, qsizetype position, const QDate &today)
{
    position = std::clamp<qsizetype>(position, 0, note.size());
    const qsizetype start = position > 0 ? note.lastIndexOf(u'\n', position - 1) + 1 : 0;
    qsizetype end = note.indexOf(u'\n', position);
    if (end < 0)
        end = note.size();
    return {start, end, completedTaskLine(note.sliced(start, end - start).toString(), today)};
}

int bodyFirstLine(QStringView note, QStringView body)
{
    const qsizetype offset = body.data() - note.data();
    if (offset <= 0 || offset > note.size())
        return 1;
    return int(note.first(offset).count(u'\n')) + 1;
}

} // namespace jot
