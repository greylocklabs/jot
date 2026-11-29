#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>

namespace jot {

/// A file as a remote holds it.
struct RemoteFile
{
    /// From the vault's root, with `/` between folders.
    QString path;
    /// What the remote calls this version of it; any change to the file changes it.
    QString rev;
    /// The SHA-256 of its bytes, when the remote can say without sending them; else empty.
    QByteArray hash;
};

/// Where a vault syncs to: a folder, a bucket or a cloud drive. Each call blocks until it is
/// done. A write or delete names the version it expects to replace, so two devices writing at
/// once cannot overwrite each other unseen.
class Transport
{
public:
    virtual ~Transport() = default;

    /// Every file the remote holds, hidden ones included.
    virtual std::optional<QList<RemoteFile>> list(QString *error) = 0;
    /// The bytes of the file at `path`, and its `rev`.
    virtual std::optional<QByteArray> get(const QString &path, QString *rev, QString *error) = 0;
    /// Writes `data` at `path` if the remote still holds version `expected` there, or nothing
    /// when `expected` is empty, and gives the new version's rev. Says `stale` instead when the
    /// remote holds another.
    virtual std::optional<QString> put(const QString &path, const QByteArray &data,
                                       const QString &expected, bool *stale, QString *error) = 0;
    /// Removes the file at `path` if the remote still holds version `expected`, keeping it in
    /// the remote's trash where it has one. Says `stale` instead when the remote holds another.
    virtual bool remove(const QString &path, const QString &expected, bool *stale,
                        QString *error) = 0;
};

/// What a sync is asked to do beyond what the remote does on its own, for one that commits or
/// pushes by hand.
struct SyncRequest
{
    /// Commit what changed here with this message first; nothing when empty.
    QString commitMessage;
    /// Push, even where pushes are made by hand.
    bool push = false;
};

/// What a sync did, path by path.
struct SyncReport
{
    /// Changed here from the remote, deleted here included.
    QStringList pulled;
    /// Sent to the remote, deleted there included.
    QStringList pushed;
    /// Changed on both sides and merged line by line.
    QStringList merged;
    /// Changed on both sides where a merge could not be made: the other version is kept beside
    /// the file as a conflict copy, whose path is given here.
    QStringList conflicts;
    /// What went wrong, file by file, to be tried again next time.
    QStringList errors;
    /// The remote could not be reached or read, so nothing was done.
    QString failure;
    /// Files changed here and not committed yet, for a remote that commits by hand.
    int uncommitted = 0;
    /// Commits made here and not pushed yet, for a remote that pushes by hand.
    int unpushed = 0;
    /// For git, the latest commit: its title, the files it changed, and the lines it added
    /// and removed.
    QString lastCommit;
    int commitFiles = 0;
    int commitAdded = 0;
    int commitRemoved = 0;

    [[nodiscard]] bool changedHere() const
    {
        return !pulled.isEmpty() || !merged.isEmpty() || !conflicts.isEmpty();
    }
};

/// Syncs a vault folder with one remote, as Unison does: it keeps what both sides held after the
/// last sync, the base, and decides each file three ways. A change on one side goes to the
/// other. A change on both is merged line by line for text, front matter key by key, and
/// otherwise kept as a conflict copy beside the file. A delete never wins over an edit, and
/// what a sync deletes here goes to the vault's `.jot/trash/`, so nothing is lost.
/// Files changed in a vault since its last sync, by their paths from its root.
struct LocalChanges
{
    /// Made or changed since.
    QStringList changed;
    /// There at the last sync, and gone since.
    QStringList deleted;
};

class SyncEngine
{
public:
    /// Syncs the vault at `root` with `remote`, keeping its base in `stateDir`, a folder of its
    /// own outside the vault for this vault and remote. `device` names this computer in
    /// conflict copies.
    SyncEngine(QString root, std::unique_ptr<Transport> remote, QString stateDir, QString device);
    ~SyncEngine();

    SyncEngine(const SyncEngine &) = delete;
    SyncEngine &operator=(const SyncEngine &) = delete;

    /// Brings the vault and the remote level. Safe to stop at any point: each file's base is
    /// written as soon as that file is done, and the next sync carries on.
    SyncReport sync(const QDateTime &now = QDateTime::currentDateTime());

    /// Whether `path`, from the vault's root, is synced: notes, attachments and `.jot/` are;
    /// other hidden files and `.jot/trash/` are not.
    [[nodiscard]] static bool synced(const QString &path);
    /// The file at a remote's top that says which remote it is, so an unmounted drive or another
    /// remote is never taken for an emptied one. Hidden, so it never syncs into a vault.
    static constexpr QStringView kMarker = u".jot-remote";
    /// Whether a file at `path` is merged line by line when both sides changed it.
    [[nodiscard]] static bool mergeable(const QString &path);
    /// The files in the vault at `root` that differ from the base in `stateDir`, so the next sync
    /// sends them; nothing before the first sync. Reads the base without changing it.
    [[nodiscard]] static std::optional<LocalChanges> localChanges(const QString &root,
                                                                  const QString &stateDir);

    /// `mine` and `theirs`, two edits of a note from `base`, merged: front matter key by key
    /// and the body line by line. Nothing when they changed the same thing differently.
    [[nodiscard]] static std::optional<QString> mergeNote(const QString &base, const QString &mine,
                                                          const QString &theirs);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

/// The remote a sync setting names, written `kind:where`, such as `folder:/mnt/nas/Notes` or
/// `s3:https://s3.example.com/bucket?region=auto`, with `secret`, what the keyring keeps for it
/// under remoteSecretKey(); or nothing, with `error` saying why, for one Jot does not know.
[[nodiscard]] std::unique_ptr<Transport> transportFor(const QString &remote, const QString &secret,
                                                      QString *error);
/// Syncs the vault at `root` once with `remote`, whichever kind it is: a git repository through
/// GitSync, the rest through SyncEngine. `stateDir` is syncStateDir()'s for the pair, which a
/// sync that worked leaves a `synced` file in, so it is never empty after one, whoever synced.
[[nodiscard]] SyncReport syncVault(const QString &root, const QString &remote,
                                   const QString &secret, const QString &stateDir,
                                   const QString &device, const SyncRequest &request = {});
/// What the next sync with `remote` sends from the vault at `root`: the files changed since the
/// last one, or for git, those not committed; nothing before the first sync.
[[nodiscard]] std::optional<LocalChanges> pendingChanges(const QString &root, const QString &remote,
                                                         const QString &stateDir);
/// The files changed and not committed in the vault at `root`, for a git `remote`; none for
/// any other kind.
[[nodiscard]] QStringList uncommittedChanges(const QString &root, const QString &remote,
                                             const QString &stateDir);
/// A git remote's repository and branch, from a setting written `git:<url>[#<branch>]`; the
/// branch is `main` when it is not given.
[[nodiscard]] std::pair<QString, QString> gitRemote(const QString &remote);

/// Whether a remote needs a secret from the keyring, as a bucket's access key or Dropbox's
/// refresh token.
[[nodiscard]] bool remoteNeedsSecret(const QString &remote);
/// The keyring entry a remote's secret is kept under.
[[nodiscard]] QString remoteSecretKey(const QString &remote);
/// Where a remote is, in words for the app: a folder's path.
[[nodiscard]] QString remoteLabel(const QString &remote);
/// The folder that keeps the base of the vault at `vaultRoot` with `remote`: one for each pair,
/// in this computer's state folder, never in the vault.
[[nodiscard]] QString syncStateDir(const QString &vaultRoot, const QString &remote);
/// When a sync with the pair whose state is in `stateDir` last worked, in this or another run or
/// app; nothing before the first.
[[nodiscard]] QDateTime lastSyncedAt(const QString &stateDir);

} // namespace jot
