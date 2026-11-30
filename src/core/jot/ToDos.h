#pragma once

#include "jot/VaultIndex.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace jot {

/// A to-do: a checkbox in a note.
struct ToDo
{
    QString path;
    /// Its line in the note, counted from 1.
    int line = 0;
    /// Its words, without its markers.
    QString title;
    /// The title of the note it is in.
    QString note;
    /// "2026-10-29", or "2026-10-29T14:00" with a time; empty when it is not due.
    QString due;
    /// How it repeats, as written, such as "every week".
    QString repeat;
    /// 1 urgent, 2 high, 3 medium, 4 low; 0 for none.
    int priority = 0;
    /// Its own #tags.
    QStringList tags;
    /// Its text as written, markers and all, which ticking it looks for.
    QString text;
    /// When it was made: its note's `created:`, or the file's last change when that is not
    /// written.
    QDateTime created;
    /// When it was done, from its @done; empty when it is open or that was not written.
    QString done;
    /// Closed: ticked, whether or not when was written, or cancelled.
    bool checked = false;
    /// Cancelled rather than done; `done` is then the day it was cancelled.
    bool cancelled = false;

    /// The day it is due, invalid when it is not.
    [[nodiscard]] QDate dueDate() const;
    /// When it was done, here; invalid when it is open or that was not written. A day alone is
    /// that day's midnight.
    [[nodiscard]] QDateTime doneAt() const;

    bool operator==(const ToDo &) const = default;
};

/// Which to-dos a list shows, as Todoist's views do.
enum class ToDoView {
    /// Overdue, and due today.
    Today,
    /// Due after today, soonest first.
    Upcoming,
    /// Not due on any day.
    Anytime,
    /// All of them.
    All,
    /// Those done, most recently first.
    Done,
    /// Those cancelled, most recently first.
    Cancelled,
    /// The open ones in the inbox note, where quick add puts them, due or not.
    Inbox,
};

/// What a list of to-dos is ordered by.
enum class ToDoSort {
    /// Soonest first, a day's untimed ones before its timed; those with no day after.
    Due,
    /// Oldest first, then by their place in the note.
    Created,
    /// A to Z, numbers in order.
    Title,
    /// Urgent first; those with none after.
    Priority,
};

/// The order a name gives, "due", "created", "title" or "priority", or nothing for another.
[[nodiscard]] std::optional<ToDoSort> toDoSort(const QString &name);

/// `list` ordered by `sort`, the other way round when `descending`, though those with no day or
/// priority stay last. Ties keep their order.
void sortToDos(QList<ToDo> &list, ToDoSort sort, bool descending);

/// When a reminder about `todo` comes: when it is due, or at `allDay` on its day when it is due
/// on a day without a time. Invalid when it is not due.
[[nodiscard]] QDateTime reminderAt(const ToDo &todo, const QTime &allDay);

/// The view a name gives, "today", "upcoming", "anytime", "all", "done", "cancelled" or "inbox", or
/// nothing for another.
[[nodiscard]] std::optional<ToDoView> toDoView(const QString &name);

/// The to-dos in `view` as of `today`, with `tag` or one nested in it when it is given, and of
/// `priority`, 0 for none, when that is. Open ones
/// that are dated come soonest first, a day's untimed ones before its timed ones; undated ones come
/// by note. Done ones come most recently done first, then those with no day written.
[[nodiscard]] QList<ToDo> toDos(const VaultIndex &index, ToDoView view, const QDate &today,
                                const QString &tag = {},
                                std::optional<int> priority = std::nullopt);
/// Every open to-do in the index, or every done one, in no order, for pickToDos() to filter
/// more than once.
[[nodiscard]] QList<ToDo> gatherToDos(const VaultIndex &index, bool done);
/// The open to-dos of the note at `path`, as gatherToDos() gives them, for a list to take the
/// note's place in what it gathered before.
[[nodiscard]] QList<ToDo> gatherNoteToDos(const VaultIndex &index, const QString &path);
/// Those of `all` that toDos() would give for the rest, `inbox` being the inbox note's path for
/// ToDoView::Inbox.
[[nodiscard]] QList<ToDo> pickToDos(const QList<ToDo> &all, ToDoView view, const QDate &today,
                                    const QString &tag = {},
                                    std::optional<int> priority = std::nullopt,
                                    const QString &inbox = {});

/// The to-dos `query` matches on `today`: open ones, and done ones too when it asks for them with
/// `is:done`. Its words are matched in each to-do's own, as are its tags; its notebook, type and
/// other keys are the note's. Ordered as its `sort:` says, soonest due first otherwise.
[[nodiscard]] QList<ToDo> searchToDos(const VaultIndex &index, const SearchQuery &query,
                                      const QDate &today);
/// Those searchToDos() finds that pickToDos() gives for `view` and the rest, still in the
/// query's order, or most recently finished first for ToDoView::Done and Cancelled.
[[nodiscard]] QList<ToDo> searchToDosIn(const VaultIndex &index, const SearchQuery &query,
                                        ToDoView view, const QDate &today, const QString &tag = {},
                                        std::optional<int> priority = std::nullopt,
                                        const QString &inbox = {});

} // namespace jot
