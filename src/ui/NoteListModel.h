#pragma once

#include "jot/VaultIndex.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QQmlEngine>

namespace jot {

/// The notes in the middle column: a notebook's, a tag's, or what a search found in
/// either, ordered as the user chose. Searching ranks by relevance instead.
class NoteListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Given by Vault")
    /// The notebook shown, by vault path; empty for every note.
    Q_PROPERTY(QString notebook READ notebook WRITE setNotebook NOTIFY scopeChanged)
    /// The tag shown, instead of a notebook; empty for none.
    Q_PROPERTY(QString tag READ tag WRITE setTag NOTIFY scopeChanged)
    /// The favorite notes shown, in their order, instead of a notebook or tag.
    Q_PROPERTY(bool favorites READ favorites WRITE setFavorites NOTIFY scopeChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    /// "updated", "created" or "title".
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY orderChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    /// What the search cannot read, each a map of `start` and `length` in `query`, and the
    /// `message` saying why.
    Q_PROPERTY(QVariantList problems READ problems NOTIFY problemsChanged)
    /// The search found more notes than it lists, VaultIndex::kSearchLimit.
    Q_PROPERTY(bool limited READ limited NOTIFY countChanged)

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        NotebookRole,
        ModifiedRole,
        SnippetRole,
        /// The note's `type:` as written, or empty.
        TypeRole,
    };

    explicit NoteListModel(QObject *parent = nullptr);

    /// Reads the notes again from `index`, or empties the list without one. `favorites` are the
    /// favorite notes, in their order.
    void reload(const VaultIndex *index, const QStringList &favorites = {});
    /// Takes the note at `path` from `index` again after a save, moving its row as the order
    /// says; reloads all when the list is one its change could reshape, as a search's.
    void reloadNote(const VaultIndex *source, const QString &path);

    [[nodiscard]] QString notebook() const { return m_notebook; }
    void setNotebook(const QString &notebook);
    [[nodiscard]] QString tag() const { return m_tag; }
    void setTag(const QString &tag);
    [[nodiscard]] bool favorites() const { return m_showFavorites; }
    void setFavorites(bool shown);
    [[nodiscard]] QString query() const { return m_query; }
    void setQuery(const QString &query);
    [[nodiscard]] QString order() const { return m_order; }
    void setOrder(const QString &order);
    [[nodiscard]] QVariantList problems() const { return m_problems; }
    [[nodiscard]] bool limited() const { return m_limited; }
    /// The query as it searches: within the notebook or tag shown, or empty with none or in
    /// the favorites.
    [[nodiscard]] QString scopedSearch() const;

    /// The row of the note at `path`, or -1.
    Q_INVOKABLE int rowOf(const QString &path) const;
    /// The note at `row`, or empty.
    Q_INVOKABLE QString pathAt(int row) const;

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void scopeChanged();
    void queryChanged();
    void orderChanged();
    void countChanged();
    void problemsChanged();

private:
    struct Row
    {
        QString path;
        QString title;
        qint64 modified = 0;
        QString snippet;
        QString type;
    };
    void refill();

    const VaultIndex *m_index = nullptr;
    QString m_notebook;
    QString m_tag;
    QString m_query;
    QStringList m_favorites;
    bool m_showFavorites = false;
    QString m_order = QStringLiteral("updated");
    QList<Row> m_rows;
    QVariantList m_problems;
    bool m_limited = false;
};

} // namespace jot
