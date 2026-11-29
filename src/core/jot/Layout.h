#pragma once

#include "jot/Vault.h"

#include <QDate>
#include <QHash>
#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

namespace jot {

/// How the vault's notes and notebooks are shown, as `.jot/layout.yaml` keeps it beside them,
/// so it syncs with the notes: each folder's manual order, each notebook's emoji, icon, color
/// and word target, and the favorite notes. docs/FORMAT.md describes the file.
class Layout
{
public:
    /// Where the vault keeps it.
    static inline const QString kPath = QStringLiteral(".jot/layout.yaml");

    /// What the vault's layout file says, empty when there is none. Nothing, with `error` set,
    /// when the file is there but cannot be read, so it is not written over.
    [[nodiscard]] static std::optional<Layout> read(const Vault &vault, QString *error = nullptr);
    /// Writes it to the vault, leaving out entries for notebooks and notes that are gone. What
    /// Jot does not use, such as other sections or nested values under a notebook, is written
    /// back as it was; comments inside the sections Jot writes are not. A vault without the file
    /// only gets one once there is something to keep.
    bool write(const Vault &vault, QString *error) const;
    /// After a note or notebook moved from `from` to `to`, what the layout says about it, and
    /// about everything inside a notebook, goes with it. Nothing is written when it says nothing,
    /// nor when the file cannot be read.
    static bool follow(const Vault &vault, const QString &from, const QString &to, QString *error);

    /// The emoji shown before the notebook's name, or empty.
    [[nodiscard]] QString emoji(const QString &folder) const;
    /// Gives the notebook an emoji, or takes it away when `emoji` is empty.
    void setEmoji(const QString &folder, const QString &emoji);
    /// Every notebook's emoji, by its path.
    [[nodiscard]] QHash<QString, QString> emojis() const;
    /// How the notebook's notes are sorted, as Settings::isNoteSort() takes them, or empty for
    /// the default sort. Notebooks inside it have their own.
    [[nodiscard]] QString sort(const QString &folder) const;
    /// Gives the notebook a sort of its own, or takes it away when `sort` is empty.
    void setSort(const QString &folder, const QString &sort);
    /// Every notebook's own sort, by its path.
    [[nodiscard]] QHash<QString, QString> sorts() const;

    /// What a notebook, its notebooks inside included, is to come to: a number of words, and
    /// the day to reach it by when there is one.
    struct Target
    {
        int words = 0;
        QDate deadline;
    };
    /// The notebook's word target, none when it has no words.
    [[nodiscard]] Target target(const QString &folder) const;
    /// Sets the notebook's word target, or takes it away, deadline and all, at 0 words.
    void setTarget(const QString &folder, const Target &target);

    /// The sidebar's own entries, Tasks, Favorites and Trash, by the section that keeps each one.
    static inline const QStringList kViews = {QStringLiteral("tasks"), QStringLiteral("favorites"),
                                              QStringLiteral("trash")};
    /// What `view` shows when the file names nothing for it.
    [[nodiscard]] static QString defaultEmoji(const QString &view);
    /// The emoji shown before `view`, its default unless changed; empty when taken away.
    [[nodiscard]] QString viewEmoji(const QString &view) const;
    void setViewEmoji(const QString &view, const QString &emoji);

    /// The favorite notes, by vault path, in the order given.
    [[nodiscard]] QStringList favorites() const { return m_favorites; }
    /// Makes the note at `path` a favorite, at `at` in their order or else at the end, or not.
    void setFavorite(const QString &path, bool favorite, int at = -1);
    /// The notes and notebooks kept out of view, by vault path, in the order hidden.
    [[nodiscard]] QStringList hidden() const { return m_hidden; }
    /// Hides the note or notebook at `path`, or shows it again.
    void setHidden(const QString &path, bool hidden);

    /// The headings folded away in the note at `path`, as headingKeys() names them.
    [[nodiscard]] QStringList folded(const QString &path) const { return m_folded.value(path); }
    /// Folds away the note's headings named `headings`, or none when it is empty.
    void setFolded(const QString &path, const QStringList &headings);

    /// The same move as follow(), on this layout alone.
    void move(const QString &from, const QString &to);
    /// The file's text.
    [[nodiscard]] QString text() const;

private:
    QStringList m_hidden;
    /// Each folder's notes and folders in the order given, by name.
    QMap<QString, QStringList> m_order;
    /// Each folder's appearance: emoji, icon, color, and any other key, by folder path.
    QMap<QString, QMap<QString, QString>> m_folders;
    /// Lines under a folder that are not `key: value`, such as a nested map, kept as written
    /// but indented from the folder's keys.
    QMap<QString, QStringList> m_folderLines;
    /// Comments before the first section, kept at the top.
    QStringList m_header;
    /// Sections Jot does not know, kept as written.
    QStringList m_other;
    QStringList m_favorites;
    /// Each note's folded headings, by vault path.
    QMap<QString, QStringList> m_folded;
    struct View
    {
        /// As the file gives it, even empty; nothing when it says nothing.
        std::optional<QString> emoji;
        /// Other lines under the view's section, kept as written, indented from its keys.
        QStringList lines;
        /// The indent of the section's keys as written.
        qsizetype indent = -1;
        /// The section has a value on its own line, which Jot keeps as `raw` without reading.
        bool verbatim = false;
        QStringList raw;
    };
    QMap<QString, View> m_views;
};

} // namespace jot
