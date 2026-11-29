#include "SyncController.h"

#include "jot/DriveTransport.h"
#include "jot/DropboxTransport.h"
#include "jot/GitSync.h"
#include "jot/Logging.h"
#include "jot/S3Transport.h"
#include "jot/Secrets.h"
#include "jot/Vault.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSysInfo>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// Whether one of two folders holds the other, or they are the same.
bool nested(const QString &a, const QString &b)
{
    const QString x = QDir(a).canonicalPath() + u'/';
    const QString y = QDir(b).canonicalPath() + u'/';
    return x.startsWith(y) || y.startsWith(x);
}

} // namespace

SyncController::SyncController(Settings &settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    m_soon.setSingleShot(true);
    connect(&m_soon, &QTimer::timeout, this, &SyncController::start);
    m_every.setInterval(kEveryMs);
    connect(&m_every, &QTimer::timeout, this, &SyncController::start);
    m_clock.setInterval(60 * 1000);
    connect(&m_clock, &QTimer::timeout, this, &SyncController::changed);
}

SyncController::~SyncController()
{
    // A sync under way finishes its file and its base, then the app goes; a sign-in waiting
    // for the browser stops waiting.
    m_quitting = true;
    if (m_thread)
        m_thread->wait();
}

void SyncController::setVault(const QString &root, std::function<void()> save)
{
    m_root = root;
    m_save = std::move(save);
    m_remote = root.isEmpty() ? QString() : m_settings.syncRemote(root);
    m_secret.clear();
    m_needsPassphrase = false;
    m_askedForPassphrase = false;
    m_problem.clear();
    // Said from when it last worked, as Jot starts, rather than as if it never had.
    m_lastSynced = m_remote.isEmpty() ? QDateTime() : lastSyncedAt(syncStateDir(root, m_remote));
    m_failedAt = {};
    m_lastReport = {};
    m_waiting.clear();
    m_syncedFrom = {};
    // Syncing only when asked, the first may be a while; till then, what waits is read from
    // what the last sync left.
    m_openedAt = QDateTime::currentDateTime();
    m_changedBefore = m_remote.isEmpty()
                          ? std::nullopt
                          : pendingChanges(root, m_remote, syncStateDir(root, m_remote));
    m_soon.stop();
    applyInterval();
    if (configured()) {
        m_clock.start();
        if (syncEvery() > 0)
            m_soon.start(0);
    } else {
        m_clock.stop();
    }
    Q_EMIT changed();
}

int SyncController::syncEvery() const
{
    if (m_root.isEmpty())
        return kEveryMs / 60000;
    bool ok = false;
    const int minutes = Vault(m_root).setting(u"syncEvery"_s).toInt(&ok);
    // At most a week apart, which a timer's milliseconds still hold.
    return ok && minutes >= 0 ? std::min(minutes, 7 * 24 * 60) : kEveryMs / 60000;
}

void SyncController::applyInterval()
{
    const int minutes = syncEvery();
    if (configured() && minutes > 0) {
        m_every.setInterval(minutes * 60 * 1000);
        m_every.start();
    } else {
        m_every.stop();
        m_soon.stop();
    }
}

void SyncController::reloadOptions()
{
    applyInterval();
    Q_EMIT changed();
}

void SyncController::setWaiting(const QStringList &waiting)
{
    if (m_waiting == waiting)
        return;
    m_waiting = waiting;
    Q_EMIT changed();
}

QStringList SyncController::written() const
{
    return m_lastReport.pulled + m_lastReport.merged + m_lastReport.conflicts;
}

void SyncController::localChanged()
{
    // Syncing only when asked, an edit does not start one either.
    if (configured() && syncEvery() > 0 && !m_soon.isActive())
        m_soon.start(kAfterChangeMs);
}

bool SyncController::syncWithFolder(const QUrl &folder)
{
    const QString path = folder.isLocalFile() ? folder.toLocalFile() : folder.toString();
    if (m_root.isEmpty() || !QFileInfo(path).isDir()) {
        m_problem = tr("Choose a folder to sync with.");
        Q_EMIT changed();
        return false;
    }
    if (nested(path, m_root)) {
        m_problem = tr("Choose a folder outside the notes folder, and not one that holds it.");
        Q_EMIT changed();
        return false;
    }
    const QString remote = u"folder:"_s + QDir(path).absolutePath();
    if (takenByAnotherVault(remote)) {
        m_problem = tr("Another vault on this computer syncs with that folder; choose another.");
        Q_EMIT changed();
        return false;
    }
    m_settings.setSyncRemote(m_root, remote);
    setVault(m_root, m_save);
    return true;
}

void SyncController::syncWithBucket(const QString &endpoint, const QString &region,
                                    const QString &bucket, const QString &folder,
                                    const QString &keyId, const QString &secret)
{
    const QUrl url(endpoint.trimmed());
    if (m_root.isEmpty() || m_thread || !url.isValid() || url.host().isEmpty() ||
        (url.scheme() != u"https" && url.scheme() != u"http") || region.trimmed().isEmpty() ||
        bucket.trimmed().isEmpty() || keyId.trimmed().isEmpty() || secret.isEmpty()) {
        m_problem = tr("Give the bucket's address, region, name and access key.");
        Q_EMIT changed();
        return;
    }
    S3Location location;
    location.endpoint = url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery);
    location.region = region.trimmed();
    location.bucket = bucket.trimmed();
    QString prefix = folder.trimmed();
    while (prefix.startsWith(u'/'))
        prefix.remove(0, 1);
    while (prefix.endsWith(u'/'))
        prefix.chop(1);
    location.prefix = prefix;
    // AWS's own addresses take the bucket in the host name; the rest take it in the path.
    location.pathStyle = !location.endpoint.host().endsWith(u".amazonaws.com"_s);
    const QString credentials = keyId.trimmed() + u':' + secret;
    connectRemote(location.remote(), credentials, [location](QString *secret, QString *) {
        QString error;
        S3Transport bucket(location, *secret);
        bucket.verify(&error);
        return error;
    });
}

QUrl SyncController::startDropbox()
{
    const DropboxSignIn signIn = DropboxSignIn::start(dropboxAppKey());
    m_dropboxVerifier = signIn.verifier;
    return signIn.url;
}

void SyncController::connectDropbox(const QString &code, const QString &folder)
{
    if (m_root.isEmpty() || m_thread || m_dropboxVerifier.isEmpty() || code.trimmed().isEmpty()) {
        m_problem = tr("Open Dropbox to let Jot in, then paste the code it shows.");
        Q_EMIT changed();
        return;
    }
    QString where = folder.trimmed();
    while (where.endsWith(u'/'))
        where.chop(1);
    if (!where.isEmpty() && !where.startsWith(u'/'))
        where.prepend(u'/');
    const QString verifier = m_dropboxVerifier;
    // The code is traded for a lasting token on the thread, which then is the secret kept.
    connectRemote(u"dropbox:"_s + where, code, [verifier, where](QString *secret, QString *) {
        QString error;
        DropboxSignIn signIn;
        signIn.verifier = verifier;
        const std::optional<QString> token = signIn.finish(dropboxAppKey(), *secret, &error);
        if (!token)
            return error;
        *secret = *token;
        DropboxTransport dropbox(dropboxAppKey(), *token, where);
        dropbox.list(&error);
        return error;
    });
}

void SyncController::connectDrive(const QString &folder)
{
    if (m_root.isEmpty() || m_thread)
        return;
    QString name = folder.trimmed();
    if (name.isEmpty())
        name = QDir(m_root).dirName();
    if (name.contains(u'/')) {
        m_problem = tr("Give a folder name without a slash.");
        Q_EMIT changed();
        return;
    }
    connectRemote({}, {}, [this, name](QString *secret, QString *remote) {
        jot::DriveSignIn signIn;
        const QUrl url = signIn.start(googleClientId());
        if (url.isEmpty())
            return tr("Could not listen for Google's answer on this computer.");
        QMetaObject::invokeMethod(
            this, [url] { QDesktopServices::openUrl(url); }, Qt::QueuedConnection);
        QString error;
        const std::optional<QString> token =
            signIn.finish(googleClientId(), googleClientSecret(), kSignInMs, &error, &m_quitting);
        if (!token)
            return error;
        *secret = *token;
        // Found by its name from every computer, as Jot can see only what it made; a folder
        // for each vault, so two vaults never share their notes.
        DriveTransport drive(googleClientId(), googleClientSecret(), *token, {});
        const std::optional<QString> jot = drive.folderNamed(u"Jot"_s, &error);
        if (!jot)
            return error;
        const std::optional<QString> vault = drive.folderNamed(name, &error, *jot);
        if (!vault)
            return error;
        *remote = u"gdrive:"_s + *vault;
        return QString();
    });
}

bool SyncController::gitAvailable()
{
    static const bool available = GitSync::available();
    return available;
}

void SyncController::connectGit(const QString &url, const QString &branch)
{
    const QString repository = url.trimmed();
    const QString on = branch.trimmed().isEmpty() ? u"main"_s : branch.trimmed();
    if (m_root.isEmpty() || m_thread || repository.isEmpty()) {
        m_problem = tr("Give the repository's address.");
        Q_EMIT changed();
        return;
    }
    // A password or token in the address would sit in Jot's settings in plain text. Over HTTP
    // a user name can be a token too; over SSH, as in git@, it is not.
    const QUrl address(repository);
    if (!address.password().isEmpty() ||
        (address.scheme().startsWith(u"http"_s) && !address.userName().isEmpty())) {
        m_problem = tr("Give the address without a password or token in it; use an SSH key or "
                       "git's credential helper to sign in.");
        Q_EMIT changed();
        return;
    }
    connectRemote(u"git:"_s + repository + u'#' + on, {}, [repository](QString *, QString *) {
        QString error;
        GitSync::reachable(repository, &error);
        return error;
    });
}

QString SyncController::failedFiles(int failed, int every)
{
    if (failed == 0)
        return {};
    // Only when it syncs on its own does it try again by itself.
    return every > 0 ? tr("%n file(s) did not sync; Jot tries again shortly.", nullptr, failed)
                     : tr("%n file(s) did not sync; Jot tries again when you sync next.", nullptr,
                          failed);
}

bool SyncController::manualCommits() const
{
    return git() && !GitSync::optionsOf(m_root).autoCommit;
}

bool SyncController::manualPushes() const
{
    return git() && !GitSync::optionsOf(m_root).autoPush;
}

void SyncController::commit(const QString &message)
{
    if (!git() || message.trimmed().isEmpty())
        return;
    m_request.commitMessage = message.trimmed();
    start();
}

void SyncController::push()
{
    if (!git())
        return;
    m_request.push = true;
    start();
}

QStringList SyncController::changes() const
{
    return git() ? uncommittedChanges(m_root, m_remote, syncStateDir(m_root, m_remote))
                 : QStringList();
}

QString SyncController::suggestedMessage(const QStringList &paths) const
{
    return GitSync::commitMessage(GitSync::optionsOf(m_root).message, QSysInfo::machineHostName(),
                                  QDateTime::currentDateTime(), paths);
}

QString SyncController::defaultCommitMessage()
{
    return GitSync::kDefaultMessage;
}

QVariantMap SyncController::ownRepository() const
{
    const GitSync::OwnRepository own =
        m_root.isEmpty() ? GitSync::OwnRepository{} : GitSync::ownRepository(m_root);
    return {{u"exists"_s, own.exists}, {u"origin"_s, own.origin}, {u"branch"_s, own.branch}};
}

void SyncController::connectRemote(const QString &remote, const QString &secret,
                                   std::function<QString(QString *secret, QString *remote)> check)
{
    m_checking = true;
    m_problem.clear();
    Q_EMIT changed();
    const QString root = m_root;
    m_thread = QThread::create([this, root, remote, secret, check] {
        QString kept = secret;
        QString named = remote;
        const QString error = check(&kept, &named);
        QMetaObject::invokeMethod(
            this,
            [this, root, remote = named, kept, error] {
                m_thread->wait();
                m_thread = nullptr;
                m_checking = false;
                // Another vault opened meanwhile: this one was not asked to sync with it.
                if (m_root != root) {
                    Q_EMIT changed();
                    return;
                }
                QString problem = error;
                if (problem.isEmpty() && takenByAnotherVault(remote))
                    problem = tr("Another vault on this computer syncs there; choose another "
                                 "place for this one.");
                if (problem.isEmpty() && remoteNeedsSecret(remote) &&
                    !secrets::write(remoteSecretKey(remote), kept, &problem))
                    problem = tr("Could not keep the key in the keyring: %1").arg(problem);
                if (!problem.isEmpty()) {
                    m_problem = problem;
                    Q_EMIT changed();
                    return;
                }
                m_dropboxVerifier.clear();
                m_settings.setSyncRemote(m_root, remote);
                setVault(m_root, m_save);
                // Connecting was asking for a sync, even where they run only when asked.
                if (syncEvery() == 0)
                    start();
            },
            Qt::QueuedConnection);
    });
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    m_thread->start(QThread::LowPriority);
}

bool SyncController::takenByAnotherVault(const QString &remote) const
{
    const int own = m_settings.syncRemote(m_root) == remote ? 1 : 0;
    return m_settings.syncRemoteUses(remote) > own;
}

void SyncController::stop()
{
    if (m_root.isEmpty())
        return;
    // A bucket's key, or a Git remote's SSH passphrase, leaves the keyring with it, unless
    // another vault syncs there too.
    if ((remoteNeedsSecret(m_remote) || git()) && m_settings.syncRemoteUses(m_remote) <= 1) {
        QString error;
        if (!secrets::remove(remoteSecretKey(m_remote), &error))
            qCWarning(lcVault) << "could not take the sync key out of the keyring:" << error;
    }
    // What the last sync knew goes too, so choosing the same remote again starts afresh.
    if (configured() && !m_thread)
        QDir(syncStateDir(m_root, m_remote)).removeRecursively();
    m_settings.setSyncRemote(m_root, {});
    setVault(m_root, m_save);
}

void SyncController::syncNow()
{
    m_soon.stop();
    start();
}

bool SyncController::firstSync() const
{
    return configured() && QDir(syncStateDir(m_root, m_remote)).isEmpty();
}

bool SyncController::wantsPassphrase(const QString &remote, const QString &failure)
{
    return remote.startsWith(u"git:") && failure.contains(u"Permission denied (publickey"_s);
}

bool SyncController::setSshPassphrase(const QString &passphrase)
{
    if (!m_remote.startsWith(u"git:") || passphrase.isEmpty())
        return false;
    QString error;
    if (!secrets::write(remoteSecretKey(m_remote), passphrase, &error)) {
        m_problem = tr("Could not keep the passphrase in the keyring: %1").arg(error);
        Q_EMIT changed();
        return false;
    }
    m_secret = passphrase;
    m_needsPassphrase = false;
    Q_EMIT changed();
    syncNow();
    return true;
}

bool SyncController::forgetSshPassphrase()
{
    QString error;
    if (!secrets::remove(remoteSecretKey(m_remote), &error)) {
        m_problem = tr("Could not take the passphrase out of the keyring: %1").arg(error);
        Q_EMIT changed();
        return false;
    }
    m_secret.clear();
    Q_EMIT changed();
    return true;
}

void SyncController::start()
{
    if (!configured())
        return;
    if (m_thread) {
        m_again = true;
        return;
    }
    if (m_save)
        m_save();
    // A Git remote's SSH passphrase, when one was given, read once, and missing is fine.
    if (m_remote.startsWith(u"git:") && m_secret.isEmpty() && !m_askedForPassphrase) {
        m_askedForPassphrase = true;
        QString ignored;
        if (const std::optional<QString> kept = secrets::read(remoteSecretKey(m_remote), &ignored))
            m_secret = *kept;
    }
    // The key is read once from the keyring, here, as the keyring may ask to be unlocked.
    if (remoteNeedsSecret(m_remote) && m_secret.isEmpty()) {
        QString error;
        const std::optional<QString> secret = secrets::read(remoteSecretKey(m_remote), &error);
        if (!secret) {
            m_problem = tr("The key for %1 is not in the keyring: %2").arg(remote(), error);
            Q_EMIT changed();
            return;
        }
        m_secret = *secret;
    }
    const QString root = m_root;
    const QString remote = m_remote;
    const QString secret = m_secret;
    const QString state = syncStateDir(root, remote);
    const QString device = QSysInfo::machineHostName();
    const SyncRequest request = std::exchange(m_request, {});
    m_startedAt = QDateTime::currentDateTime();
    m_thread = QThread::create([this, root, remote, secret, state, device, request] {
        const SyncReport report = syncVault(root, remote, secret, state, device, request);
        // SSH turned away with no agent holding the key: its passphrase is asked for when it
        // has one. Looking runs ssh-keygen, so it is done here rather than on the UI's thread.
        const bool locked = wantsPassphrase(remote, report.failure) && GitSync::lockedSshKey();
        QMetaObject::invokeMethod(
            this, [this, report, locked] { done(report, locked); }, Qt::QueuedConnection);
    });
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    m_thread->start(QThread::LowPriority);
    Q_EMIT changed();
}

void SyncController::done(const SyncReport &report, bool needsPassphrase)
{
    if (m_thread) {
        m_thread->wait();
        m_thread = nullptr;
    }
    m_uncommitted = report.uncommitted;
    m_unpushed = report.unpushed;
    if (!report.failure.isEmpty()) {
        qCWarning(lcVault) << "sync failed:" << report.failure;
        m_problem = report.failure;
        m_failedAt = QDateTime::currentDateTime();
        m_needsPassphrase = needsPassphrase;
        if (m_needsPassphrase)
            m_problem = m_secret.isEmpty()
                            ? tr("Your SSH key needs its passphrase; give it in Settings, Sync.")
                            : tr("The SSH passphrase did not unlock your key; give it again in "
                                 "Settings, Sync.");
    } else {
        m_needsPassphrase = false;
        m_lastReport = report;
        m_syncedFrom = m_startedAt;
        m_failedAt = {};
        qCInfo(lcVault) << "synced: pulled" << report.pulled.size() << "pushed"
                        << report.pushed.size() << "merged" << report.merged.size() << "conflicts"
                        << report.conflicts;
        for (const QString &error : report.errors)
            qCWarning(lcVault) << "could not sync" << error;
        m_lastSynced = QDateTime::currentDateTime();
        m_problem = failedFiles(int(report.errors.size()), syncEvery());
        if (!report.errors.isEmpty() && syncEvery() > 0 && !m_soon.isActive())
            m_soon.start(kAfterChangeMs);
    }
    Q_EMIT changed();
    Q_EMIT finished(report);
    if (m_again) {
        m_again = false;
        start();
    }
}

QString SyncController::stamp() const
{
    if (!configured() || !m_lastSynced.isValid())
        return {};
    return tr("Updated %1").arg(QLocale().toString(m_lastSynced.time(), QLocale::ShortFormat));
}

QString SyncController::label() const
{
    if (!configured())
        return {};
    if (syncing())
        return tr("Syncing...");
    if (!m_problem.isEmpty())
        return tr("Sync failed");
    if (!m_waiting.isEmpty())
        return tr("%n change(s) to send", nullptr, int(m_waiting.size()));
    return stamp();
}

QString SyncController::details() const
{
    if (!configured())
        return {};
    const auto when = [](const QDateTime &time) {
        return QLocale().toString(time, QLocale::LongFormat);
    };
    QStringList lines;
    if (syncing()) {
        lines << tr("Syncing...");
    } else if (!m_problem.isEmpty()) {
        lines << tr("Sync failed: %1").arg(m_problem);
        if (m_failedAt.isValid())
            lines << tr("Tried %1").arg(when(m_failedAt));
        lines << (m_lastSynced.isValid() ? tr("Last worked %1").arg(when(m_lastSynced))
                                         : tr("Not synced yet"));
    } else if (!m_lastSynced.isValid()) {
        lines << tr("Not synced yet");
    } else {
        lines << tr("Synced %1").arg(when(m_lastSynced));
        const SyncReport &last = m_lastReport;
        if (!last.lastCommit.isEmpty()) {
            lines << tr("Last commit: %1").arg(last.lastCommit)
                  << tr("Notes changed: %1, lines added: %2, removed: %3")
                         .arg(last.commitFiles)
                         .arg(last.commitAdded)
                         .arg(last.commitRemoved);
        } else if (m_syncedFrom.isValid()) {
            // Counts are known only for a sync since Jot started.
            lines << tr("Notes sent: %1, received: %2")
                         .arg(last.pushed.size())
                         .arg(last.pulled.size() + last.merged.size());
        }
    }
    // What the next sync sends, the first few by name.
    if (!m_waiting.isEmpty()) {
        constexpr qsizetype kNamed = 8;
        lines << tr("Waiting to be sent:");
        for (const QString &path : m_waiting.first(std::min(kNamed, m_waiting.size())))
            lines << u"    "_s + path;
        if (m_waiting.size() > kNamed)
            lines << u"    "_s + tr("and %n more", nullptr, int(m_waiting.size() - kNamed));
    }
    return lines.join(u'\n');
}

QString SyncController::summary() const
{
    if (m_checking)
        return tr("Checking...");
    if (!configured())
        return tr("Not syncing");
    if (syncing())
        return tr("Syncing...");
    if (!m_problem.isEmpty())
        return tr("Sync: %1").arg(m_problem);
    if (!m_lastSynced.isValid())
        return tr("Not synced yet");
    // What waits on a commit or a push by hand is said before when it last synced.
    QStringList waiting;
    if (m_uncommitted > 0)
        waiting << tr("%n file(s) not committed", nullptr, m_uncommitted);
    if (m_unpushed > 0)
        waiting << tr("%n commit(s) not pushed", nullptr, m_unpushed);
    if (!waiting.isEmpty())
        return waiting.join(u", "_s);
    const qint64 minutes = m_lastSynced.secsTo(QDateTime::currentDateTime()) / 60;
    if (minutes < 1)
        return tr("Synced just now");
    if (minutes < 60)
        return tr("Synced %n minute(s) ago", nullptr, int(minutes));
    return tr("Synced at %1").arg(QLocale().toString(m_lastSynced.time(), QLocale::ShortFormat));
}

} // namespace jot
