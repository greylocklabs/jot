#include "jot/TaskLine.h"

#include "jot/QuickAdd.h"

#include <QHash>
#include <QObject>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

QList<TaskMarker> taskMarkers(QStringView text)
{
    static const QRegularExpression word(uR"((?:^|(?<=\s))@([A-Za-z]+[1-4]?)(?=\s|$))"_s);
    static const QRegularExpression day(
        uR"(^\s+(\d{4}-\d{2}-\d{2})(?:[ T](\d{1,2}:\d{2}))?(?=\s|$))"_s);
    static const QHash<QString, QString> every = {{u"daily"_s, u"every day"_s},
                                                  {u"weekly"_s, u"every week"_s},
                                                  {u"monthly"_s, u"every month"_s},
                                                  {u"yearly"_s, u"every year"_s},
                                                  {u"weekdays"_s, u"every weekday"_s}};
    QList<TaskMarker> found;
    for (const QRegularExpressionMatch &m : word.globalMatchView(text)) {
        const QString name = m.captured(1).toLower();
        const qsizetype start = m.capturedStart();
        if (const int priority = priorityOf(name); priority > 0) {
            found.append({TaskMarker::Priority, start, m.capturedEnd(), QString::number(priority)});
        } else if (const auto shortcut = every.constFind(name); shortcut != every.cend()) {
            found.append({TaskMarker::Repeat, start, m.capturedEnd(), *shortcut});
        } else if (name == u"every") {
            // The rule's words, up to the first that no rule is made of, so words after it stay
            // the to-do's own.
            static const QRegularExpression ruleWord(
                uR"(^(?:\d+|other|on|(?:day|week|month|year|weekday|monday|tuesday|wednesday|thursday|friday|saturday|sunday)s?)$)"_s,
                QRegularExpression::CaseInsensitiveOption);
            QStringList rule;
            QList<qsizetype> ends;
            qsizetype at = m.capturedEnd();
            while (true) {
                while (at < text.size() && text.at(at).isSpace())
                    ++at;
                const qsizetype from = at;
                while (at < text.size() && !text.at(at).isSpace())
                    ++at;
                const QString word = text.sliced(from, at - from).toString();
                if (word.isEmpty() || !ruleWord.match(word).hasMatch())
                    break;
                rule.append(word);
                ends.append(at);
            }
            // The most of them that make a rule Jot reads; words past it, such as a number that
            // starts the to-do's own words, stay the to-do's.
            static const QDate someDay(2000, 1, 3);
            while (!rule.isEmpty() &&
                   !nextOccurrence(u"every "_s + rule.join(u' '), someDay).isValid()) {
                rule.removeLast();
                ends.removeLast();
            }
            if (!rule.isEmpty())
                found.append(
                    {TaskMarker::Repeat, start, ends.last(), u"every "_s + rule.join(u' ')});
        } else if (name == u"due" || name == u"done" || name == u"cancelled") {
            const QRegularExpressionMatch date = day.matchView(text.sliced(m.capturedEnd()));
            const bool due = name == u"due";
            const TaskMarker::Kind kind = due               ? TaskMarker::Due
                                          : name == u"done" ? TaskMarker::Done
                                                            : TaskMarker::Cancelled;
            if (!date.hasMatch() || !QDate::fromString(date.captured(1), Qt::ISODate).isValid()) {
                // Done or cancelled, with no day said, still is.
                if (!due)
                    found.append({kind, start, m.capturedEnd(), {}});
                continue;
            }
            // A time goes with a due day; a done or cancelled one is the day alone.
            const QString time = due ? date.captured(2) : QString();
            const qsizetype end =
                m.capturedEnd() + (due ? date.capturedEnd() : date.capturedEnd(1));
            found.append({kind, start, end,
                          time.isEmpty()
                              ? date.captured(1)
                              : u"%1T%2"_s.arg(date.captured(1), time.rightJustified(5, u'0'))});
        }
    }
    return found;
}

TaskLine readTaskLine(const QString &text)
{
    TaskLine line;
    for (const TaskMarker &marker : taskMarkers(text)) {
        if (marker.kind == TaskMarker::Priority) {
            if (line.priority == 0)
                line.priority = marker.value.toInt();
            continue;
        }
        if (marker.kind == TaskMarker::Cancelled) {
            line.cancelled = true;
            if (line.cancelledOn.isEmpty())
                line.cancelledOn = marker.value;
            continue;
        }
        QString &value = marker.kind == TaskMarker::Due      ? line.due
                         : marker.kind == TaskMarker::Repeat ? line.repeat
                                                             : line.done;
        if (value.isEmpty())
            value = marker.value;
    }
    line.title = withoutMarkers(text, {TaskMarker::Due, TaskMarker::Repeat, TaskMarker::Done,
                                       TaskMarker::Cancelled, TaskMarker::Priority})
                     .simplified();
    return line;
}

QList<MarkerSuggestion> markerSuggestions(const QString &typed, const QDate &today)
{
    // Next Monday, as "next week" means in quick add.
    const QDate monday = today.addDays(8 - today.dayOfWeek());
    const auto due = [](const QDate &day) { return dueMarker(day.toString(Qt::ISODate)); };
    const QList<MarkerSuggestion> all = {
        {due(today), u"@due today"_s, QObject::tr("Due today")},
        {due(today.addDays(1)), u"@due tomorrow"_s, QObject::tr("Due tomorrow")},
        {due(monday), u"@due next week"_s, QObject::tr("Due next Monday")},
        {u"@due "_s, u"@due …"_s, QObject::tr("Due on a day: 2026-11-02, with 14:00 after it")},
        {u"@daily"_s, u"@daily"_s, QObject::tr("Repeats every day")},
        {u"@weekly"_s, u"@weekly"_s, QObject::tr("Repeats every week")},
        {u"@weekdays"_s, u"@weekdays"_s, QObject::tr("Repeats Monday to Friday")},
        {u"@monthly"_s, u"@monthly"_s, QObject::tr("Repeats every month")},
        {u"@yearly"_s, u"@yearly"_s, QObject::tr("Repeats every year")},
        {u"@every "_s, u"@every …"_s, QObject::tr("Repeats as written: every 2 weeks on monday")},
        {doneMarker(today), u"@done today"_s, QObject::tr("Done today")},
        {doneMarker(today.addDays(-1)), u"@done yesterday"_s, QObject::tr("Done yesterday")},
        {cancelledMarker(today), u"@cancelled today"_s, QObject::tr("Will not be done")},
        {u"@p1"_s, u"@p1"_s, QObject::tr("Urgent priority")},
        {u"@p2"_s, u"@p2"_s, QObject::tr("High priority")},
        {u"@p3"_s, u"@p3"_s, QObject::tr("Medium priority")},
        {u"@p4"_s, u"@p4"_s, QObject::tr("Low priority")},
    };
    QList<MarkerSuggestion> found;
    const QString wanted = typed.toLower();
    for (const MarkerSuggestion &each : all) {
        if (each.shown.mid(1).startsWith(wanted))
            found.append(each);
    }
    return found;
}

QString repeatMarker(const QString &rule)
{
    static const QHash<QString, QString> shortcuts = {{u"every day"_s, u"@daily"_s},
                                                      {u"every week"_s, u"@weekly"_s},
                                                      {u"every month"_s, u"@monthly"_s},
                                                      {u"every year"_s, u"@yearly"_s},
                                                      {u"every weekday"_s, u"@weekdays"_s}};
    const QString tidy = rule.simplified();
    if (const auto shortcut = shortcuts.constFind(tidy.toLower()); shortcut != shortcuts.cend())
        return *shortcut;
    return tidy.startsWith(u"every "_s, Qt::CaseInsensitive) ? u'@' + tidy : u"@every "_s + tidy;
}

QString dueMarker(const QString &due)
{
    return u"@due "_s + QString(due).replace(u'T', u' ');
}

QString doneMarker(const QDate &day)
{
    return u"@done "_s + day.toString(Qt::ISODate);
}

QString cancelledMarker(const QDate &day)
{
    return u"@cancelled "_s + day.toString(Qt::ISODate);
}

QString priorityMarker(int priority)
{
    return priority >= 1 && priority <= 4 ? u"@p"_s + QString::number(priority) : QString();
}

QString priorityName(int priority)
{
    switch (priority) {
    case 1: return QObject::tr("Urgent");
    case 2: return QObject::tr("High");
    case 3: return QObject::tr("Medium");
    case 4: return QObject::tr("Low");
    default: return QObject::tr("None");
    }
}

int priorityOf(const QString &name)
{
    static const QRegularExpression level(uR"(^@?[pP]([1-4])$)"_s);
    const QRegularExpressionMatch m = level.match(name.trimmed());
    return m.hasMatch() ? m.captured(1).toInt() : 0;
}

std::optional<QString> tidiedTaskLine(const QString &line, const QDate &today)
{
    static const QRegularExpression box(uR"(^(\s*(?:[-*+]|\d+[.)])\s+\[)([ xX-])(\].*)$)"_s);
    const QRegularExpressionMatch m = box.match(line);
    if (!m.hasMatch())
        return std::nullopt;
    static const QStringList weekdays = {u"monday"_s, u"tuesday"_s,  u"wednesday"_s, u"thursday"_s,
                                         u"friday"_s, u"saturday"_s, u"sunday"_s};
    // What the words after a marker say: the day they name, as quick add reads it, and the time
    // for a due one; and how many of the words that took. Done is said of a day gone, so
    // yesterday, and a weekday is the last one.
    const auto said = [&](const QStringList &words, bool due) -> std::pair<QString, qsizetype> {
        if (!words.isEmpty()) {
            const QString first = words.first().toLower();
            if (first == u"yesterday")
                return {today.addDays(-1).toString(Qt::ISODate), 1};
            // A weekday in full or short, as wed or thurs.
            const qsizetype weekday =
                first.size() < 3
                    ? -1
                    : std::ranges::find_if(
                          weekdays,
                          [&first](const QString &day) { return day.startsWith(first); }) -
                          weekdays.begin();
            if (!due && weekday >= 0 && weekday < weekdays.size()) {
                const int back = (today.dayOfWeek() - int(weekday) - 1 + 7) % 7;
                return {today.addDays(back == 0 ? -7 : -back).toString(Qt::ISODate), 1};
            }
        }
        // The most words that read as a day, and a time, and nothing else.
        for (qsizetype count = words.size(); count > 0; --count) {
            const QString day =
                dueNamedAlone(words.first(count).join(u' '), QDateTime(today, QTime(12, 0)));
            // A day done is one gone by, never one still to come.
            if (!day.isEmpty() && (due || QDate::fromString(day.left(10), Qt::ISODate) <= today))
                return {due ? day : day.left(10), count};
        }
        return {{}, 0};
    };
    static const QRegularExpression marker(
        uR"((?:^|(?<=\s))@(due|done)(?!\s+\d{4}-\d{2}-\d{2})(?=\s|$))"_s,
        QRegularExpression::CaseInsensitiveOption);
    QString text = line;
    bool doneSaid = false;
    bool changed = false;
    QList<QRegularExpressionMatch> found;
    for (const QRegularExpressionMatch &each : marker.globalMatch(text, m.capturedStart(3)))
        found.append(each);
    for (auto it = found.crbegin(); it != found.crend(); ++it) {
        const bool due = it->captured(1).toLower() == u"due";
        // Up to four words after it, short of the next marker or tag.
        QStringList words;
        QList<qsizetype> ends;
        qsizetype at = it->capturedEnd();
        while (words.size() < 4) {
            while (at < text.size() && text.at(at).isSpace())
                ++at;
            const qsizetype from = at;
            while (at < text.size() && !text.at(at).isSpace())
                ++at;
            if (from == at || text.at(from) == u'@' || text.at(from) == u'#')
                break;
            words.append(text.sliced(from, at - from));
            ends.append(at);
        }
        const auto [day, used] = said(words, due);
        if (!day.isEmpty()) {
            text.replace(it->capturedStart(), ends.at(used - 1) - it->capturedStart(),
                         due ? dueMarker(day) : doneMarker(QDate::fromString(day, Qt::ISODate)));
        } else if (!due) {
            // Done with no day said: done today, any words after it kept.
            text.replace(it->capturedStart(), it->capturedLength(), doneMarker(today));
        } else {
            continue;
        }
        changed = true;
        doneSaid = doneSaid || !due;
    }
    // Said done, it is ticked.
    if (doneSaid && m.captured(2) == u" ") {
        text[m.capturedEnd(1)] = u'x';
        changed = true;
    }
    // Said cancelled with no day, it is cancelled today, and its box says so.
    static const QRegularExpression cancelled(
        uR"((?:^|(?<=\s))@cancelled(?!\s+\d{4}-\d{2}-\d{2})(?=\s|$))"_s,
        QRegularExpression::CaseInsensitiveOption);
    if (const QRegularExpressionMatch said = cancelled.match(text, m.capturedStart(3));
        said.hasMatch()) {
        text.replace(said.capturedStart(), said.capturedLength(), cancelledMarker(today));
        changed = true;
    }
    if (m.captured(2) != u"-" && readTaskLine(text.mid(m.capturedStart(3) + 1)).cancelled) {
        text[m.capturedEnd(1)] = u'-';
        changed = true;
    }
    return changed ? std::optional(text) : std::nullopt;
}

QString withoutMarkers(const QString &text, const QList<TaskMarker::Kind> &kinds)
{
    QString out = text;
    const QList<TaskMarker> found = taskMarkers(text);
    for (auto it = found.crbegin(); it != found.crend(); ++it) {
        if (!kinds.contains(it->kind))
            continue;
        // With the space before it, or after it when it starts the text.
        qsizetype start = it->start;
        qsizetype end = it->end;
        while (start > 0 && out.at(start - 1).isSpace())
            --start;
        if (start == 0 || out.first(start).trimmed().isEmpty()) {
            start = it->start;
            while (end < out.size() && out.at(end).isSpace())
                ++end;
        }
        out.remove(start, end - start);
    }
    return out;
}

QDate nextOccurrence(const QString &rule, const QDate &from)
{
    static const QRegularExpression every(
        uR"(^every\s+(?:(other|\d+)\s+)?(day|week|month|year|weekday|monday|tuesday|wednesday|thursday|friday|saturday|sunday)s?(?:\s+on\s+(monday|tuesday|wednesday|thursday|friday|saturday|sunday))?$)"_s,
        QRegularExpression::CaseInsensitiveOption);
    static const QStringList weekdays = {u"monday"_s, u"tuesday"_s,  u"wednesday"_s, u"thursday"_s,
                                         u"friday"_s, u"saturday"_s, u"sunday"_s};
    const QRegularExpressionMatch m = every.match(rule.simplified());
    if (!m.hasMatch() || !from.isValid())
        return {};
    const QString count = m.captured(1).toLower();
    // A count beyond any sensible repeat is a rule Jot does not read, rather than days too far
    // off to count.
    bool ok = true;
    const qint64 n = count.isEmpty() ? 1 : count == u"other" ? 2 : count.toLongLong(&ok);
    if (!ok || n < 1 || n > 1000)
        return {};
    const QString step = m.captured(2).toLower();
    const QString on = m.captured(3).toLower();
    // The next `day` of the week after `after`.
    const auto nextOn = [](const QDate &after, int day) {
        return after.addDays((day - after.dayOfWeek() + 6) % 7 + 1);
    };
    if (!on.isEmpty()) {
        // Every N weeks on a day: that day, N weeks on.
        if (step != u"week")
            return {};
        return nextOn(from.addDays(7 * (n - 1)), int(weekdays.indexOf(on)) + 1);
    }
    if (step == u"day")
        return from.addDays(n);
    if (step == u"week")
        return from.addDays(7 * n);
    if (step == u"month")
        return from.addMonths(int(n));
    if (step == u"year")
        return from.addYears(int(n));
    if (step == u"weekday") {
        QDate next = from.addDays(1);
        while (next.dayOfWeek() > 5)
            next = next.addDays(1);
        return next;
    }
    return nextOn(from, int(weekdays.indexOf(step)) + 1);
}

QString readableWords(const QString &words)
{
    static const QRegularExpression link(uR"(!?\[([^\]]*)\]\([^)]*\))"_s);
    static const QRegularExpression autolink(uR"(<((?:https?|mailto):[^>\s]+)>)"_s);
    static const QRegularExpression code(uR"((?<!\\)`([^`]+)`)"_s);
    // `**` may sit inside a word, as Markdown reads it; `__` only around one.
    static const QRegularExpression strongStars(uR"(\*\*(?=\S)(.+?)(?<=\S)\*\*)"_s);
    static const QRegularExpression strongUnders(uR"((?<![\w\\])__(?=\S)(.+?)(?<=\S)__(?!\w))"_s);
    static const QRegularExpression stars(uR"((?<![\w*\\])\*(?=\S)(.+?)(?<=\S)\*(?![\w*]))"_s);
    static const QRegularExpression unders(uR"((?<![\w\\])_(?=\S)(.+?)(?<=\S)_(?!\w))"_s);
    static const QRegularExpression struck(uR"(~~(?=\S)(.+?)(?<=\S)~~)"_s);
    static const QRegularExpression marked(uR"(==(?=\S)(.+?)(?<=\S)==)"_s);
    static const QRegularExpression escaped(uR"(\\([\\`*_{}\[\]()#+\-.!~=|<>]))"_s);
    // What is inside backticks is literal, so it waits out the other passes as a placeholder,
    // one private-use character each.
    QStringList spans;
    QString read;
    qsizetype from = 0;
    for (auto it = code.globalMatch(words); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        read += words.mid(from, m.capturedStart() - from);
        read += QChar(char16_t(0xE000 + spans.size()));
        spans.append(m.captured(1));
        from = m.capturedEnd();
    }
    read += words.mid(from);
    read.replace(link, u"\\1"_s);
    read.replace(autolink, u"\\1"_s);
    read.replace(strongStars, u"\\1"_s);
    read.replace(strongUnders, u"\\1"_s);
    for (const QRegularExpression *mark : {&stars, &unders, &struck, &marked})
        read.replace(*mark, u"\\1"_s);
    read.replace(escaped, u"\\1"_s);
    for (qsizetype i = spans.size() - 1; i >= 0; --i)
        read.replace(QChar(char16_t(0xE000 + i)), spans.at(i));
    return read;
}

std::optional<QString> openedTaskLine(const QString &line)
{
    static const QRegularExpression box(
        uR"(^(\s*(?:[-*+]|\d+[.)])\s+\[)[ xX-](\]\s*)(.*?)(\r?)$)"_s);
    const QRegularExpressionMatch m = box.match(line);
    if (!m.hasMatch())
        return std::nullopt;
    // Only what a marker leaves behind goes; the spaces written stay.
    QString words = withoutMarkers(m.captured(3), {TaskMarker::Done, TaskMarker::Cancelled});
    if (words != m.captured(3)) {
        while (words.endsWith(u' '))
            words.chop(1);
    }
    return m.captured(1) + u' ' + m.captured(2) + words + m.captured(4);
}

std::optional<QString> cancelledTaskLine(const QString &line, const QDate &today)
{
    static const QRegularExpression box(
        uR"(^(\s*(?:[-*+]|\d+[.)])\s+\[)([ xX-])(\]\s*)(.*?)(\r?)$)"_s);
    const QRegularExpressionMatch m = box.match(line);
    if (!m.hasMatch())
        return std::nullopt;
    const QString text = m.captured(4);
    // Cancelled already, it is open again; otherwise cancelled today, in place of any day it
    // was said done or cancelled before.
    if (m.captured(2) == u"-" || readTaskLine(text).cancelled) {
        QString words = withoutMarkers(text, {TaskMarker::Cancelled});
        return m.captured(1) + u' ' + m.captured(3) + words + m.captured(5);
    }
    QString words = withoutMarkers(text, {TaskMarker::Done, TaskMarker::Cancelled});
    while (words.endsWith(u' '))
        words.chop(1);
    return m.captured(1) + u'-' + m.captured(3) + words + u' ' + cancelledMarker(today) +
           m.captured(5);
}

QString completedTaskLine(const QString &line, const QDate &today)
{
    static const QRegularExpression box(
        uR"(^(\s*(?:[-*+]|\d+[.)])\s+\[)[ xX-](\]\s*)(.*?)(\r?)$)"_s);
    const QRegularExpressionMatch m = box.match(line);
    if (!m.hasMatch())
        return line;
    const QString text = m.captured(3);
    const QString ending = m.captured(4);
    // Ticked with the day it was done, in place of any it said before, and no longer cancelled.
    QString words = withoutMarkers(text, {TaskMarker::Done, TaskMarker::Cancelled});
    while (words.endsWith(u' '))
        words.chop(1);
    const QString completed =
        m.captured(1) + u'x' + m.captured(2) + words + u' ' + doneMarker(today);
    const TaskLine parts = readTaskLine(text);
    const QDate was = QDate::fromString(parts.due.left(10), Qt::ISODate);
    QDate next = nextOccurrence(parts.repeat, was);
    // Done late, it comes round again after today rather than on a day already gone.
    while (next.isValid() && next <= today)
        next = nextOccurrence(parts.repeat, next);
    if (!next.isValid())
        return completed + ending;
    // The next one is due on its day, at the same time, and carries no done day of its own.
    QString again = text;
    for (const TaskMarker &marker : taskMarkers(text)) {
        if (marker.kind == TaskMarker::Due) {
            again.replace(marker.start, marker.end - marker.start,
                          dueMarker(next.toString(Qt::ISODate) + marker.value.mid(10)));
            break;
        }
    }
    again = withoutMarkers(again, {TaskMarker::Done});
    return m.captured(1) + u' ' + m.captured(2) + again + ending + u'\n' + completed + ending;
}

} // namespace jot
