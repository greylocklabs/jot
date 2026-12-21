#include "TaskModel.h"

#include "jot/NoteScan.h"
#include "jot/QuickAdd.h"
#include "jot/SearchQuery.h"

#include "jot/TaskLine.h"

#include <QDateTime>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QLocale>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

TaskModel::TaskModel(QObject *parent) : QAbstractListModel(parent)
{
    m_dayCheck.setInterval(60 * 1000);
    connect(&m_dayCheck, &QTimer::timeout, this, &TaskModel::catchUp);
    m_dayCheck.start();
    // Coming back to the window, as after a night asleep, is when a stale day shows.
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this,
                [this](Qt::ApplicationState state) {
                    if (state == Qt::ApplicationActive)
                        catchUp();
                });
}

void TaskModel::catchUp()
{
    if (m_index && m_clock() != m_today)
        refill();
}

void TaskModel::reload(const VaultIndex *index)
{
    m_index = index;
    refill();
}

void TaskModel::setView(const QString &view)
{
    if (m_view == view || !toDoView(view))
        return;
    m_view = view;
    Q_EMIT filterChanged();
    relist();
}

void TaskModel::setTag(const QString &tag)
{
    if (m_tag == tag)
        return;
    m_tag = tag;
    Q_EMIT filterChanged();
    // A tag's own page gathers nothing until it has a tag.
    if (m_tagOnly)
        refill();
    else
        relist();
}

void TaskModel::setPriority(int priority)
{
    if (m_priority == priority)
        return;
    m_priority = priority;
    Q_EMIT filterChanged();
    relist();
}

void TaskModel::setQuery(const QString &query)
{
    if (m_query == query)
        return;
    m_query = query;
    Q_EMIT filterChanged();
    relist();
}

void TaskModel::setSort(const QString &sort, bool descending)
{
    const ToDoSort wanted = toDoSort(sort).value_or(ToDoSort::Due);
    if (wanted == m_sort && descending == m_descending)
        return;
    m_sort = wanted;
    m_descending = descending;
    relist();
}

void TaskModel::reloadNote(const VaultIndex *index, const QString &path)
{
    if (index != m_index) {
        reload(index);
        return;
    }
    if (!m_index || (m_tagOnly && m_tag.isEmpty()) || (m_searchOnly && m_query.trimmed().isEmpty()))
        return;
    m_open.removeIf([&path](const ToDo &each) { return each.path == path; });
    // Back where a full gather puts them, ordered by path as SQLite compares it, so equal sort
    // keys keep the same order either way.
    const QByteArray key = path.toUtf8();
    qsizetype at = std::ranges::find_if(
                       m_open, [&key](const ToDo &each) { return each.path.toUtf8() > key; }) -
                   m_open.begin();
    for (const ToDo &each : gatherNoteToDos(*m_index, path))
        m_open.insert(at++, each);
    relist();
}

void TaskModel::refill()
{
    const bool none =
        !m_index || (m_tagOnly && m_tag.isEmpty()) || (m_searchOnly && m_query.trimmed().isEmpty());
    // The open ones gathered once, for the view and for today's count.
    m_open = none ? QList<ToDo>() : gatherToDos(*m_index, false);
    m_inbox = m_index ? inboxPath(m_index->vault()) : QString();
    relist();
}

void TaskModel::relist()
{
    beginResetModel();
    m_today = m_clock();
    const ToDoView view = toDoView(m_view).value_or(ToDoView::Today);
    const bool none =
        !m_index || (m_tagOnly && m_tag.isEmpty()) || (m_searchOnly && m_query.trimmed().isEmpty());
    const QList<ToDo> &open = m_open;
    const QString &inbox = m_inbox;
    const bool searching = !m_query.trimmed().isEmpty();
    m_rows =
        none ? QList<ToDo>()
        : searching
            ? searchToDos(*m_index, parseSearch(m_query, m_today, m_index->propertyKeys()), m_today)
        : view == ToDoView::Done || view == ToDoView::Cancelled
            ? toDos(*m_index, view, m_today, m_tag,
                    m_priority < 0 ? std::nullopt : std::optional(m_priority))
            : pickToDos(open, view, m_today, m_tag,
                        m_priority < 0 ? std::nullopt : std::optional(m_priority), inbox);
    if (m_view != u"done" && m_view != u"cancelled" && !searching)
        sortToDos(m_rows, m_sort, m_descending);
    m_todayCount = int(pickToDos(open, ToDoView::Today, m_today).size());
    m_inboxCount = int(pickToDos(open, ToDoView::Inbox, m_today, {}, std::nullopt, inbox).size());
    endResetModel();
    Q_EMIT countChanged();
}

int TaskModel::tagsThatFit(const QStringList &tags, qreal room, const QFont &font, qreal padding,
                           qreal spacing)
{
    const QFontMetricsF metrics(font);
    const auto width = [&](const QString &text) {
        return metrics.horizontalAdvance(text) + 2 * padding;
    };
    int fit = 0;
    for (qsizetype i = 0; i < tags.size(); ++i) {
        const qsizetype left = tags.size() - i - 1;
        const qreal reserve = left > 0 ? spacing + width(moreTags(int(left))) : 0;
        const qreal need = width(tags.at(i)) + (i > 0 ? spacing : 0);
        if (need + reserve > room)
            break;
        room -= need;
        ++fit;
    }
    return fit;
}

qreal TaskModel::chipWidth(const QString &text, const QFont &font, qreal padding)
{
    return QFontMetricsF(font).horizontalAdvance(text) + 2 * padding;
}

QString TaskModel::moreTags(int count)
{
    return tr("+ %1 more").arg(count);
}

QString TaskModel::pathAt(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).path : QString();
}

int TaskModel::lineAt(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).line : -1;
}

int TaskModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant TaskModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const ToDo &row = m_rows.at(index.row());
    const QDate due = row.dueDate();
    const QLocale locale;
    // A search lists open and done ones together.
    const bool searching = !m_query.trimmed().isEmpty();
    const bool done = searching ? row.checked : m_view == u"done" || m_view == u"cancelled";
    switch (role) {
    case PathRole: return row.path;
    case TitleRole: {
        // Tags show as chips of their own; one made only of tags keeps them as its words.
        const QString words = withoutTags(row.title);
        return readableWords(words.isEmpty() ? row.title : words);
    }
    case TagsRole: return row.tags;
    case NoteRole: return row.note;
    case LineRole: return row.line;
    case DueRole: {
        if (done || !due.isValid())
            return QString();
        const QTime time = QTime::fromString(row.due.mid(11, 5), u"HH:mm"_s);
        // Under a day's heading the day goes without saying, and only a time is worth adding.
        if (due >= m_today && !searching)
            return time.isValid() ? locale.toString(time, QLocale::ShortFormat) : QString();
        const QString day = locale.toString(due, u"MMM d"_s);
        return time.isValid() ? day + u' ' + locale.toString(time, QLocale::ShortFormat) : day;
    }
    case OverdueRole: return !done && due.isValid() && due < m_today;
    case RepeatsRole: return !row.repeat.isEmpty();
    case DoneRole: return done;
    case CancelledRole: return row.cancelled;
    case PriorityRole: return row.priority;
    case WordingRole: return row.text;
    case WordsRole: return row.title;
    case GroupRole:
        // A search's are one list, in the order it gives.
        if (searching)
            return QString();
        if (done) {
            const QDate on = row.doneAt().date();
            if (!on.isValid())
                return tr("No day written");
            if (on == m_today)
                return tr("Today");
            if (on == m_today.addDays(-1))
                return tr("Yesterday");
            return locale.toString(on, on.year() == m_today.year() ? u"dddd, MMMM d"_s
                                                                   : u"dddd, MMMM d, yyyy"_s);
        }
        // In any other order, one list, with no headings to break it up.
        if (m_sort != ToDoSort::Due)
            return QString();
        if (due.isValid() && due < m_today)
            return tr("Overdue");
        if (due == m_today)
            return tr("Today");
        if (due == m_today.addDays(1))
            return tr("Tomorrow");
        if (due.isValid())
            return locale.toString(due, due.year() == m_today.year() ? u"dddd, MMMM d"_s
                                                                     : u"dddd, MMMM d, yyyy"_s);
        return row.note;
    }
    return {};
}

QHash<int, QByteArray> TaskModel::roleNames() const
{
    return {{PathRole, "path"},           {TitleRole, "title"}, {NoteRole, "note"},
            {LineRole, "line"},           {DueRole, "due"},     {OverdueRole, "overdue"},
            {RepeatsRole, "repeats"},     {GroupRole, "group"}, {DoneRole, "done"},
            {CancelledRole, "cancelled"}, {TagsRole, "tags"},   {PriorityRole, "priority"},
            {WordingRole, "wording"},     {WordsRole, "words"}};
}

} // namespace jot
