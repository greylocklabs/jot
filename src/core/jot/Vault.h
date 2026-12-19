#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <optional>

namespace jot {

class VaultIgnore;

/// A folder or a note in a vault, by its path from the vault's root with `/` between folders.
struct VaultEntry
{
    QString path;
    bool folder = false;

    bool operator==(const VaultEntry &) const = default;
};

/// A folder of Markdown notes, as docs/FORMAT.md describes it. Folders are notebooks and
/// `.md` files are notes; data files (JSON, CSV, TSV and YAML) are listed beside them. Nothing
/// here is cached: the files are the truth.
class Vault
{
public:
    /// The vault format this build reads and writes.
    static constexpr int kFormat = 1;

    explicit Vault(QString root);

    /// Makes `root` a vault, creating the folder if needed and recording the format in
    /// `.jot/vault.yaml`. An existing vault is left as it is.
    static std::optional<Vault> create(const QString &root, QString *error);

    [[nodiscard]] QString root() const { return m_root; }
    [[nodiscard]] bool exists() const;
    /// The format the vault says it has, 1 when it says nothing.
    [[nodiscard]] int format() const;
    /// The value of `key` in `.jot/vault.yaml`, as text; empty when it is not there.
    [[nodiscard]] QString setting(const QString &key) const;
    /// Sets `key` in `.jot/vault.yaml` to `value`, a QString, QStringList, bool or number, or
    /// removes it when `value` is null, keeping the file's other lines as they are.
    bool setSetting(const QString &key, const QVariant &value, QString *error) const;
    /// False for a vault from a newer Jot, which this one only reads.
    [[nodiscard]] bool writable() const { return format() <= kFormat; }

    /// Every folder, note and data file, parents before children, each folder's contents in
    /// natural order ("Ch 2" before "Ch 10"). Hidden files, `.jot`, each note's `.assets`
    /// folder and what VaultIgnore ignores are left out.
    [[nodiscard]] QList<VaultEntry> entries() const;
    /// The notes and data files alone, in the same order.
    [[nodiscard]] QStringList notes() const;

    /// The extensions of the data files listed beside the notes.
    static const QStringList kDataSuffixes;
    /// Whether `path` names a data file: JSON, CSV, TSV or YAML.
    [[nodiscard]] static bool isDataFile(const QString &path);
    /// Whether `path` names a sound file, which plays where it is embedded.
    [[nodiscard]] static bool isAudioFile(QStringView path);
    /// Whether `path` names a video file, which plays where it is embedded.
    [[nodiscard]] static bool isVideoFile(QStringView path);
    /// What kind of attachment the file at `path` is, for how it shows: "image" for a picture Qt
    /// can draw, "audio", "video", "pdf", or "other".
    [[nodiscard]] static QString attachmentKind(const QString &path);
    /// As attachmentKind(), from the file's name alone, without reading it.
    [[nodiscard]] static QString attachmentKindByName(const QString &path);
    /// Whether `path` names a note or a data file, which the vault lists.
    [[nodiscard]] static bool isListed(const QString &path);
    [[nodiscard]] QString absolute(const QString &path) const;
    /// The vault path of a file inside the vault, or empty for one outside it.
    [[nodiscard]] QString relative(const QString &absolutePath) const;

    /// Creates a note called `title` in `folder`, with `created` in its front matter and
    /// `title` too when the file name cannot hold it. Gives its vault path.
    std::optional<QString> createNote(const QString &folder, const QString &title,
                                      const QDateTime &created, QString *error) const;
    /// Creates a data file of `kind` ("json", "csv", "tsv" or "yaml") called `title` in
    /// `folder`, holding one example record, so it opens as a table, or with "schema" a
    /// `.schema.json` file describing such records. Gives its vault path.
    std::optional<QString> createDataFile(const QString &folder, const QString &title,
                                          const QString &kind, QString *error) const;
    /// What a new data file of `kind` holds: one record with a name and whether it is done, or
    /// for "schema", a schema for that record.
    [[nodiscard]] static QString starterData(const QString &kind);
    /// Moves a note and, unless `keepAttachments`, its `.assets` folder to the vault's own trash,
    /// `.jot/trash/<stamp>/`, keeping its path. `trashedTo`, when given, is where the note went.
    bool trashNote(const QString &path, QString *error, bool keepAttachments = false,
                   QString *trashedTo = nullptr) const;
    /// Moves a notebook, with every note and attachment in it, to the trash as trashNote() does
    /// a note. Not the vault itself, nor a hidden folder such as `.jot`.
    bool trashFolder(const QString &path, QString *error, QString *trashedTo = nullptr) const;
    /// Moves the file or folder at vault path `relative` to `.jot/trash/<stamp>/<relative>`, and
    /// gives where it went.
    std::optional<QString> moveToTrash(const QString &relative, const QString &stamp) const;
    /// Renames or moves a note, its `.assets` folder and its history. History that cannot follow
    /// is logged rather than failing the move. Links to it are the index's job.
    bool moveNote(const QString &from, const QString &to, QString *error) const;

    /// Makes a notebook called `name` in the notebook `parent`, or "name 2" and so on when
    /// that is taken. Gives its vault path.
    std::optional<QString> createFolder(const QString &parent, const QString &name,
                                        QString *error) const;
    /// Removes the `.assets` folders of notes that have been left empty, as when their files
    /// were deleted outside Jot. Gives how many went.
    int removeEmptyAttachmentFolders() const;
    /// The same for the note at `path` alone; whether its folder went.
    bool removeEmptyAttachmentFolder(const QString &path) const;
    /// Renames or moves a notebook with everything in it. Links are the caller's job.
    bool moveFolder(const QString &from, const QString &to, QString *error) const;

    /// Keeps `bytes` as an attachment of the note at `notePath`, in its `.assets` folder,
    /// as `fileName` or, when that is taken, "name 2.ext". Gives the attachment's vault path.
    std::optional<QString> addAttachment(const QString &notePath, const QString &fileName,
                                         const QByteArray &bytes, QString *error) const;
    /// As addAttachment(), copying the file at `source` rather than holding it in memory.
    std::optional<QString> copyAttachment(const QString &notePath, const QString &source,
                                          QString *error) const;
    /// A Markdown link target for `to` written in the note at `from`: relative to the note's
    /// folder, with spaces as %20, and in angle brackets when it holds a parenthesis.
    [[nodiscard]] static QString linkTarget(const QString &from, const QString &to);
    /// `path` with the characters a link's target reads as more than a name, `%`, `#` and `?`,
    /// percent-encoded, so it names the file itself.
    [[nodiscard]] static QString escapeLinkPath(QString path);

    /// A path for a new note called `title` in `folder` that nothing has yet:
    /// "Pancakes.md", then "Pancakes 2.md".
    [[nodiscard]] QString freePath(const QString &folder, const QString &title) const;
    /// A free path in `folder` for a file named `title` with `suffix` (".json"), as freePath()
    /// gives one for a note.
    [[nodiscard]] QString freePath(const QString &folder, const QString &title,
                                   const QString &suffix) const;
    /// A free path in `folder` for the file at `path` to move or be copied to: a note's for a
    /// note, and one with the same extension for a data file.
    [[nodiscard]] QString freePathLike(const QString &path, const QString &folder,
                                       const QString &title) const;

    /// The title a note's file name gives it.
    [[nodiscard]] static QString titleFromPath(const QString &path);
    /// The note a link written in the note at `from` would make, when what it reaches is not
    /// there yet: the `.md` path its `target` names, from the note's folder or, with a leading
    /// `/`, the vault's root. Nothing for a target outside the vault, one that is not a note, or a
    /// name a file cannot hold, so that the link finds the note once made.
    [[nodiscard]] static std::optional<QString> notePathForLink(const QString &target,
                                                                const QString &from);
    /// The notebook a note is in, by vault path; empty for the top of the vault.
    [[nodiscard]] static QString notebookOf(const QString &path);
    /// `title` as a file name without `.md`: characters some sync targets refuse are
    /// replaced, and leading and trailing dots and spaces trimmed.
    [[nodiscard]] static QString fileNameFor(const QString &title);
    /// The folder beside a note that holds its attachments.
    [[nodiscard]] static QString assetsFolderFor(const QString &notePath);
    /// The folder under `.jot/history` that holds the past versions of a note, or of every
    /// note in a notebook.
    [[nodiscard]] static QString historyFolderFor(const QString &path);
    /// Moves the history of the note or notebook at `from` to `to`, as when another program
    /// moved the files themselves.
    bool moveHistory(const QString &from, const QString &to) const;

private:
    void collect(const QString &folder, const VaultIgnore &ignore, QList<VaultEntry> &into) const;

    QString m_root;
};

/// Orders names as people read them: case aside, and "Ch 2" before "Ch 10".
[[nodiscard]] int naturalCompare(QStringView a, QStringView b);

/// Reading and writing note files without losing a byte.
namespace notefile {

/// The note's text, exactly as stored. A file that is not valid UTF-8 is refused rather
/// than read with replacement characters that a save would then write back.
[[nodiscard]] std::optional<QString> read(const QString &path, QString *error);

/// Writes `text` as UTF-8 through a temporary file and a rename, so a crash leaves the
/// old note or the new one, never half of each. A symbolic link stays a link, and a file
/// with other hard links is written in place so they keep seeing it.
bool write(const QString &path, const QString &text, QString *error);

} // namespace notefile

} // namespace jot
