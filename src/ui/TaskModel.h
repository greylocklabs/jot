#pragma once

#include "jot/ToDos.h"
#include "jot/VaultIndex.h"

#include <QAbstractListModel>
#include <QQmlEngine>
#include <QTimer>

#include <functional>

namespace jot {

/// The to-dos Tasks shows: one view of them, Today, Upcoming, Anytime, All or Done, with a tag or a
/// priority to narrow it, under headings for the day or the note they are in.
class TaskModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Given by Vault")
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    /// "today", "upcoming", "anytime", "all", "done", "cancelled" or "inbox".
    Q_PROPERTY(QString view READ view WRITE setView NOTIFY filterChanged)
    /// Only to-dos with this #tag or one nested in it, when set.
    Q_PROPERTY(QString tag READ tag WRITE setTag NOTIFY filterChanged)
    /// Only to-dos of this priority, 1 urgent to 4 low, or 0 for those with none; -1 for all.
    Q_PROPERTY(int priority READ priority WRITE setPriority NOTIFY filterChanged)
    /// A search, as parseSearch() reads one: while it is set, the to-dos it finds, open and, when
    /// it asks, done, as it orders them; the view, tag and priority wait until it is cleared.
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY filterChanged)
    /// How many are overdue or due today, whatever the view.
    Q_PROPERTY(int todayCount READ todayCount NOTIFY countChanged)
    /// How many open to-dos wait in the inbox note, for the sidebar's Inbox.
    Q_PROPERTY(int inboxCount READ inboxCount NOTIFY countChanged)

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        /// The to-do's words as they read, without their tags.
        TitleRole,
        /// Its inline tags, without their `#`.
        TagsRole,
        /// The note it is in.
        NoteRole,
        LineRole,
        /// When it is due, as the list says it: a time today, a day otherwise; or empty.
        DueRole,
        /// The due day is past.
        OverdueRole,
        /// It repeats.
        RepeatsRole,
        /// The heading it is listed under: a day, or the note it is in.
        GroupRole,
        /// It is done.
        DoneRole,
        CancelledRole,
        /// 1 urgent to 4 low, or 0 for none.
        PriorityRole,
        /// What the day popup starts from: the checkbox's words as written, markers and all.
        WordingRole,
        /// Its words as written, Markdown and all, without markers, as Copy text copies them.
        WordsRole,
    };

    explicit TaskModel(QObject *parent = nullptr);

    /// How many of `tags`, drawn as chips in `font` with `padding` either side and `spacing`
    /// between, fit in `room` pixels, keeping room for a "+ N more" chip after them when not
    /// all do.
    Q_INVOKABLE static int tagsThatFit(const QStringList &tags, qreal room, const QFont &font,
                                       qreal padding, qreal spacing);
    /// What the chip for `count` tags that do not fit says.
    Q_INVOKABLE static QString moreTags(int count);
    /// How wide a chip saying `text` in `font` is, with `padding` either side.
    Q_INVOKABLE static qreal chipWidth(const QString &text, const QFont &font, qreal padding);

    /// The note the to-do at `row` is in, and its line there; empty and -1 past the end.
    /// Lists the to-dos again when the day has changed since they were listed, so Today and
    /// Tomorrow mean the day it is. Cheap when it has not.
    Q_INVOKABLE void catchUp();
    /// What today is, for tests; the system's date otherwise.
    void setClock(std::function<QDate()> clock) { m_clock = std::move(clock); }

    Q_INVOKABLE QString pathAt(int row) const;
    Q_INVOKABLE int lineAt(int row) const;

    void reload(const VaultIndex *index);
    /// Takes the note at `path`'s to-dos from `index` again, the others as they were, for a
    /// change to one note that needs no gathering of them all.
    void reloadNote(const VaultIndex *index, const QString &path);

    [[nodiscard]] QString view() const { return m_view; }
    void setView(const QString &view);
    [[nodiscard]] QString tag() const { return m_tag; }
    void setTag(const QString &tag);
    /// Lists nothing while it has no tag, as a tag's own page, which shows only with one, needs.
    void setTagOnly(bool only) { m_tagOnly = only; }
    /// Lists nothing while it has no query, as the note list's search needs.
    void setSearchOnly(bool only) { m_searchOnly = only; }
    [[nodiscard]] int priority() const { return m_priority; }
    void setPriority(int priority);
    [[nodiscard]] QString query() const { return m_query; }
    void setQuery(const QString &query);
    /// Orders open to-dos by `sort`, "due", "created", "title" or "priority", the other way
    /// round when `descending`. Only by due day do they come under day headings.
    void setSort(const QString &sort, bool descending);
    [[nodiscard]] int todayCount() const { return m_todayCount; }
    [[nodiscard]] int inboxCount() const { return m_inboxCount; }

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void countChanged();
    void filterChanged();

private:
    /// Gathers the open to-dos again, then lists them.
    void refill();
    /// Lists the open to-dos gathered last, as the view, tag and priority pick them.
    void relist();

    const VaultIndex *m_index = nullptr;
    QString m_view = QStringLiteral("today");
    QString m_tag;
    bool m_tagOnly = false;
    bool m_searchOnly = false;
    int m_priority = -1;
    QString m_query;
    ToDoSort m_sort = ToDoSort::Due;
    bool m_descending = false;
    QDate m_today;
    QList<ToDo> m_rows;
    /// Every open to-do, as gathered last.
    QList<ToDo> m_open;
    int m_todayCount = 0;
    int m_inboxCount = 0;
    /// The inbox note's path, read from the vault's settings as the to-dos are gathered.
    QString m_inbox;
    std::function<QDate()> m_clock = [] { return QDate::currentDate(); };
    /// Checks every minute whether the day has changed. A timer set for midnight would not
    /// do: timers stop while the computer sleeps, so it would fire hours late.
    QTimer m_dayCheck;
};

} // namespace jot
