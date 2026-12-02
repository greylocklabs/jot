#include "jot/SearchQuery.h"

#include "jot/QuickAdd.h"

#include <QDateTime>
#include <QObject>
#include <QRegularExpression>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// A word of the search as typed: its text without the quotes around it, and where it was.
struct Token
{
    QString text;
    qsizetype start = 0;
    qsizetype length = 0;
    /// It began with a quote, so it is words whatever it says.
    bool quoted = false;
};

QList<Token> tokensOf(const QString &text)
{
    QList<Token> tokens;
    Token token;
    bool inQuotes = false;
    bool started = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == u'"') {
            if (!started) {
                token.start = i;
                token.quoted = true;
                started = true;
            }
            inQuotes = !inQuotes;
            continue;
        }
        if (c.isSpace() && !inQuotes) {
            if (started) {
                token.length = i - token.start;
                tokens.append(std::exchange(token, {}));
                started = false;
            }
            continue;
        }
        if (!started) {
            token.start = i;
            started = true;
        }
        token.text += c;
    }
    if (started) {
        token.length = text.size() - token.start;
        tokens.append(token);
    }
    return tokens;
}

const QStringList kStates = {u"open"_s, u"done"_s, u"overdue"_s};
/// What has: takes besides a file ending: any attachment, or one of a kind.
const QStringList kHas = {u"attachment"_s, u"image"_s, u"audio"_s, u"video"_s, u"pdf"_s};
const QStringList kSorts = {u"due"_s, u"priority"_s, u"created"_s, u"title"_s};

/// The priority `text` names: 1 to 4, as `p1` or `1`, or 0 for `none`.
std::optional<int> priorityOf(const QString &text)
{
    QString level = text.toLower();
    if (level == u"none")
        return 0;
    if (level.startsWith(u'p'))
        level.remove(0, 1);
    bool read = false;
    const int value = level.toInt(&read);
    if (!read || value < 1 || value > 4)
        return std::nullopt;
    return value;
}

} // namespace

bool hasTag(const QStringList &tags, const QString &tag)
{
    return std::ranges::any_of(tags, [&tag](const QString &each) {
        return each.compare(tag, Qt::CaseInsensitive) == 0 ||
               each.startsWith(tag + u'/', Qt::CaseInsensitive);
    });
}

bool startsAWord(const QString &text, const QString &words)
{
    const QRegularExpression found(u"(?<![\\p{L}\\p{N}])"_s + QRegularExpression::escape(words),
                                   QRegularExpression::CaseInsensitiveOption);
    return found.match(text).hasMatch();
}

bool SearchQuery::wantsDone() const
{
    for (const QList<SearchTerm> &group : groups) {
        for (const SearchTerm &term : group) {
            if (term.kind == SearchTerm::Kind::Is && term.value == u"done" && !term.negated)
                return true;
        }
    }
    return false;
}

QStringList searchKeys()
{
    return {u"tag"_s, u"in"_s,  u"title"_s,   u"type"_s, u"is"_s,
            u"has"_s, u"due"_s, u"created"_s, u"p"_s,    u"sort"_s};
}

QStringList searchValues(const QString &key)
{
    if (key == u"is")
        return kStates;
    if (key == u"has")
        return kHas;
    if (key == u"sort")
        return kSorts;
    if (key == u"p")
        return {u"1"_s, u"2"_s, u"3"_s, u"4"_s, u"none"_s};
    if (key == u"due" || key == u"created")
        return {u"today"_s, u"tomorrow"_s, u"..today"_s, u"today.."_s};
    return {};
}

std::optional<QDate> searchDay(const QString &text, const QDate &today, bool last)
{
    const QString day = text.trimmed().toLower();
    static const QRegularExpression offset(u"^([+-])(\\d+)([dwmy])$"_s);
    if (const QRegularExpressionMatch m = offset.match(day); m.hasMatch()) {
        const int n = m.captured(2).toInt() * (m.captured(1) == u"-" ? -1 : 1);
        const QString unit = m.captured(3);
        return unit == u"d"   ? today.addDays(n)
               : unit == u"w" ? today.addDays(7 * n)
               : unit == u"m" ? today.addMonths(n)
                              : today.addYears(n);
    }
    static const QRegularExpression month(u"^(\\d{4})-(\\d{2})$"_s);
    if (const QRegularExpressionMatch m = month.match(day); m.hasMatch()) {
        const QDate first(m.captured(1).toInt(), m.captured(2).toInt(), 1);
        if (!first.isValid())
            return std::nullopt;
        return last ? first.addMonths(1).addDays(-1) : first;
    }
    static const QRegularExpression year(u"^(\\d{4})$"_s);
    if (const QRegularExpressionMatch m = year.match(day); m.hasMatch())
        return last ? QDate(m.captured(1).toInt(), 12, 31) : QDate(m.captured(1).toInt(), 1, 1);
    if (const QDate exact = QDate::fromString(day, Qt::ISODate); exact.isValid())
        return exact;
    // What quick add reads as a day: today, tomorrow, friday, next week.
    const QString named = dueNamedAlone(day, QDateTime(today, QTime(12, 0)));
    if (named.isEmpty())
        return std::nullopt;
    const QDate read = QDate::fromString(named.left(10), Qt::ISODate);
    return read.isValid() ? std::optional(read) : std::nullopt;
}

SearchQuery parseSearch(const QString &text, const QDate &today, const QStringList &frontMatterKeys)
{
    SearchQuery query;
    const QList<Token> tokens = tokensOf(text);
    bool negateNext = false;
    bool joinNext = false;
    const auto problem = [&query](const Token &token, const QString &message) {
        query.problems.append({token.start, token.length, message});
    };
    // A range in either form: `..today`, `2026-01..`, `a..b`, `<today`, `>=2026-01`, or a day or
    // month alone.
    const auto dates = [&today](const QString &value, SearchTerm &term) -> bool {
        QString v = value;
        if (v.startsWith(u"<=") || v.startsWith(u">=")) {
            const auto day = searchDay(v.mid(2), today, v.startsWith(u'<'));
            if (!day)
                return false;
            (v.startsWith(u'<') ? term.to : term.from) = day;
            return true;
        }
        if (v.startsWith(u'<') || v.startsWith(u'>')) {
            const bool before = v.startsWith(u'<');
            const auto day = searchDay(v.mid(1), today, !before);
            if (!day)
                return false;
            if (before)
                term.to = day->addDays(-1);
            else
                term.from = day->addDays(1);
            return true;
        }
        if (const qsizetype dots = v.indexOf(u".."_s); dots >= 0) {
            const QString first = v.left(dots);
            const QString second = v.mid(dots + 2);
            if (first.isEmpty() && second.isEmpty())
                return false;
            if (!first.isEmpty() && !(term.from = searchDay(first, today, false)))
                return false;
            if (!second.isEmpty() && !(term.to = searchDay(second, today, true)))
                return false;
            return true;
        }
        term.from = searchDay(v, today, false);
        term.to = searchDay(v, today, true);
        return term.from && term.to;
    };
    const auto priorities = [](const QString &value, SearchTerm &term) -> bool {
        const qsizetype dots = value.indexOf(u".."_s);
        if (dots >= 0) {
            const QString first = value.left(dots);
            const QString second = value.mid(dots + 2);
            const auto low = first.isEmpty() ? std::optional(1) : priorityOf(first);
            const auto high = second.isEmpty() ? std::optional(4) : priorityOf(second);
            if (!low || !high || *low == 0 || *high == 0)
                return false;
            term.lowest = *low;
            term.highest = *high;
            return term.lowest <= term.highest;
        }
        if (value.startsWith(u'<') || value.startsWith(u'>')) {
            const bool orSame = value.size() > 1 && value.at(1) == u'=';
            const auto level = priorityOf(value.mid(orSame ? 2 : 1));
            if (!level || *level == 0)
                return false;
            // 1 is the most urgent, so less than 3 is 1 and 2.
            if (value.startsWith(u'<')) {
                term.lowest = 1;
                term.highest = orSame ? *level : *level - 1;
            } else {
                term.lowest = orSame ? *level : *level + 1;
                term.highest = 4;
            }
            return term.lowest <= term.highest;
        }
        const auto level = priorityOf(value);
        if (!level)
            return false;
        term.lowest = term.highest = *level;
        return true;
    };

    for (qsizetype i = 0; i < tokens.size(); ++i) {
        const Token &token = tokens.at(i);
        // OR and NOT act between terms; anywhere else they are words, as are lower-case ones.
        if (!token.quoted && token.text == u"OR" && !query.groups.isEmpty() &&
            i + 1 < tokens.size()) {
            joinNext = true;
            continue;
        }
        if (!token.quoted && token.text == u"NOT" && i + 1 < tokens.size()) {
            negateNext = true;
            continue;
        }
        // A quote with nothing in it yet, as while one is typed, is no term.
        if (token.text.isEmpty())
            continue;
        SearchTerm term;
        term.start = token.start;
        term.length = token.length;
        term.negated = std::exchange(negateNext, false);
        QString word = token.text;
        if (!token.quoted && word.size() > 1 && word.startsWith(u'-')) {
            term.negated = !term.negated;
            word.remove(0, 1);
        }
        static const QRegularExpression keyed(u"^([A-Za-z][\\w-]*):(.+)$"_s);
        const QRegularExpressionMatch match =
            token.quoted ? QRegularExpressionMatch() : keyed.match(word);
        if (!token.quoted && word.size() > 1 && word.startsWith(u'#')) {
            term.kind = SearchTerm::Kind::Tag;
            term.value = word.mid(1);
        } else if (match.hasMatch()) {
            const QString key = match.captured(1).toLower();
            const QString value = match.captured(2);
            if (key == u"sort") {
                if (!kSorts.contains(value.toLower()))
                    problem(token, QObject::tr("Sort by due, priority, created or title"));
                else
                    query.sort = value.toLower();
                continue;
            }
            if (key == u"tag") {
                term.kind = SearchTerm::Kind::Tag;
                term.value = value.startsWith(u'#') ? value.mid(1) : value;
            } else if (key == u"in") {
                term.kind = SearchTerm::Kind::In;
                term.value = value;
            } else if (key == u"type") {
                term.kind = SearchTerm::Kind::Type;
                term.value = value;
            } else if (key == u"title") {
                term.kind = SearchTerm::Kind::Title;
                term.value = value;
            } else if (key == u"has") {
                term.kind = SearchTerm::Kind::Has;
                term.value = value.toLower();
                static const QRegularExpression ending(u"^\\.[a-z0-9]+$"_s);
                if (!kHas.contains(term.value) && !ending.match(term.value).hasMatch()) {
                    problem(token, QObject::tr("has: takes attachment, image, audio, video, pdf "
                                               "or a file ending such as .docx"));
                    continue;
                }
            } else if (key == u"is") {
                term.kind = SearchTerm::Kind::Is;
                term.value = value.toLower();
                if (!kStates.contains(term.value)) {
                    problem(token, QObject::tr("is: takes open, done or overdue"));
                    continue;
                }
            } else if (key == u"due" || key == u"created") {
                term.kind = key == u"due" ? SearchTerm::Kind::Due : SearchTerm::Kind::Created;
                term.value = value;
                if (!dates(value, term)) {
                    problem(token, QObject::tr("%1 is not a day or a range of days, such as "
                                               "today, 2026-11 or ..friday")
                                       .arg(value));
                    continue;
                }
            } else if (key == u"p" || key == u"priority") {
                term.kind = SearchTerm::Kind::Priority;
                term.value = value;
                if (!priorities(value, term)) {
                    problem(token,
                            QObject::tr("%1 is not a priority, from p1 to p4, or none").arg(value));
                    continue;
                }
            } else if (frontMatterKeys.contains(key, Qt::CaseInsensitive)) {
                term.kind = SearchTerm::Kind::Key;
                term.key = key;
                term.value = value;
            } else {
                problem(token, QObject::tr("No note has a %1 key; put it in quotes to search "
                                           "for the words")
                                   .arg(key));
                continue;
            }
        } else {
            term.kind = SearchTerm::Kind::Words;
            term.value = word;
        }
        if (std::exchange(joinNext, false))
            query.groups.last().append(term);
        else
            query.groups.append({term});
    }
    return query;
}

SearchWordAt searchWordAt(const QString &text, qsizetype cursor)
{
    cursor = std::clamp<qsizetype>(cursor, 0, text.size());
    SearchWordAt at{{}, {}, cursor, cursor};
    for (const Token &token : tokensOf(text)) {
        if (cursor < token.start || cursor > token.start + token.length)
            continue;
        at.start = token.start;
        at.end = token.start + token.length;
        if (token.quoted)
            return at;
        QString word = token.text;
        if (word.startsWith(u'-'))
            word.remove(0, 1);
        if (word.startsWith(u'#')) {
            at.key = u"tag"_s;
            at.typed = u"#"_s;
            return at;
        }
        static const QRegularExpression keyed(u"^([A-Za-z][\\w-]*):"_s);
        if (const QRegularExpressionMatch m = keyed.match(word); m.hasMatch()) {
            const QString key = m.captured(1).toLower();
            at.typed = m.captured(1) + u':';
            at.key = key == u"priority" ? u"p"_s : searchKeys().contains(key) ? key : u"property"_s;
        }
        return at;
    }
    return at;
}

QList<SearchSuggestion> searchSuggestions(const QString &text, qsizetype cursor,
                                          const SearchVocabulary &words, int limit)
{
    cursor = std::clamp<qsizetype>(cursor, 0, text.size());
    if (text.left(cursor).count(u'"') % 2 == 1)
        return {};
    qsizetype start = cursor;
    while (start > 0 && !text.at(start - 1).isSpace())
        --start;
    QString word = text.mid(start, cursor - start);
    // What a - leaves out is suggested as any other word.
    if (word.startsWith(u'-')) {
        ++start;
        word.remove(0, 1);
    }
    if (word.isEmpty())
        return {};
    QList<SearchSuggestion> found;
    QStringList seen;
    const auto offer = [&](const QString &suggested, const QString &detail) {
        if (found.size() >= limit || seen.contains(suggested, Qt::CaseInsensitive) ||
            suggested.compare(word, Qt::CaseInsensitive) == 0)
            return;
        seen << suggested;
        found.append({suggested, detail, start, word.size()});
    };
    // A value with a space in it goes in quotes, which the search reads as one.
    const auto quoted = [](const QString &value) {
        return value.contains(u' ') ? u'"' + value + u'"' : value;
    };
    if (word.startsWith(u'#')) {
        const QString typed = word.mid(1);
        for (const QString &tag : words.tags) {
            if (tag.startsWith(typed, Qt::CaseInsensitive))
                offer(u'#' + tag, {});
        }
        return found;
    }
    if (const qsizetype colon = word.indexOf(u':'); colon > 0) {
        const QString key = word.left(colon).toLower();
        const QString typed = word.mid(colon + 1);
        const QStringList values = key == u"tag"                ? words.tags
                                   : key == u"in"               ? words.notebooks
                                   : key == u"type"             ? words.types
                                   : key == u"priority"         ? searchValues(u"p"_s)
                                   : searchKeys().contains(key) ? searchValues(key)
                                   : words.keys.contains(key, Qt::CaseInsensitive) && words.values
                                       ? words.values(key)
                                       : QStringList();
        for (const QString &value : values) {
            if (value.startsWith(typed, Qt::CaseInsensitive))
                offer(word.left(colon + 1) + quoted(value), {});
        }
        return found;
    }
    for (const QString &key : searchKeys()) {
        if (key.startsWith(word, Qt::CaseInsensitive))
            offer(key + u':', QObject::tr("filter"));
    }
    for (const QString &key : words.keys) {
        if (key.startsWith(word, Qt::CaseInsensitive))
            offer(key + u':', QObject::tr("front matter"));
    }
    return found;
}

} // namespace jot
