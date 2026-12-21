#include "jot/VaultIndex.h"

#include "greylock/Identity.h"
#include "jot/DataLinks.h"
#include "jot/FrontMatter.h"
#include "jot/Logging.h"
#include "jot/NoteScan.h"
#include "jot/VaultIgnore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUrl>

#include <sys/stat.h>

#include <algorithm>
#include <functional>
#include <limits>
#include <tuple>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

const QString kNoteSuffix = u".md"_s;

struct Stamp
{
    qint64 size = -1;
    qint64 modified = -1;
};

std::optional<Stamp> stampOf(const QString &file)
{
    struct stat status{};
    if (::stat(QFile::encodeName(file).constData(), &status) != 0)
        return std::nullopt;
    return Stamp{qint64(status.st_size),
                 qint64(status.st_mtim.tv_sec) * 1000000000 + status.st_mtim.tv_nsec};
}

QStringList listOf(const QVariant &value)
{
    if (value.typeId() == QMetaType::QStringList)
        return value.toStringList();
    const QString text = value.toString().trimmed();
    return text.isEmpty() ? QStringList() : QStringList{text};
}

QString folderOf(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    return slash < 0 ? QString() : path.left(slash);
}

/// `text` for LIKE, with its own % and _ taken literally.
QString likeEscaped(const QString &text)
{
    QString escaped = text;
    escaped.replace(u'\\', u"\\\\"_s).replace(u'%', u"\\%"_s).replace(u'_', u"\\_"_s);
    return escaped;
}

bool exec(QSqlQuery &query, const char *what)
{
    if (query.exec())
        return true;
    qCWarning(lcVault) << "index:" << what << "failed:" << query.lastError().text();
    return false;
}

} // namespace

bool isOverdue(const QString &due, const QDate &today)
{
    const QDate date = QDate::fromString(due.trimmed().left(10), Qt::ISODate);
    return date.isValid() && date < today;
}

void sortNotes(QList<NoteInfo> &notes, const QString &sort)
{
    const bool reversed = sort.startsWith(u'-');
    const QString order = reversed ? sort.mid(1) : sort;
    // When the note was made, in milliseconds, or when it last changed for want of that.
    const auto made = [](const NoteInfo &note) {
        QDateTime when = QDateTime::fromString(note.created.trimmed(), Qt::ISODate);
        if (!when.isValid()) {
            const QDate date = QDate::fromString(note.created.trimmed().left(10), Qt::ISODate);
            if (date.isValid())
                when = date.startOfDay(QTimeZone::UTC);
        }
        return when.isValid() ? when.toMSecsSinceEpoch() : note.modified / 1000000;
    };
    QHash<QString, qint64> created;
    if (order == u"created") {
        for (const NoteInfo &note : std::as_const(notes))
            created.insert(note.path, made(note));
    }
    std::ranges::stable_sort(notes, [&](const NoteInfo &a, const NoteInfo &b) {
        if (order == u"title")
            return naturalCompare(a.title, b.title) < 0;
        if (order == u"created" && created[a.path] != created[b.path])
            return created[a.path] > created[b.path];
        return a.modified != b.modified ? a.modified > b.modified : a.path < b.path;
    });
    if (reversed)
        std::ranges::reverse(notes);
}

VaultIndex::VaultIndex(Vault vault, QString databasePath)
    : m_vault(std::move(vault)),
      m_path(databasePath.isEmpty() ? defaultPath(m_vault) : std::move(databasePath)),
      m_connection(u"jot-index-%1"_s.arg(quintptr(this), 0, 16))
{}

VaultIndex::~VaultIndex()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

QString VaultIndex::defaultPath(const Vault &vault)
{
    const QByteArray hash = QCryptographicHash::hash(QDir(vault.root()).absolutePath().toUtf8(),
                                                     QCryptographicHash::Sha256)
                                .toHex()
                                .left(16);
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u'/' +
           greylock::identity::dirName() + u"/index/"_s + QString::fromLatin1(hash) + u".sqlite"_s;
}

bool VaultIndex::open(QString *error)
{
    m_names.reset();
    if (!QDir().mkpath(QFileInfo(m_path).path())) {
        *error = QObject::tr("could not create %1").arg(QFileInfo(m_path).path());
        return false;
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, m_connection);
    db.setDatabaseName(m_path);
    if (!db.open()) {
        *error = db.lastError().text();
        return false;
    }
    QSqlQuery version(db);
    version.exec(u"PRAGMA user_version"_s);
    const int schema = version.next() ? version.value(0).toInt() : 0;
    if (schema != kSchema) {
        // A cache: an index from another version is thrown away and read again.
        qCInfo(lcVault) << "index schema" << schema << "is not" << kSchema << ", rebuilding";
        db.close();
        QFile::remove(m_path);
        if (!db.open()) {
            *error = db.lastError().text();
            return false;
        }
        if (!createSchema(error))
            return false;
    }
    QSqlQuery(u"PRAGMA journal_mode = WAL"_s, db);
    // The app and `jot lsp` can both have the vault open; a write waits for the other's.
    QSqlQuery(u"PRAGMA busy_timeout = 5000"_s, db);
    return true;
}

bool VaultIndex::createSchema(QString *error)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    const QStringList statements{
        u"CREATE TABLE notes (path TEXT PRIMARY KEY, title TEXT, size INTEGER, modified INTEGER, "
        u"created TEXT, type TEXT)"_s,
        u"CREATE TABLE tags (path TEXT, tag TEXT COLLATE NOCASE)"_s,
        u"CREATE INDEX tags_by_tag ON tags (tag)"_s,
        u"CREATE INDEX tags_by_path ON tags (path)"_s,
        u"CREATE TABLE aliases (path TEXT, alias TEXT COLLATE NOCASE)"_s,
        u"CREATE INDEX aliases_by_path ON aliases (path)"_s,
        u"CREATE TABLE links (source TEXT, raw TEXT, target TEXT, kind TEXT, line INTEGER)"_s,
        u"CREATE INDEX links_by_source ON links (source)"_s,
        u"CREATE INDEX links_by_target ON links (target)"_s,
        u"CREATE TABLE tasks (path TEXT, line INTEGER, done INTEGER, text TEXT)"_s,
        u"CREATE INDEX tasks_by_path ON tasks (path)"_s,
        u"CREATE TABLE properties (path TEXT, key TEXT COLLATE NOCASE, value TEXT)"_s,
        u"CREATE INDEX properties_by_key ON properties (key)"_s,
        u"CREATE INDEX properties_by_path ON properties (path)"_s,
        u"CREATE VIRTUAL TABLE notes_fts USING fts5(path UNINDEXED, title, aliases, tags, body, "
        u"tokenize = 'unicode61 remove_diacritics 2')"_s,
        u"PRAGMA user_version = %1"_s.arg(kSchema),
    };
    for (const QString &statement : statements) {
        QSqlQuery query(db);
        if (!query.exec(statement)) {
            *error = query.lastError().text();
            return false;
        }
    }
    return true;
}

QStringList VaultIndex::refresh()
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QHash<QString, Stamp> known;
    QSqlQuery stored(u"SELECT path, size, modified FROM notes"_s, db);
    while (stored.next())
        known.insert(stored.value(0).toString(),
                     {stored.value(1).toLongLong(), stored.value(2).toLongLong()});

    QStringList changed;
    for (const QString &path : m_vault.notes()) {
        const std::optional<Stamp> stamp = stampOf(m_vault.absolute(path));
        const auto it = known.constFind(path);
        if (!stamp || it == known.cend() || it->size != stamp->size ||
            it->modified != stamp->modified)
            changed.append(path);
        known.remove(path);
    }
    changed.append(known.keys());
    if (!changed.isEmpty())
        update(changed);
    return changed;
}

void VaultIndex::update(const QStringList &paths)
{
    m_names.reset();
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    const VaultIgnore ignore(m_vault);
    for (const QString &path : paths) {
        drop(path);
        if (QFileInfo(m_vault.absolute(path)).isFile() && !ignore.ignored(path, false))
            read(path);
    }
    resolveLinks();
    db.commit();
}

void VaultIndex::drop(const QString &path)
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    // The search table is found by row, which matches the note's; by path it would be read whole.
    for (const QString &statement :
         {u"DELETE FROM notes_fts WHERE rowid = (SELECT rowid FROM notes WHERE path = ?)"_s,
          u"DELETE FROM notes WHERE path = ?"_s, u"DELETE FROM tags WHERE path = ?"_s,
          u"DELETE FROM aliases WHERE path = ?"_s, u"DELETE FROM links WHERE source = ?"_s,
          u"DELETE FROM tasks WHERE path = ?"_s, u"DELETE FROM properties WHERE path = ?"_s}) {
        QSqlQuery query(db);
        query.prepare(statement);
        query.addBindValue(path);
        exec(query, "drop");
    }
}

void VaultIndex::read(const QString &path)
{
    QString error;
    const std::optional<QString> text = notefile::read(m_vault.absolute(path), &error);
    const std::optional<Stamp> stamp = stampOf(m_vault.absolute(path));
    if (!text || !stamp) {
        qCWarning(lcVault) << "index: could not read" << path << error;
        return;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    // A data file is found by its name and its words, and links by the values that are one
    // `[[...]]` link alone; it has no front matter or tasks.
    if (Vault::isDataFile(path)) {
        const QString title = Vault::titleFromPath(path);
        QSqlQuery note(db);
        note.prepare(u"INSERT INTO notes VALUES (?, ?, ?, ?, '', '')"_s);
        for (const QVariant &value :
             {QVariant(path), QVariant(title), QVariant(stamp->size), QVariant(stamp->modified)})
            note.addBindValue(value.toString());
        exec(note, "data file");
        const QVariant row = note.lastInsertId();
        QSqlQuery fts(db);
        fts.prepare(u"INSERT INTO notes_fts (rowid, path, title, aliases, tags, body) VALUES (?, "
                    u"?, ?, '', '', ?)"_s);
        fts.addBindValue(row);
        fts.addBindValue(path);
        fts.addBindValue(title);
        fts.addBindValue(*text);
        exec(fts, "search text");
        for (const DataLink &link : dataLinks(QFileInfo(path).suffix().toLower(), *text)) {
            QSqlQuery query(db);
            query.prepare(u"INSERT INTO links VALUES (?, ?, NULL, 'link', ?)"_s);
            query.addBindValue(path);
            query.addBindValue(link.raw);
            query.addBindValue(link.line);
            exec(query, "link");
        }
        return;
    }
    const NoteParts parts = splitFrontMatter(*text);
    const QVariantMap meta = readFrontMatter(parts.frontMatter);
    const NoteScan scan = scanNote(parts.body, bodyFirstLine(*text, parts.body));

    QString title = meta.value(u"title"_s).toString().trimmed();
    if (title.isEmpty())
        title = Vault::titleFromPath(path);
    QStringList tags;
    for (QString tag : listOf(meta.value(u"tags"_s, meta.value(u"tag"_s)))) {
        if (tag.startsWith(u'#'))
            tag.remove(0, 1);
        if (!tag.isEmpty() && !tags.contains(tag, Qt::CaseInsensitive))
            tags.append(tag);
    }
    for (const QString &tag : scan.tags) {
        if (!tags.contains(tag, Qt::CaseInsensitive))
            tags.append(tag);
    }
    const QStringList aliases = listOf(meta.value(u"aliases"_s, meta.value(u"alias"_s)));

    QSqlQuery note(db);
    note.prepare(u"INSERT INTO notes VALUES (?, ?, ?, ?, ?, ?)"_s);
    for (const QVariant &value :
         {QVariant(path), QVariant(title), QVariant(stamp->size), QVariant(stamp->modified),
          meta.value(u"created"_s), meta.value(u"type"_s)})
        note.addBindValue(value.isValid() ? value.toString() : QString());
    exec(note, "note");
    // Read now: SQLite reports the connection's latest insert, which the lists below change.
    const QVariant row = note.lastInsertId();

    const auto insertAll = [&db, &path](const QString &statement, const QStringList &values) {
        for (const QString &value : values) {
            QSqlQuery query(db);
            query.prepare(statement);
            query.addBindValue(path);
            query.addBindValue(value);
            exec(query, "list");
        }
    };
    insertAll(u"INSERT INTO tags VALUES (?, ?)"_s, tags);
    // The other keys, for a search by any of them; a list's items each have a row.
    static const QStringList kOwnColumns = {u"title"_s, u"tags"_s, u"tag"_s, u"aliases"_s,
                                            u"alias"_s};
    for (auto it = meta.cbegin(); it != meta.cend(); ++it) {
        if (kOwnColumns.contains(it.key(), Qt::CaseInsensitive) ||
            it->typeId() == QMetaType::QVariantMap)
            continue;
        for (const QString &value : listOf(*it)) {
            QSqlQuery query(db);
            query.prepare(u"INSERT INTO properties VALUES (?, ?, ?)"_s);
            query.addBindValue(path);
            query.addBindValue(it.key());
            query.addBindValue(value);
            exec(query, "property");
        }
    }
    insertAll(u"INSERT INTO aliases VALUES (?, ?)"_s, aliases);

    for (const NoteScan::Link &link : scan.links) {
        QSqlQuery query(db);
        query.prepare(u"INSERT INTO links VALUES (?, ?, NULL, ?, ?)"_s);
        query.addBindValue(path);
        query.addBindValue(link.raw);
        query.addBindValue(link.kind);
        query.addBindValue(link.line);
        exec(query, "link");
    }
    // A front matter value that is one [[ ]] link, as a link property is written, links too.
    const int frontLine = bodyFirstLine(*text, parts.frontMatter);
    for (const DataLink &link : parts.hasFrontMatter
                                    ? dataLinks(u"yaml"_s, parts.frontMatter.toString())
                                    : QList<DataLink>()) {
        QSqlQuery query(db);
        query.prepare(u"INSERT INTO links VALUES (?, ?, NULL, 'link', ?)"_s);
        query.addBindValue(path);
        query.addBindValue(link.raw);
        query.addBindValue(frontLine + link.line - 1);
        exec(query, "link");
    }
    // `tasks: off` keeps a checklist that is no to-do list out of every list of to-dos.
    const QString tasksKey = meta.value(u"tasks"_s).toString().trimmed().toLower();
    const bool tasksOff = tasksKey == u"off" || tasksKey == u"false" || tasksKey == u"no";
    for (const NoteScan::Task &task : tasksOff ? QList<NoteScan::Task>() : scan.tasks) {
        QSqlQuery query(db);
        query.prepare(u"INSERT INTO tasks VALUES (?, ?, ?, ?)"_s);
        query.addBindValue(path);
        query.addBindValue(task.line);
        // 0 open, 1 done, 2 cancelled.
        query.addBindValue(task.cancelled ? 2 : task.done ? 1 : 0);
        query.addBindValue(task.text);
        exec(query, "task");
    }

    QSqlQuery fts(db);
    fts.prepare(
        u"INSERT INTO notes_fts (rowid, path, title, aliases, tags, body) VALUES (?, ?, ?, ?, "
        u"?, ?)"_s);
    fts.addBindValue(row);
    fts.addBindValue(path);
    fts.addBindValue(title);
    fts.addBindValue(aliases.join(u' '));
    fts.addBindValue(tags.join(u' '));
    fts.addBindValue(parts.body.toString());
    exec(fts, "search text");
}

namespace {

/// Where links lead, worked out from the notes and aliases the index holds, in memory so a
/// whole vault's links can be resolved after every save.
class Resolver
{
public:
    Resolver(const Vault &vault, const QSqlDatabase &db) : m_vault(vault)
    {
        QSqlQuery notes(u"SELECT path FROM notes"_s, db);
        while (notes.next()) {
            const QString path = notes.value(0).toString();
            m_notes.insert(path);
            m_byName[Vault::titleFromPath(path).toLower()].append(path);
        }
        QSqlQuery aliases(u"SELECT alias, path FROM aliases ORDER BY length(path), path"_s, db);
        while (aliases.next()) {
            const QString alias = aliases.value(0).toString().toLower();
            if (!m_byAlias.contains(alias))
                m_byAlias.insert(alias, aliases.value(1).toString());
        }
    }

    QString resolve(const QString &raw, const QString &from) const
    {
        QString target = raw;
        const qsizetype anchor = target.indexOf(u'#');
        if (anchor >= 0)
            target.truncate(anchor);
        target = QUrl::fromPercentEncoding(target.toUtf8()).trimmed();
        if (target.isEmpty())
            return anchor >= 0 ? from : QString();

        // A path from the note's folder, then from the vault's root, never climbing out. One
        // that starts with a slash is from the root, as GitHub and other editors read it.
        const bool rooted = target.startsWith(u'/');
        if (rooted)
            target = target.mid(1);
        for (const QString &base :
             rooted ? QStringList{QString()} : QStringList{folderOf(from), QString()}) {
            const QString path = QDir::cleanPath(base.isEmpty() ? target : base + u'/' + target);
            if (path.isEmpty() || path == u".." || path.startsWith(u"../"_s) ||
                QDir::isAbsolutePath(path))
                continue;
            if (!path.endsWith(kNoteSuffix) && m_notes.contains(path + kNoteSuffix))
                return path + kNoteSuffix;
            if (m_notes.contains(path))
                return path;
            // Only a name with an extension can be an attachment, so others never touch the disk.
            if (!QFileInfo(path).suffix().isEmpty() && !path.endsWith(kNoteSuffix) &&
                QFileInfo(m_vault.absolute(path)).isFile())
                return path;
        }

        // By name: a note whose path ends with what was written, nearest then shortest.
        QString wanted = target;
        if (wanted.endsWith(kNoteSuffix, Qt::CaseInsensitive))
            wanted.chop(kNoteSuffix.size());
        const QString name = wanted.section(u'/', -1).toLower();
        QStringList matches;
        for (const QString &path : m_byName.value(name)) {
            if (!wanted.contains(u'/') ||
                path.endsWith(u'/' + wanted + kNoteSuffix, Qt::CaseInsensitive) ||
                path.compare(wanted + kNoteSuffix, Qt::CaseInsensitive) == 0)
                matches.append(path);
        }
        if (!matches.isEmpty()) {
            const QString folder = folderOf(from);
            std::ranges::sort(matches, [&folder](const QString &a, const QString &b) {
                const bool aHere = folderOf(a) == folder;
                const bool bHere = folderOf(b) == folder;
                if (aHere != bHere)
                    return aHere;
                return a.size() != b.size() ? a.size() < b.size() : a < b;
            });
            return matches.first();
        }
        if (const QString alias = m_byAlias.value(wanted.toLower()); !alias.isEmpty())
            return alias;

        // An attachment by name alone, as ![[map.png]] writes it, is looked for beside the
        // note, in its own attachments first. Only a name that ends like a file's does, so
        // a note called "v1.2 plan" never sends Jot to the disk.
        static const QRegularExpression extension(u"\\.[A-Za-z0-9]{1,5}$"_s);
        if (!target.contains(u'/') && extension.match(target).hasMatch()) {
            for (const QString &folder : {Vault::assetsFolderFor(from), folderOf(from)}) {
                const QString path = folder.isEmpty() ? target : folder + u'/' + target;
                if (QFileInfo(m_vault.absolute(path)).isFile())
                    return path;
            }
        }
        return {};
    }

private:
    const Vault &m_vault;
    QSet<QString> m_notes;
    QHash<QString, QStringList> m_byName;
    QHash<QString, QString> m_byAlias;
};

} // namespace

QString VaultIndex::resolve(const QString &raw, const QString &from) const
{
    return Resolver(m_vault, QSqlDatabase::database(m_connection)).resolve(raw, from);
}

QStringList VaultIndex::ambiguousTargets(const QString &raw, const QString &from) const
{
    QString target = raw.section(u'#', 0, 0);
    target = QUrl::fromPercentEncoding(target.toUtf8()).trimmed();
    static const QRegularExpression scheme(u"^[A-Za-z][A-Za-z0-9+.-]*:"_s);
    if (target.isEmpty() || scheme.match(target).hasMatch())
        return {};
    if (!m_names) {
        Names names;
        QSqlQuery notes(u"SELECT path FROM notes"_s, QSqlDatabase::database(m_connection));
        QHash<QString, QStringList> byName;
        while (notes.next()) {
            const QString path = notes.value(0).toString();
            names.notes.insert(path);
            byName[Vault::titleFromPath(path).toLower()].append(path);
        }
        for (auto it = byName.cbegin(); it != byName.cend(); ++it) {
            if (it.value().size() > 1)
                names.shared.insert(it.key(), it.value());
        }
        m_names = std::move(names);
    }
    // A path that reaches a note, from the note's folder or the vault's root, means that one.
    const bool rooted = target.startsWith(u'/');
    const QString bare = rooted ? target.mid(1) : target;
    for (const QString &base :
         rooted ? QStringList{QString()} : QStringList{folderOf(from), QString()}) {
        const QString path = QDir::cleanPath(base.isEmpty() ? bare : base + u'/' + bare);
        if (m_names->notes.contains(path) || m_names->notes.contains(path + kNoteSuffix))
            return {};
    }
    QString wanted = bare;
    if (wanted.endsWith(kNoteSuffix, Qt::CaseInsensitive))
        wanted.chop(kNoteSuffix.size());
    QStringList matches;
    for (const QString &path : m_names->shared.value(wanted.section(u'/', -1).toLower())) {
        if (!wanted.contains(u'/') ||
            path.endsWith(u'/' + wanted + kNoteSuffix, Qt::CaseInsensitive))
            matches.append(path);
    }
    const QString folder = folderOf(from);
    if (matches.size() < 2 ||
        std::ranges::any_of(matches, [&](const QString &path) { return folderOf(path) == folder; }))
        return {};
    const auto depth = [](const QString &path) { return path.count(u'/'); };
    std::ranges::sort(matches, [&](const QString &a, const QString &b) {
        return depth(a) != depth(b) ? depth(a) < depth(b) : a < b;
    });
    const qsizetype nearest = depth(matches.first());
    matches.removeIf([&](const QString &path) { return depth(path) != nearest; });
    return matches.size() > 1 ? matches : QStringList();
}

void VaultIndex::resolveLinks()
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    const Resolver resolver(m_vault, db);
    QSqlQuery links(u"SELECT rowid, source, raw, target FROM links"_s, db);
    QList<std::pair<qint64, QString>> changes;
    while (links.next()) {
        const QString target =
            resolver.resolve(links.value(2).toString(), links.value(1).toString());
        if (target != links.value(3).toString() || (target.isEmpty() != links.value(3).isNull()))
            changes.append({links.value(0).toLongLong(), target});
    }
    for (const auto &[row, target] : std::as_const(changes)) {
        QSqlQuery update(db);
        update.prepare(u"UPDATE links SET target = ? WHERE rowid = ?"_s);
        update.addBindValue(target.isEmpty() ? QVariant(QMetaType(QMetaType::QString))
                                             : QVariant(target));
        update.addBindValue(row);
        exec(update, "resolve");
    }
}

NoteInfo VaultIndex::infoFrom(const QSqlQuery &query) const
{
    NoteInfo info;
    info.path = query.value(0).toString();
    info.title = query.value(1).toString();
    info.created = query.value(2).toString();
    info.type = query.value(3).toString();
    info.modified = query.value(4).toLongLong();
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    const auto listFor = [&db, &info](const QString &statement) {
        QStringList values;
        QSqlQuery list(db);
        list.prepare(statement);
        list.addBindValue(info.path);
        if (list.exec()) {
            while (list.next())
                values.append(list.value(0).toString());
        }
        return values;
    };
    info.tags = listFor(u"SELECT tag FROM tags WHERE path = ? ORDER BY rowid"_s);
    info.aliases = listFor(u"SELECT alias FROM aliases WHERE path = ? ORDER BY rowid"_s);
    return info;
}

std::optional<NoteInfo> VaultIndex::note(const QString &path) const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT path, title, created, type, modified FROM notes WHERE path = ?"_s);
    query.addBindValue(path);
    if (!query.exec() || !query.next())
        return std::nullopt;
    return infoFrom(query);
}

bool VaultIndex::isHidden(const QString &path) const
{
    return std::ranges::any_of(m_hidden, [&path](const QString &hidden) {
        return path == hidden || (path.startsWith(hidden) && path.at(hidden.size()) == u'/');
    });
}

QList<NoteInfo> VaultIndex::notesIn(const QString &folder) const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    if (folder.isEmpty()) {
        query.prepare(u"SELECT path, title, created, type, modified FROM notes"_s);
    } else {
        query.prepare(
            u"SELECT path, title, created, type, modified FROM notes WHERE path LIKE ? ESCAPE '\\'"_s);
        query.addBindValue(likeEscaped(folder) + u"/%"_s);
    }
    // Tags and aliases come in one query each, not two for every note.
    QHash<QString, QStringList> tags;
    QHash<QString, QStringList> aliases;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    for (auto [table, column, into] :
         {std::tuple{"tags", "tag", &tags}, std::tuple{"aliases", "alias", &aliases}}) {
        QSqlQuery list(u"SELECT path, %1 FROM %2 ORDER BY rowid"_s.arg(QLatin1String(column),
                                                                       QLatin1String(table)),
                       db);
        while (list.next())
            (*into)[list.value(0).toString()].append(list.value(1).toString());
    }
    QList<NoteInfo> notes;
    if (exec(query, "notes in folder")) {
        while (query.next()) {
            NoteInfo info;
            info.path = query.value(0).toString();
            info.title = query.value(1).toString();
            info.created = query.value(2).toString();
            info.type = query.value(3).toString();
            info.modified = query.value(4).toLongLong();
            info.tags = tags.value(info.path);
            info.aliases = aliases.value(info.path);
            notes.append(info);
        }
    }
    return notes;
}

QList<NoteInfo> VaultIndex::shownIn(const QString &folder) const
{
    QList<NoteInfo> notes = notesIn(folder);
    notes.removeIf([this](const NoteInfo &note) { return isHidden(note.path); });
    return notes;
}

QList<NoteInfo> VaultIndex::listedIn(const QString &folder) const
{
    QList<NoteInfo> notes = shownIn(folder);
    if (!folder.isEmpty())
        notes.removeIf([&folder](const NoteInfo &note) { return folderOf(note.path) != folder; });
    return notes;
}

QHash<QString, int> VaultIndex::noteCounts() const
{
    QSqlQuery query(u"SELECT path FROM notes"_s, QSqlDatabase::database(m_connection));
    QHash<QString, int> counts;
    while (query.next()) {
        const QString path = query.value(0).toString();
        if (isHidden(path))
            continue;
        if (const QString folder = folderOf(path); !folder.isEmpty())
            ++counts[folder];
    }
    return counts;
}

int VaultIndex::noteCount() const
{
    if (!m_hidden.isEmpty()) {
        QSqlQuery query(u"SELECT path FROM notes"_s, QSqlDatabase::database(m_connection));
        int count = 0;
        while (query.next())
            count += isHidden(query.value(0).toString()) ? 0 : 1;
        return count;
    }
    QSqlQuery query(u"SELECT count(*) FROM notes"_s, QSqlDatabase::database(m_connection));
    return query.next() ? query.value(0).toInt() : 0;
}

QList<SearchHit> VaultIndex::search(const QString &query, int limit) const
{
    return search(parseSearch(query, QDate::currentDate(), propertyKeys()), limit);
}

QStringList VaultIndex::propertyKeys() const
{
    QSqlQuery query(u"SELECT DISTINCT key FROM properties ORDER BY key COLLATE NOCASE"_s,
                    QSqlDatabase::database(m_connection));
    QStringList keys;
    while (query.next()) {
        const QString key = query.value(0).toString();
        if (!keys.contains(key, Qt::CaseInsensitive))
            keys.append(key);
    }
    return keys;
}

QHash<QString, QStringList> VaultIndex::propertyValues(const QString &key) const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT path, value FROM properties WHERE key = ? ORDER BY rowid"_s);
    query.addBindValue(key);
    QHash<QString, QStringList> values;
    if (exec(query, "property values")) {
        while (query.next())
            values[query.value(0).toString()].append(query.value(1).toString());
    }
    return values;
}

namespace {

/// A term's words for FTS5, quoted, the last matched at the start of a word.
QString ftsPhrase(const QString &words)
{
    QString quoted = words;
    quoted.replace(u'"', u"\"\""_s);
    return u'"' + quoted + u"\"*"_s;
}

} // namespace

QList<SearchHit> VaultIndex::search(const SearchQuery &query, int limit) const
{
    if (query.isEmpty())
        return {};
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    // What the terms need, read once: the notes with each one's words, and each key's values.
    QHash<QString, QSet<QString>> withWords;
    QHash<QString, QHash<QString, QStringList>> keyed;
    // For has:, what each note links to that is no note: "attachment", its kind and its ending.
    QHash<QString, QSet<QString>> attached;
    bool attachedRead = false;
    QStringList ranked;
    for (const QList<SearchTerm> &group : query.groups) {
        for (const SearchTerm &term : group) {
            if (term.kind == SearchTerm::Kind::Words && !withWords.contains(term.value)) {
                QSqlQuery fts(db);
                fts.prepare(u"SELECT path FROM notes_fts WHERE notes_fts MATCH ?"_s);
                fts.addBindValue(ftsPhrase(term.value));
                QSet<QString> &paths = withWords[term.value];
                if (exec(fts, "search words")) {
                    while (fts.next())
                        paths.insert(fts.value(0).toString());
                }
            }
            if (term.kind == SearchTerm::Kind::Words && !term.negated)
                ranked.append(ftsPhrase(term.value));
            const QString key = term.kind == SearchTerm::Kind::Key   ? term.key.toLower()
                                : term.kind == SearchTerm::Kind::Due ? u"due"_s
                                                                     : QString();
            if (!key.isEmpty() && !keyed.contains(key))
                keyed.insert(key, propertyValues(key));
            if (term.kind == SearchTerm::Kind::Has && !std::exchange(attachedRead, true)) {
                QSqlQuery links(db);
                links.prepare(u"SELECT source, target FROM links WHERE target != ''"_s);
                if (exec(links, "search attachments")) {
                    while (links.next()) {
                        const QString target = links.value(1).toString();
                        if (Vault::isListed(target))
                            continue;
                        QSet<QString> &kinds = attached[links.value(0).toString()];
                        kinds.insert(u"attachment"_s);
                        kinds.insert(Vault::attachmentKindByName(target));
                        const QString suffix = QFileInfo(target).suffix().toLower();
                        if (!suffix.isEmpty())
                            kinds.insert(u'.' + suffix);
                    }
                }
            }
        }
    }
    const auto matches = [&](const NoteInfo &note, const SearchTerm &term) {
        bool found = false;
        switch (term.kind) {
        case SearchTerm::Kind::Words:
            found = withWords.value(term.value).contains(note.path);
            break;
        case SearchTerm::Kind::Tag: found = hasTag(note.tags, term.value); break;
        case SearchTerm::Kind::In:
            found = note.path.startsWith(QDir::cleanPath(term.value) + u'/', Qt::CaseInsensitive);
            break;
        case SearchTerm::Kind::Type:
            found = note.type.compare(term.value, Qt::CaseInsensitive) == 0;
            break;
        case SearchTerm::Kind::Title:
            found = startsAWord(note.title, term.value) ||
                    std::ranges::any_of(note.aliases, [&term](const QString &alias) {
                        return startsAWord(alias, term.value);
                    });
            break;
        case SearchTerm::Kind::Created: {
            QDate day = QDate::fromString(note.created.trimmed().left(10), Qt::ISODate);
            if (!day.isValid())
                day = QDateTime::fromMSecsSinceEpoch(note.modified / 1000000).date();
            found = term.takes(day);
            break;
        }
        case SearchTerm::Kind::Due:
            for (const QString &due : keyed.value(u"due"_s).value(note.path))
                found = found || term.takes(QDate::fromString(due.trimmed().left(10), Qt::ISODate));
            break;
        case SearchTerm::Kind::Key:
            for (const QString &value : keyed.value(term.key.toLower()).value(note.path))
                found = found || value.compare(term.value, Qt::CaseInsensitive) == 0;
            break;
        case SearchTerm::Kind::Has: found = attached.value(note.path).contains(term.value); break;
        case SearchTerm::Kind::Is:
        case SearchTerm::Kind::Priority:
            // A to-do's state and priority; no note has them.
            break;
        }
        return found != term.negated;
    };
    QList<NoteInfo> found = shownIn({});
    found.removeIf([&](const NoteInfo &note) {
        return !std::ranges::all_of(query.groups, [&](const QList<SearchTerm> &group) {
            return std::ranges::any_of(group,
                                       [&](const SearchTerm &term) { return matches(note, term); });
        });
    });

    // Best matches first, by how well their words match, then the rest by title; or as asked.
    QHash<QString, qint64> rank;
    QHash<QString, QString> snippets;
    if (!ranked.isEmpty()) {
        QSqlQuery best(db);
        best.prepare(u"SELECT path, snippet(notes_fts, 4, '<mark>', '</mark>', '...', 12) FROM "
                     u"notes_fts WHERE notes_fts MATCH ? "
                     u"ORDER BY bm25(notes_fts, 0.0, 10.0, 5.0, 3.0, 1.0)"_s);
        best.addBindValue(ranked.join(u" OR "_s));
        if (exec(best, "search rank")) {
            while (best.next()) {
                const QString path = best.value(0).toString();
                rank.insert(path, rank.size());
                snippets.insert(path, best.value(1).toString());
            }
        }
    }
    static constexpr qint64 kLast = std::numeric_limits<qint64>::max();
    // In order of `keyOf`, a note's key worked out once rather than at each of a sort's many
    // compares, and by title where keys are the same.
    const auto orderBy = [&found](const std::function<qint64(const NoteInfo &)> &keyOf) {
        QList<std::pair<qint64, qsizetype>> order;
        order.reserve(found.size());
        for (qsizetype i = 0; i < found.size(); ++i)
            order.append({keyOf(found.at(i)), i});
        std::ranges::stable_sort(order, [&found](const auto &a, const auto &b) {
            if (a.first != b.first)
                return a.first < b.first;
            return naturalCompare(found.at(a.second).title, found.at(b.second).title) < 0;
        });
        QList<NoteInfo> sorted;
        sorted.reserve(found.size());
        for (const auto &[key, i] : std::as_const(order))
            sorted.append(std::move(found[i]));
        found = std::move(sorted);
    };
    if (query.sort == u"created") {
        sortNotes(found, u"title"_s);
        sortNotes(found, u"created"_s);
    } else if (query.sort == u"due") {
        const QHash<QString, QStringList> dues =
            keyed.contains(u"due"_s) ? keyed.value(u"due"_s) : propertyValues(u"due"_s);
        // Soonest first, those with none after.
        orderBy([&dues](const NoteInfo &note) {
            const QDate due =
                QDate::fromString(dues.value(note.path).value(0).trimmed().left(10), Qt::ISODate);
            return due.isValid() ? due.toJulianDay() : kLast;
        });
    } else if (query.sort == u"title" || rank.isEmpty()) {
        sortNotes(found, u"title"_s);
    } else {
        orderBy([&rank](const NoteInfo &note) { return rank.value(note.path, kLast); });
    }
    QList<SearchHit> hits;
    for (const NoteInfo &note : std::as_const(found)) {
        if (hits.size() >= limit)
            break;
        hits.append({note.path, note.title, snippets.value(note.path), note.modified, note.type});
    }
    return hits;
}

namespace {

QList<NoteLink> linksFrom(QSqlQuery &query)
{
    QList<NoteLink> links;
    if (!exec(query, "links"))
        return links;
    while (query.next())
        links.append({query.value(0).toString(), query.value(1).toString(),
                      query.value(2).toString(), query.value(3).toString(),
                      query.value(4).toInt()});
    return links;
}

} // namespace

QList<NoteLink> VaultIndex::linksFrom(const QString &path) const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT source, raw, target, kind, line FROM links WHERE source = ? "
                  u"ORDER BY line, rowid"_s);
    query.addBindValue(path);
    return jot::linksFrom(query);
}

QList<NoteLink> VaultIndex::backlinks(const QString &path) const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT source, raw, target, kind, line FROM links WHERE target = ? AND "
                  u"source != ? ORDER BY source, line"_s);
    query.addBindValue(path);
    query.addBindValue(path);
    return jot::linksFrom(query);
}

QStringList VaultIndex::sourcesLinkingInto(const QString &folder) const
{
    // A prefix compare rather than LIKE, which would read % and _ in a folder's name.
    const QString prefix = folder + u'/';
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT DISTINCT source FROM links WHERE substr(target, 1, ?) = ?"_s);
    query.addBindValue(prefix.size());
    query.addBindValue(prefix);
    QStringList sources;
    if (query.exec()) {
        while (query.next())
            sources.append(query.value(0).toString());
    }
    return sources;
}

QStringList VaultIndex::unlinkedAttachments() const
{
    QSet<QString> linked;
    QSqlQuery query(u"SELECT DISTINCT target FROM links WHERE target IS NOT NULL"_s,
                    QSqlDatabase::database(m_connection));
    while (query.next())
        linked.insert(query.value(0).toString());
    // A front matter value, such as an image property's, links to what it names too.
    const QSqlDatabase db = QSqlDatabase::database(m_connection);
    const Resolver resolver(m_vault, db);
    // Written bare, or as a link: [[face.png]] or ![](face.png).
    static const QRegularExpression wrapped(
        uR"(^!?(?:\[\[([^|\]]+)[^\]]*\]\]|\[[^\]]*\]\(<?([^)>]+)>?\))$)"_s);
    QSqlQuery properties(u"SELECT path, value FROM properties WHERE value LIKE '%.%'"_s, db);
    while (properties.next()) {
        QString value = properties.value(1).toString().trimmed();
        if (const QRegularExpressionMatch m = wrapped.match(value); m.hasMatch())
            value = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
        const QString target = resolver.resolve(value, properties.value(0).toString());
        if (!target.isEmpty())
            linked.insert(target);
    }
    // What the index holds as a note is never an attachment, whatever folder it is in.
    QSet<QString> notes;
    QSqlQuery listed(u"SELECT path FROM notes"_s, db);
    while (listed.next())
        notes.insert(listed.value(0).toString());
    const VaultIgnore ignore(m_vault);
    QStringList found;
    QDirIterator folders(m_vault.root(), QDir::Dirs | QDir::NoDotAndDotDot,
                         QDirIterator::Subdirectories);
    while (folders.hasNext()) {
        const QString folder = m_vault.relative(folders.next());
        if (!folder.endsWith(u".assets"_s) || folder.startsWith(u'.') || folder.contains(u"/."_s) ||
            ignore.ignored(folder, true))
            continue;
        // Without its note beside it, an .assets folder is a notebook, as the sidebar shows it.
        if (!QFileInfo(m_vault.absolute(folder.chopped(7) + u".md"_s)).isFile())
            continue;
        QDirIterator files(m_vault.absolute(folder), QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const QString file = m_vault.relative(files.next());
            if (!linked.contains(file) && !notes.contains(file) && !file.contains(u"/."_s))
                found.append(file);
        }
    }
    found.sort();
    return found;
}

QList<NoteLink> VaultIndex::unresolved() const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT source, raw, target, kind, line FROM links WHERE target IS NULL "
                  u"ORDER BY raw, source"_s);
    return jot::linksFrom(query);
}

QStringList VaultIndex::tags() const
{
    QSqlQuery query(u"SELECT path, tag FROM tags ORDER BY tag COLLATE NOCASE"_s,
                    QSqlDatabase::database(m_connection));
    QStringList tags;
    while (query.next()) {
        if (!isHidden(query.value(0).toString()))
            tags.append(query.value(1).toString());
    }
    tags.removeDuplicates();
    return tags;
}

QList<TagCount> VaultIndex::tagCounts() const
{
    // Case aside, as tags match: each tag and every tag above it, with the notes under it.
    QHash<QString, QString> spelled;
    QHash<QString, QSet<QString>> notes;
    QSqlQuery query(u"SELECT path, tag FROM tags ORDER BY rowid"_s,
                    QSqlDatabase::database(m_connection));
    while (query.next()) {
        const QString path = query.value(0).toString();
        const QString tag = query.value(1).toString();
        if (isHidden(path))
            continue;
        for (qsizetype slash = 0; slash >= 0;) {
            slash = tag.indexOf(u'/', slash + 1);
            const QString prefix = slash < 0 ? tag : tag.first(slash);
            const QString key = prefix.toCaseFolded();
            if (!spelled.contains(key))
                spelled.insert(key, prefix);
            notes[key].insert(path);
        }
    }
    QList<TagCount> counts;
    for (auto it = spelled.cbegin(); it != spelled.cend(); ++it)
        counts.append({it.value(), int(notes.value(it.key()).size())});
    std::ranges::sort(counts, [](const TagCount &a, const TagCount &b) {
        const QStringList left = a.tag.split(u'/');
        const QStringList right = b.tag.split(u'/');
        for (qsizetype i = 0; i < std::min(left.size(), right.size()); ++i) {
            if (const int order = naturalCompare(left.at(i), right.at(i)); order != 0)
                return order < 0;
        }
        return left.size() < right.size();
    });
    return counts;
}

QStringList VaultIndex::tagged(const QString &tag) const
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(u"SELECT DISTINCT path FROM tags WHERE tag = ? OR tag LIKE ? ESCAPE '\\' "
                  u"ORDER BY path"_s);
    query.addBindValue(tag);
    query.addBindValue(likeEscaped(tag) + u"/%"_s);
    QStringList paths;
    if (exec(query, "tagged")) {
        while (query.next()) {
            if (const QString path = query.value(0).toString(); !isHidden(path))
                paths.append(path);
        }
    }
    return paths;
}

QList<NoteTask> VaultIndex::openTasks() const
{
    QSqlQuery query(
        u"SELECT path, line, done, text FROM tasks WHERE done = 0 ORDER BY path, line"_s,
        QSqlDatabase::database(m_connection));
    QList<NoteTask> tasks;
    while (query.next()) {
        if (isHidden(query.value(0).toString()))
            continue;
        const QString text = query.value(3).toString();
        tasks.append({query.value(0).toString(), query.value(1).toInt(),
                      query.value(2).toInt() == 1, text, readTaskLine(text),
                      query.value(2).toInt() == 2});
    }
    return tasks;
}

QList<NoteTask> VaultIndex::openTasksIn(const QString &path) const
{
    QList<NoteTask> tasks;
    if (isHidden(path))
        return tasks;
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(
        u"SELECT path, line, done, text FROM tasks WHERE done = 0 AND path = ? ORDER BY line"_s);
    query.addBindValue(path);
    if (!query.exec())
        return tasks;
    while (query.next()) {
        const QString text = query.value(3).toString();
        tasks.append({query.value(0).toString(), query.value(1).toInt(),
                      query.value(2).toInt() == 1, text, readTaskLine(text),
                      query.value(2).toInt() == 2});
    }
    return tasks;
}

QList<NoteTask> VaultIndex::doneTasks() const
{
    QSqlQuery query(
        u"SELECT path, line, done, text FROM tasks WHERE done != 0 ORDER BY path, line"_s,
        QSqlDatabase::database(m_connection));
    QList<NoteTask> tasks;
    while (query.next()) {
        if (isHidden(query.value(0).toString()))
            continue;
        const QString text = query.value(3).toString();
        tasks.append({query.value(0).toString(), query.value(1).toInt(),
                      query.value(2).toInt() == 1, text, readTaskLine(text),
                      query.value(2).toInt() == 2});
    }
    return tasks;
}

} // namespace jot
