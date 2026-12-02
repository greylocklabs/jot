#include "jot/ToDos.h"

#include "jot/QuickAdd.h"

#include "jot/NoteScan.h"
#include "jot/SearchQuery.h"

#include <QDir>
#include <QHash>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

QDate ToDo::dueDate() const
{
    return QDate::fromString(due.left(10), Qt::ISODate);
}

QDateTime reminderAt(const ToDo &todo, const QTime &allDay)
{
    const QDate day = todo.dueDate();
    if (!day.isValid())
        return {};
    // A time as Jot writes it, "T14:00", or as YAML may, " 14:00" or "T14:00:00Z".
    const QString written = todo.due.mid(10).trimmed().remove(u'T');
    if (written.endsWith(u'Z') || written.contains(u'+')) {
        const QDateTime exact = QDateTime::fromString(todo.due, Qt::ISODate);
        if (exact.isValid())
            return exact.toLocalTime();
    }
    const QTime time = QTime::fromString(written.left(5), u"HH:mm"_s);
    return QDateTime(day, time.isValid() ? time : allDay);
}

QDateTime ToDo::doneAt() const
{
    if (done.isEmpty())
        return {};
    // A moment as written in `done:`, "2026-10-29T14:00:00Z", or a day as after @done.
    const QDateTime exact = QDateTime::fromString(done.trimmed(), Qt::ISODate);
    if (exact.isValid() && done.size() > 10)
        return exact.toLocalTime();
    const QDate day = QDate::fromString(done.left(10), Qt::ISODate);
    return day.isValid() ? QDateTime(day, QTime(0, 0)) : QDateTime();
}

std::optional<ToDoSort> toDoSort(const QString &name)
{
    if (name == u"due")
        return ToDoSort::Due;
    if (name == u"created")
        return ToDoSort::Created;
    if (name == u"title")
        return ToDoSort::Title;
    if (name == u"priority")
        return ToDoSort::Priority;
    return std::nullopt;
}

void sortToDos(QList<ToDo> &list, ToDoSort sort, bool descending)
{
    // Whether `a` goes before `b` the way round asked for; those with nothing to sort by, no
    // day or no priority, go last either way.
    const auto before = [sort, descending](const ToDo &a, const ToDo &b) {
        const auto ordered = [descending](const auto &x, const auto &y) {
            return descending ? y < x : x < y;
        };
        switch (sort) {
        case ToDoSort::Due: {
            const QDate aDay = a.dueDate();
            const QDate bDay = b.dueDate();
            if (aDay.isValid() != bDay.isValid())
                return aDay.isValid();
            if (!aDay.isValid())
                return false;
            // By the clock too, whether written "T14:00" or " 14:00"; untimed first in a day.
            const auto aAt = std::pair{aDay, a.due.mid(11, 5)};
            const auto bAt = std::pair{bDay, b.due.mid(11, 5)};
            return aAt != bAt && ordered(aAt, bAt);
        }
        case ToDoSort::Created: return a.created != b.created && ordered(a.created, b.created);
        case ToDoSort::Title: {
            const int compared = naturalCompare(a.title, b.title);
            return compared != 0 && (descending ? compared > 0 : compared < 0);
        }
        case ToDoSort::Priority:
            if ((a.priority == 0) != (b.priority == 0))
                return a.priority != 0;
            return a.priority != b.priority && ordered(a.priority, b.priority);
        }
        return false;
    };
    std::ranges::stable_sort(list, before);
}

std::optional<ToDoView> toDoView(const QString &name)
{
    if (name == u"today")
        return ToDoView::Today;
    if (name == u"upcoming")
        return ToDoView::Upcoming;
    if (name == u"anytime")
        return ToDoView::Anytime;
    if (name == u"all")
        return ToDoView::All;
    if (name == u"done")
        return ToDoView::Done;
    if (name == u"cancelled")
        return ToDoView::Cancelled;
    if (name == u"inbox")
        return ToDoView::Inbox;
    return std::nullopt;
}

namespace {

/// When a note was made: its own word for it, or else when its file last changed.
QDateTime createdOf(const NoteInfo &note)
{
    const QDateTime written = QDateTime::fromString(note.created.trimmed(), Qt::ISODate);
    return written.isValid() ? written : QDateTime::fromMSecsSinceEpoch(note.modified / 1'000'000);
}

ToDo toDoOf(const NoteTask &task, const QString &title, const QDateTime &created)
{
    const bool cancelled = task.cancelled || task.parts.cancelled;
    // A cancelled one is finished too, on the day it was cancelled, and listed on its own.
    return {task.path,
            task.line,
            task.parts.title,
            title,
            task.parts.due,
            task.parts.repeat,
            task.parts.priority,
            scanNote(task.parts.title).tags,
            task.text,
            created,
            cancelled ? task.parts.cancelledOn : task.parts.done,
            task.done || cancelled,
            cancelled};
}

} // namespace

QList<ToDo> gatherNoteToDos(const VaultIndex &index, const QString &path)
{
    QList<ToDo> found;
    const std::optional<NoteInfo> info = index.note(path);
    for (const NoteTask &task : index.openTasksIn(path))
        found.append(
            toDoOf(task, info ? info->title : path, info ? createdOf(*info) : QDateTime()));
    return found;
}

QList<ToDo> gatherToDos(const VaultIndex &index, bool done)
{
    QList<ToDo> all;
    // Every note's title and day at once, as asking for each in turn is slow in a large vault.
    QHash<QString, std::pair<QString, QDateTime>> notes;
    for (const NoteInfo &info : index.notesIn({}))
        notes.insert(info.path, {info.title, createdOf(info)});
    for (const NoteTask &task : done ? index.doneTasks() : index.openTasks()) {
        if (!notes.contains(task.path)) {
            const std::optional<NoteInfo> info = index.note(task.path);
            notes.insert(task.path, info ? std::pair{info->title, createdOf(*info)}
                                         : std::pair{task.path, QDateTime()});
        }
        const auto &[title, created] = notes.value(task.path);
        all.append(toDoOf(task, title, created));
    }
    return all;
}

QList<ToDo> pickToDos(const QList<ToDo> &all, ToDoView view, const QDate &today, const QString &tag,
                      std::optional<int> priority, const QString &inbox)
{
    const bool done = view == ToDoView::Done || view == ToDoView::Cancelled;
    QList<ToDo> shown;
    for (const ToDo &each : all) {
        const QDate due = each.dueDate();
        const bool wanted = view == ToDoView::All || (view == ToDoView::Done && !each.cancelled) ||
                            (view == ToDoView::Cancelled && each.cancelled) ||
                            (view == ToDoView::Today && due.isValid() && due <= today) ||
                            (view == ToDoView::Upcoming && due.isValid() && due > today) ||
                            (view == ToDoView::Anytime && !due.isValid()) ||
                            (view == ToDoView::Inbox && each.path == inbox);
        if (!wanted)
            continue;
        if (!tag.isEmpty() && !hasTag(each.tags, tag))
            continue;
        if (priority && each.priority != *priority)
            continue;
        shown.append(each);
    }
    if (done) {
        std::ranges::stable_sort(shown, [](const ToDo &a, const ToDo &b) {
            const QDateTime aAt = a.doneAt();
            const QDateTime bAt = b.doneAt();
            if (aAt.isValid() != bAt.isValid())
                return aAt.isValid();
            return aAt > bAt;
        });
        return shown;
    }
    sortToDos(shown, ToDoSort::Due, false);
    return shown;
}

QList<ToDo> toDos(const VaultIndex &index, ToDoView view, const QDate &today, const QString &tag,
                  std::optional<int> priority)
{
    const bool finished = view == ToDoView::Done || view == ToDoView::Cancelled;
    return pickToDos(gatherToDos(index, finished), view, today, tag, priority,
                     inboxPath(index.vault()));
}

QList<ToDo> searchToDos(const VaultIndex &index, const SearchQuery &query, const QDate &today)
{
    if (query.isEmpty())
        return {};
    const QList<ToDo> open = gatherToDos(index, false);
    const QList<ToDo> done = query.wantsDone() ? gatherToDos(index, true) : QList<ToDo>();
    QHash<QString, QString> types;
    // Each note's title and aliases, for title:.
    QHash<QString, QStringList> names;
    for (const NoteInfo &note : index.shownIn({})) {
        types.insert(note.path, note.type);
        names.insert(note.path, QStringList{note.title} + note.aliases);
    }
    QHash<QString, QHash<QString, QStringList>> keyed;
    for (const QList<SearchTerm> &group : query.groups) {
        for (const SearchTerm &term : group) {
            if (term.kind == SearchTerm::Kind::Key && !keyed.contains(term.key.toLower()))
                keyed.insert(term.key.toLower(), index.propertyValues(term.key));
        }
    }
    const auto matches = [&](const ToDo &todo, const SearchTerm &term) {
        const bool isDone = todo.checked;
        bool found = false;
        switch (term.kind) {
        case SearchTerm::Kind::Words: found = startsAWord(todo.title, term.value); break;
        case SearchTerm::Kind::Title:
            found = std::ranges::any_of(names.value(todo.path), [&term](const QString &name) {
                return startsAWord(name, term.value);
            });
            break;
        case SearchTerm::Kind::Tag: found = hasTag(todo.tags, term.value); break;
        case SearchTerm::Kind::In:
            found = todo.path.startsWith(QDir::cleanPath(term.value) + u'/', Qt::CaseInsensitive);
            break;
        case SearchTerm::Kind::Type:
            found = types.value(todo.path).compare(term.value, Qt::CaseInsensitive) == 0;
            break;
        case SearchTerm::Kind::Has:
            // What a note links to; a to-do has none of its own.
            break;
        case SearchTerm::Kind::Is:
            found = term.value == u"done" ? isDone
                    : term.value == u"open"
                        ? !isDone
                        : !isDone && todo.dueDate().isValid() && todo.dueDate() < today;
            break;
        case SearchTerm::Kind::Due: found = term.takes(todo.dueDate()); break;
        case SearchTerm::Kind::Created: found = term.takes(todo.created.date()); break;
        case SearchTerm::Kind::Priority:
            found = todo.priority >= term.lowest && todo.priority <= term.highest;
            break;
        case SearchTerm::Kind::Key:
            for (const QString &value : keyed.value(term.key.toLower()).value(todo.path))
                found = found || value.compare(term.value, Qt::CaseInsensitive) == 0;
            break;
        }
        return found != term.negated;
    };
    const auto wanted = [&](const ToDo &todo) {
        // Open ones unless it says otherwise; done ones only when asked for.
        return types.contains(todo.path) &&
               std::ranges::all_of(query.groups, [&](const QList<SearchTerm> &group) {
                   return std::ranges::any_of(
                       group, [&](const SearchTerm &term) { return matches(todo, term); });
               });
    };
    QList<ToDo> found = open + done;
    found.removeIf([&](const ToDo &todo) { return !wanted(todo); });
    sortToDos(found, toDoSort(query.sort).value_or(ToDoSort::Due), false);
    return found;
}

QList<ToDo> searchToDosIn(const VaultIndex &index, const SearchQuery &query, ToDoView view,
                          const QDate &today, const QString &tag, std::optional<int> priority,
                          const QString &inbox)
{
    QList<ToDo> list =
        pickToDos(searchToDos(index, query, today), view, today, tag, priority, inbox);
    if (view != ToDoView::Done && view != ToDoView::Cancelled)
        sortToDos(list, toDoSort(query.sort).value_or(ToDoSort::Due), false);
    return list;
}

} // namespace jot
