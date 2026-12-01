#pragma once

#include "jot/SearchQuery.h"

#include "jot/TaskLine.h"
#include "jot/Vault.h"

#include <QDate>
#include <QHash>
#include <QSet>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

#include <optional>

namespace jot {

/// What a note's front matter and file name say about it.
struct NoteInfo
{
    QString path;
    QString title;
    QStringList tags;
    QStringList aliases;
    QString created;
    QString type;
    /// When the file last changed, in nanoseconds since 1970.
    qint64 modified = 0;
};

/// A link in a note: to another note, an attachment, or something not there.
struct NoteLink
{
    QString source;
    /// As written: "Mara", "Cast/Mara.md#Voice" or "Mara.assets/sketch.png".
    QString raw;
    /// The vault path it reaches, or empty when it reaches nothing.
    QString target;
    /// "link" for [x](y), "embed" for ![x](y).
    QString kind;
    int line = 0;

    bool operator==(const NoteLink &) const = default;
};

/// A checkbox in a note, as `- [ ] text`.
struct NoteTask
{
    QString path;
    int line = 0;
    bool done = false;
    QString text;
    /// What the text says about the to-do: its words, due date and repeats.
    TaskLine parts;
    /// Cancelled rather than done: listed with the done ones, never as open.
    bool cancelled = false;

    bool operator==(const NoteTask &) const = default;
};

/// A tag, and how many notes have it or a tag nested in it.
struct TagCount
{
    QString tag;
    int notes = 0;

    bool operator==(const TagCount &) const = default;
};

struct SearchHit
{
    QString path;
    QString title;
    /// The matching text, with each match between <mark> and </mark>.
    QString snippet;
    qint64 modified = 0;
    /// The note's type, from its front matter, or empty.
    QString type;
};

/// Whether a task due on `due`, as front matter writes it (a date, or a date and time), is
/// past due on `today`. A due that is not a date never is.
[[nodiscard]] bool isOverdue(const QString &due, const QDate &today);

/// Puts `notes` in `order`, one of Settings::noteSorts(): "updated" most recently changed first,
/// "created" most recently made first by the `created` front matter key (or when it last
/// changed, for a note without one), "title" by title; with "-" before it, the other way round.
void sortNotes(QList<NoteInfo> &notes, const QString &order);

/// What Jot knows about a vault's notes, kept in SQLite for search, links, tags and
/// tasks. It is a cache: deleting it loses nothing, and refresh() rebuilds it from the
/// files. It lives outside the vault, so syncing a vault never syncs its index.
class VaultIndex
{
public:
    /// Raised whenever what the index stores changes shape; an older index is rebuilt.
    static constexpr int kSchema = 13;
    /// How many notes a search gives at most; one that finds more says so.
    static constexpr int kSearchLimit = 10000;

    explicit VaultIndex(Vault vault, QString databasePath = {});
    ~VaultIndex();
    VaultIndex(const VaultIndex &) = delete;
    VaultIndex &operator=(const VaultIndex &) = delete;

    /// $XDG_CACHE_HOME/jot/index/<hash of the vault's path>.sqlite
    [[nodiscard]] static QString defaultPath(const Vault &vault);
    [[nodiscard]] const Vault &vault() const { return m_vault; }

    bool open(QString *error);
    /// Compares every note with what the index holds and reads those that changed.
    /// Gives the paths it read or dropped.
    QStringList refresh();
    /// Reads these notes again, or drops those that are gone, as the watcher reports them.
    void update(const QStringList &paths);

    /// Keeps the notes and notebooks at `paths` out of shownIn(), the counts, search, tags and
    /// to-dos the index gives. notesIn(), note(), resolve() and the links still find them.
    void setHidden(const QStringList &paths) { m_hidden = paths; }
    /// Whether the note or notebook at `path`, or a notebook it is in, is hidden.
    [[nodiscard]] bool isHidden(const QString &path) const;
    [[nodiscard]] std::optional<NoteInfo> note(const QString &path) const;
    [[nodiscard]] int noteCount() const;
    /// The notes in `folder` and the folders inside it; every note for an empty folder.
    [[nodiscard]] QList<NoteInfo> notesIn(const QString &folder) const;
    /// notesIn(), without those hidden, for what lists them to be seen.
    [[nodiscard]] QList<NoteInfo> shownIn(const QString &folder) const;
    /// What a notebook lists: shownIn(), but only the notes `folder` holds itself, not those of
    /// the notebooks in it. The vault root, an empty `folder`, lists every note.
    [[nodiscard]] QList<NoteInfo> listedIn(const QString &folder) const;
    /// How many notes each folder holds itself, not counting those in its own folders, by folder
    /// path.
    [[nodiscard]] QHash<QString, int> noteCounts() const;

    /// Notes matching `query`: words, each matched at the start of a word, plus any of
    /// `tag:name` (with its nested tags), `in:folder` and `type:name`. Best matches first, titles
    /// counting most.
    [[nodiscard]] QList<SearchHit> search(const QString &query, int limit = kSearchLimit) const;
    /// Notes matching `query`, as parseSearch() reads one: its words matched at the start of words
    /// and its filters by tag, notebook, type, when it was made, `due` and any front matter key;
    /// what only a to-do has, its state and priority, no note matches. Best matches first, titles
    /// counting most, or as its `sort:` says.
    [[nodiscard]] QList<SearchHit> search(const SearchQuery &query, int limit = kSearchLimit) const;
    /// The front matter keys the notes use, besides title, tags and aliases, for a search's
    /// `key:value` and its completion.
    [[nodiscard]] QStringList propertyKeys() const;
    /// The values the notes give `key` in their front matter, a list's items each on their own,
    /// by note path.
    [[nodiscard]] QHash<QString, QStringList> propertyValues(const QString &key) const;

    [[nodiscard]] QList<NoteLink> linksFrom(const QString &path) const;
    /// Links that reach `path`, from other notes.
    [[nodiscard]] QList<NoteLink> backlinks(const QString &path) const;
    /// The notes with a link to anything inside `folder`, a note or an attachment.
    [[nodiscard]] QStringList sourcesLinkingInto(const QString &folder) const;
    /// Links that reach nothing, so a note could be made for them.
    [[nodiscard]] QList<NoteLink> unresolved() const;
    /// The files in notes' `.assets` folders that no note links to or embeds, by vault path,
    /// sorted. Ignored and hidden folders are left out.
    [[nodiscard]] QStringList unlinkedAttachments() const;
    /// Where a link written in `from` leads, the way Obsidian reads it: a path from the
    /// note's folder or the vault's root, then the shortest unique name, then an alias.
    [[nodiscard]] QString resolve(const QString &raw, const QString &from) const;
    /// The notes a link written in `from` could mean when its name fits more than one equally
    /// well: none of them in `from`'s folder, and the nearest at the same depth. Empty when the
    /// link is a path that reaches a note, or its name fits one note or none.
    [[nodiscard]] QStringList ambiguousTargets(const QString &raw, const QString &from) const;

    /// Every tag in use, nested ones as written, sorted.
    [[nodiscard]] QStringList tags() const;
    /// Every tag in use with its count, and each tag that others are nested in although no note
    /// has it itself. Parents come before the tags nested in them, otherwise alphabetically.
    [[nodiscard]] QList<TagCount> tagCounts() const;
    /// Notes with `tag` or a tag nested in it.
    [[nodiscard]] QStringList tagged(const QString &tag) const;
    /// Unticked checkboxes across the vault, note by note.
    [[nodiscard]] QList<NoteTask> openTasks() const;
    /// The unticked checkboxes of the note at `path`, none when it is hidden.
    [[nodiscard]] QList<NoteTask> openTasksIn(const QString &path) const;
    /// Ticked and cancelled checkboxes across the vault, note by note.
    [[nodiscard]] QList<NoteTask> doneTasks() const;

private:
    QStringList m_hidden;
    bool createSchema(QString *error);
    void read(const QString &path);
    void drop(const QString &path);
    /// Links are resolved against the whole vault, so any note added, renamed or
    /// removed can change where others lead.
    void resolveLinks();
    [[nodiscard]] NoteInfo infoFrom(const QSqlQuery &query) const;

    Vault m_vault;
    QString m_path;
    QString m_connection;
    /// Every note's path, and the notes sharing a name, read once after each change for
    /// ambiguousTargets(), which the editor asks for every link it draws.
    struct Names
    {
        QSet<QString> notes;
        QHash<QString, QStringList> shared;
    };
    mutable std::optional<Names> m_names;
};

} // namespace jot
