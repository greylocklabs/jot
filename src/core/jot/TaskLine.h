#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QStringView>

#include <optional>

namespace jot {

/// One of a to-do's markers, the plain words after its box that say when it is due, how it
/// repeats and when it was done: `@due 2026-10-29`, with a time after it if it has one
/// (`@due 2026-10-29 14:00`), `@daily`, `@weekly`, `@monthly`, `@yearly`, `@weekdays` or
/// `@every 2 weeks on monday`, `@done 2026-10-28` (or `@done` alone, with no day), its
/// priority, `@p1` (urgent) to `@p4` (low), and `@cancelled 2026-11-29` for one that will not be
/// done. Each starts a word, case aside.
struct TaskMarker
{
    enum Kind { Due, Repeat, Done, Priority, Cancelled };
    Kind kind = Due;
    /// Where it is in the to-do's text, from its @ to the end of its value.
    qsizetype start = 0;
    qsizetype end = 0;
    /// What it says: the day, "2026-10-29" or "2026-10-29T14:00", for Due and Done, and the
    /// rule for Repeat, such as "every week", and "1" to "4" for Priority.
    QString value;

    bool operator==(const TaskMarker &) const = default;
};

/// The markers in a to-do's text, in order. An `@every` rule is the most of the words after it
/// that make a rule nextOccurrence() reads, so words past it stay the to-do's own; `@due` and
/// `@done` need a day after them, and are only words without one.
[[nodiscard]] QList<TaskMarker> taskMarkers(QStringView text);

/// What a to-do says about itself on its own line, read from its markers.
struct TaskLine
{
    /// The to-do's words, without its markers; #tags and links stay.
    QString title;
    /// "2026-10-29", or "2026-10-29T14:00" with a time; empty when it is not due.
    QString due;
    /// How it repeats, as a rule such as "every week"; empty when it does not.
    QString repeat;
    /// The day it was done; empty when it was not, or not said.
    QString done;
    /// 1 urgent, 2 high, 3 medium, 4 low; 0 for none.
    int priority = 0;
    /// Said cancelled with `@cancelled`, and the day it was, if it says.
    bool cancelled = false;
    QString cancelledOn{};

    bool operator==(const TaskLine &) const = default;
};

/// Reads a to-do's text, as it follows `- [ ] ` on its line.
[[nodiscard]] TaskLine readTaskLine(const QString &text);

/// The marker that writes `rule`: `@weekly` for "every week" and the like, else
/// `@every 2 weeks`.
[[nodiscard]] QString repeatMarker(const QString &rule);
/// `@due 2026-10-29`, with ` 14:00` when `due` has a time.
[[nodiscard]] QString dueMarker(const QString &due);
/// `@done 2026-10-28`.
[[nodiscard]] QString doneMarker(const QDate &day);
/// `@cancelled 2026-11-29`.
[[nodiscard]] QString cancelledMarker(const QDate &day);
/// `@p1` for 1, urgent, to `@p4` for 4, low; empty for none.
[[nodiscard]] QString priorityMarker(int priority);
/// What a priority is called: Urgent, High, Medium or Low, or None for 0.
[[nodiscard]] QString priorityName(int priority);
/// The priority a name gives, "p1" to "p4", with or without its @ and case aside; 0 for none.
[[nodiscard]] int priorityOf(const QString &name);
/// A whole checkbox line, `- [ ] …`, with the days said in other words written as dates, as of
/// `today`, read as quick add reads them: `@due tomorrow 3pm` as `@due 2026-11-12 15:00`,
/// `@due nov 14` or `@due 11-14-2026` as `@due 2026-11-14`, `@done yesterday` as
/// `@done 2026-11-10`, and a weekday as the next one due or the last one done. A bare `@done` is
/// done today, and a line said done this way is ticked. Nothing when there is nothing to change.
[[nodiscard]] std::optional<QString> tidiedTaskLine(const QString &line, const QDate &today);
/// `text` without its markers of `kinds`, its spaces tidied where they were.
[[nodiscard]] QString withoutMarkers(const QString &text, const QList<TaskMarker::Kind> &kinds);

/// A marker offered as one is typed: what goes in, how it is shown, and what it does.
struct MarkerSuggestion
{
    QString text;
    QString shown;
    QString detail;

    bool operator==(const MarkerSuggestion &) const = default;
};

/// The markers that start with `typed`, the letters after an @ ("we" for @weekly and @weekdays),
/// as of `today`. A due day is offered as the day itself, `@due 2026-11-02`.
[[nodiscard]] QList<MarkerSuggestion> markerSuggestions(const QString &typed, const QDate &today);

/// The day after `from` that a repeat falls on: "every day", "every 2 weeks", "every month",
/// "every year", "every weekday", "every monday" and the like. Invalid for a rule Jot does not
/// read.
[[nodiscard]] QDate nextOccurrence(const QString &rule, const QDate &from);

/// A whole checkbox line, `- [ ] …`, ticked done on `today`, which it says with `@done`. When it
/// repeats and is due, the next one goes above it, unticked and due on its next day after today.
[[nodiscard]] QString completedTaskLine(const QString &line, const QDate &today);

/// `words`, a to-do's or a line's, as they read: links and pictures by their words, without
/// emphasis, strikethrough, highlight or code marks, and escapes undone.
[[nodiscard]] QString readableWords(const QString &words);

/// A whole checkbox line, `- [x] …`, open again: its box empty, without the day it was done or
/// cancelled. Nothing when the line is no checkbox.
[[nodiscard]] std::optional<QString> openedTaskLine(const QString &line);

/// A whole checkbox line, `- [ ] …`, cancelled on `today`: its box `[-]`, with `@cancelled` and
/// the day in place of any day it was said done. One cancelled already is opened again, its box
/// empty and its `@cancelled` gone. Nothing when the line is no checkbox.
[[nodiscard]] std::optional<QString> cancelledTaskLine(const QString &line, const QDate &today);

} // namespace jot
