#include "VaultCommands.h"

#include "jot/Fuzzy.h"
#include "jot/JoplinExport.h"
#include "jot/JoplinImport.h"
#include "jot/Layout.h"
#include "jot/NoteHistory.h"
#include "jot/NoteScan.h"
#include "jot/QuickAdd.h"
#include "jot/Rename.h"
#include "jot/SearchQuery.h"
#include "jot/Secrets.h"
#include "jot/Settings.h"
#include "jot/Sync.h"
#include "jot/TaskLine.h"
#include "jot/Templates.h"
#include "jot/ToDos.h"
#include "jot/TodoistImport.h"
#include "jot/VaultTrash.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSysInfo>
#include <QUrl>

#include <algorithm>
#include <limits>

using namespace Qt::StringLiterals;

namespace jot::cli {

namespace {

QString when(qint64 modified)
{
    return QDateTime::fromMSecsSinceEpoch(modified / 1000000).toString(u"yyyy-MM-dd HH:mm"_s);
}

void print(QTextStream &out, const QJsonValue &value)
{
    out << (value.isArray() ? QJsonDocument(value.toArray()) : QJsonDocument(value.toObject()))
               .toJson(QJsonDocument::Indented);
}

/// A notebook named on the command line, if it is one inside the vault.
bool insideVault(const QString &notebook)
{
    const QString clean = QDir::cleanPath(notebook);
    return notebook.isEmpty() ||
           (clean != u".." && !clean.startsWith(u"../"_s) && !QDir::isAbsolutePath(clean));
}

} // namespace

VaultCommands::VaultCommands(const Vault &vault, VaultIndex &index, QTextStream &out,
                             QTextStream &err)
    : m_vault(vault), m_index(index), m_out(out), m_err(err)
{
    // What the vault hides stays out of what these list, as it does in the app.
    if (const std::optional<Layout> layout = Layout::read(vault))
        m_index.setHidden(layout->hidden());
}

int VaultCommands::status(const QString &indexPath, bool json)
{
    const QList<NoteInfo> notes = m_index.shownIn({});
    const int notebooks = int(std::ranges::count_if(m_vault.entries(), [this](const VaultEntry &e) {
        return e.folder && !m_index.isHidden(e.path);
    }));
    const int tasks = int(m_index.openTasks().size());
    if (json) {
        print(m_out, QJsonObject{{u"vault"_s, m_vault.root()},
                                 {u"writable"_s, m_vault.writable()},
                                 {u"notes"_s, int(notes.size())},
                                 {u"notebooks"_s, notebooks},
                                 {u"tags"_s, int(m_index.tags().size())},
                                 {u"openTasks"_s, tasks},
                                 {u"index"_s, indexPath}});
        return 0;
    }
    const auto row = [this](const QString &label, const QString &value) {
        m_out << m_paint.bold(label.leftJustified(12)) << value << "\n";
    };
    row(tr("Vault"), m_vault.root() + (m_vault.writable() ? QString() : tr(" (read only)")));
    row(tr("Notes"),
        (notes.size() == 1 ? tr("1 note") : tr("%1 notes").arg(notes.size())) +
            (notebooks == 1 ? tr(" in 1 notebook") : tr(" in %1 notebooks").arg(notebooks)));
    row(tr("Tags"), QString::number(m_index.tags().size()));
    row(tr("To-dos"), tasks == 1 ? tr("1 open") : tr("%1 open").arg(tasks));
    row(tr("Index"), indexPath);
    return 0;
}

int VaultCommands::list(const QString &notebook, const QString &order, bool json)
{
    if (!order.isEmpty() && !Settings::isNoteSort(order)) {
        m_err << tr("usage: jot ls [notebook] [--order [-]updated|created|title]") << "\n";
        return 2;
    }
    if (!insideVault(notebook)) {
        m_err << tr("jot: %1 is not a notebook in this vault").arg(notebook) << "\n";
        return 2;
    }
    if (!notebook.isEmpty() && !QFileInfo(m_vault.absolute(notebook)).isDir()) {
        m_err << tr("jot: no notebook called %1").arg(notebook) << "\n";
        return 1;
    }
    QList<NoteInfo> notes = m_index.listedIn(notebook);
    // Without the favorites when the layout cannot be read, which is said once.
    QString error;
    const std::optional<Layout> layout = Layout::read(m_vault, &error);
    if (!layout)
        m_err << tr("jot: %1").arg(error) << "\n";
    const QStringList favorites = layout ? layout->favorites() : QStringList();
    sortNotes(notes, order.isEmpty() ? u"updated"_s : order);
    if (json) {
        QJsonArray array;
        for (const NoteInfo &note : std::as_const(notes))
            array.append(QJsonObject{{u"path"_s, note.path},
                                     {u"title"_s, note.title},
                                     {u"tags"_s, QJsonArray::fromStringList(note.tags)},
                                     {u"modified"_s, when(note.modified)},
                                     {u"favorite"_s, favorites.contains(note.path)}});
        print(m_out, array);
        return 0;
    }
    for (const NoteInfo &note : std::as_const(notes))
        m_out << m_paint.dim(when(note.modified)) << "  " << m_paint.bold(note.title) << "  "
              << m_paint.dim(note.path) << "\n";
    return 0;
}

std::optional<SearchQuery> VaultCommands::readSearch(const QString &text, const QDate &today) const
{
    const SearchQuery query = parseSearch(text, today, m_index.propertyKeys());
    for (const SearchProblem &problem : query.problems)
        m_err << tr("jot: %1: %2").arg(text.mid(problem.start, problem.length), problem.message)
              << "\n";
    if (!query.problems.isEmpty())
        return std::nullopt;
    return query;
}

int VaultCommands::search(const QString &query, bool json, int limit)
{
    if (query.trimmed().isEmpty()) {
        m_err << tr("usage: jot search <words> [OR, NOT or -] [tag:, in:, title:, type:, created:, "
                    "due:, any front matter key] [sort:title|created|due] [--limit N]")
              << "\n";
        return 2;
    }
    const std::optional<SearchQuery> parsed = readSearch(query, QDate::currentDate());
    if (!parsed)
        return 2;
    if (limit < 1) {
        m_err << tr("jot: --limit takes a number of notes, 1 or more") << "\n";
        return 2;
    }
    // One more than is listed, to tell whether there were more.
    QList<SearchHit> hits =
        m_index.search(*parsed, limit < std::numeric_limits<int>::max() ? limit + 1 : limit);
    if (hits.size() > limit) {
        hits.resize(limit);
        m_err << tr("jot: only the first %1 notes are listed; narrow the search, or raise --limit")
                     .arg(limit)
              << "\n";
    }
    if (json) {
        QJsonArray array;
        for (const SearchHit &hit : hits) {
            QString snippet = hit.snippet;
            snippet.remove(u"<mark>"_s).remove(u"</mark>"_s);
            array.append(QJsonObject{
                {u"path"_s, hit.path}, {u"title"_s, hit.title}, {u"snippet"_s, snippet}});
        }
        print(m_out, array);
        return 0;
    }
    static const QRegularExpression mark(u"<mark>(.*?)</mark>"_s);
    for (const SearchHit &hit : hits) {
        m_out << m_paint.bold(hit.title) << "  " << m_paint.dim(hit.path) << "\n";
        if (hit.snippet.isEmpty())
            continue;
        QString snippet = hit.snippet.simplified();
        QString shown;
        qsizetype from = 0;
        for (const QRegularExpressionMatch &m : mark.globalMatch(snippet)) {
            shown += snippet.mid(from, m.capturedStart() - from) + m_paint.accent(m.captured(1));
            from = m.capturedEnd();
        }
        m_out << "    " << shown + snippet.mid(from) << "\n";
    }
    if (hits.isEmpty())
        m_err << tr("Nothing matches.") << "\n";
    return 0;
}

int VaultCommands::create(const QString &title, const QString &notebook, const QString &body,
                          bool json)
{
    if (title.trimmed().isEmpty()) {
        m_err << tr("usage: jot new <title> [--notebook name]") << "\n";
        return 2;
    }
    if (!insideVault(notebook)) {
        m_err << tr("jot: %1 is not a notebook in this vault").arg(notebook) << "\n";
        return 2;
    }
    QString error;
    const std::optional<QString> path =
        m_vault.createNote(notebook, title.trimmed(), QDateTime::currentDateTimeUtc(), &error);
    if (!path) {
        m_err << tr("jot: could not make the note: %1").arg(error) << "\n";
        return 1;
    }
    if (!body.isEmpty()) {
        // Read back, so the front matter it was made with stays above the body.
        const std::optional<QString> made = notefile::read(m_vault.absolute(*path), &error);
        if (!made) {
            m_err << tr("jot: could not read the note: %1").arg(error) << "\n";
            return 1;
        }
        const QString text = *made + (body.endsWith(u'\n') ? body : body + u'\n');
        if (!notefile::write(m_vault.absolute(*path), text, &error)) {
            m_err << tr("jot: could not write the note: %1").arg(error) << "\n";
            return 1;
        }
    }
    m_index.update({*path});
    if (json)
        print(m_out, QJsonObject{{u"path"_s, *path}, {u"file"_s, m_vault.absolute(*path)}});
    else
        m_out << *path << "\n";
    return 0;
}

int VaultCommands::changeTask(const QString &action, const QString &which, const QString &words,
                              bool json)
{
    static const QStringList actions = {u"tick"_s, u"untick"_s, u"cancel"_s, u"retitle"_s, u"rm"_s};
    // Words past the first are only retitle's; elsewhere they are a to-do's words left unquoted.
    if (!actions.contains(action) || which.trimmed().isEmpty() ||
        (action == u"retitle") == words.trimmed().isEmpty()) {
        m_err << tr("usage: jot todo tick|untick|cancel|rm <path:line or words>\n"
                    "       jot todo retitle <path:line or words> <new words>")
              << "\n";
        return 2;
    }
    if (!m_vault.writable()) {
        m_err << tr("jot: this vault is from a newer Jot, so this one only reads it") << "\n";
        return 1;
    }
    // A place as path:line, else the one to-do whose title holds the words; a ticked one for
    // untick, an open one for the rest.
    QString path;
    int line = 0;
    QString text;
    static const QRegularExpression place(uR"(^(.+):(\d+)$)"_s);
    const QRegularExpressionMatch m = place.match(which.trimmed());
    const QString named = m.hasMatch() ? QDir::cleanPath(m.captured(1)) : QString();
    if (m.hasMatch() && QFileInfo(m_vault.absolute(named)).isFile()) {
        if (!insideVault(named) || !Vault::isListed(named) || named.startsWith(u'.') ||
            named.contains(u"/."_s)) {
            m_err << tr("jot: %1 is not a note in the vault").arg(m.captured(1)) << "\n";
            return 1;
        }
        path = named;
        line = m.captured(2).toInt();
    } else {
        const auto says = [&which](const ToDo &each) {
            return each.title.contains(which.trimmed(), Qt::CaseInsensitive);
        };
        QList<ToDo> found;
        // Open ones for all but untick; ticked ones for untick, and cancelled ones for cancel,
        // which opens them again.
        if (action != u"untick") {
            for (const ToDo &each : gatherToDos(m_index, false)) {
                if (says(each))
                    found.append(each);
            }
        }
        if (action == u"untick" || action == u"cancel") {
            for (const ToDo &each : gatherToDos(m_index, true)) {
                if (says(each) && (action == u"untick" ? !each.cancelled : each.cancelled))
                    found.append(each);
            }
        }
        if (found.size() != 1) {
            m_err << (found.isEmpty() ? tr("jot: no to-do says %1").arg(which)
                                      : tr("jot: %1 to-dos say %2; give one as path:line, as "
                                           "jot todos --json lists them")
                                            .arg(found.size())
                                            .arg(which))
                  << "\n";
            return 1;
        }
        path = found.first().path;
        line = found.first().line;
        text = found.first().text;
    }
    QString error;
    const QString file = m_vault.absolute(path);
    const std::optional<QString> note = notefile::read(file, &error);
    if (!note) {
        m_err << tr("jot: could not read %1: %2").arg(path, error) << "\n";
        return 1;
    }
    const QDate today = QDate::currentDate();
    std::optional<QString> changed;
    if (action == u"tick" || action == u"untick")
        changed = setTaskDone(*note, line, action == u"tick", text, today);
    else if (action == u"cancel")
        changed = setTaskCancelled(*note, line, text, today);
    else if (action == u"retitle")
        changed = setTaskText(*note, line, text, words.trimmed());
    else
        changed = removeTask(*note, line, text);
    if (!changed) {
        m_err << tr("jot: no to-do on line %1 of %2").arg(line).arg(path) << "\n";
        return 1;
    }
    if (!notefile::write(file, *changed, &error)) {
        m_err << tr("jot: could not change %1: %2").arg(path, error) << "\n";
        return 1;
    }
    m_index.update({path});
    if (json)
        print(m_out, QJsonObject{{u"path"_s, path}, {u"line"_s, line}, {u"action"_s, action}});
    else
        m_out << path << ":" << line << "\n";
    return 0;
}

int VaultCommands::remove(const QString &name, bool json)
{
    if (!m_vault.writable()) {
        m_err << tr("jot: this vault is from a newer Jot, so this one only reads it") << "\n";
        return 1;
    }
    const QString folder = QDir::cleanPath(name.trimmed());
    const bool notebook = !folder.isEmpty() && !folder.startsWith(u'.') &&
                          QFileInfo(m_vault.absolute(folder)).isDir();
    // Exactly, as a near name may not be the one meant.
    const QString path = notebook ? folder : findExactly(name);
    if (path.isEmpty() || path == u".") {
        m_err << tr("jot: no note or notebook called exactly %1").arg(name) << "\n";
        return 1;
    }
    QString error;
    QString location;
    // Attachments another note links into stay, as in the app.
    QStringList sharing =
        notebook ? QStringList() : m_index.sourcesLinkingInto(Vault::assetsFolderFor(path));
    sharing.removeAll(path);
    const bool moved = notebook ? m_vault.trashFolder(path, &error, &location)
                                : m_vault.trashNote(path, &error, !sharing.isEmpty(), &location);
    if (!moved) {
        m_err << tr("jot: could not move %1 to the trash: %2").arg(path, error) << "\n";
        return 1;
    }
    m_index.refresh();
    if (json)
        print(m_out, QJsonObject{{u"path"_s, path}, {u"trash"_s, location}});
    else
        m_out << tr("%1 is in the trash; jot trash restore brings it back").arg(path) << "\n";
    return 0;
}

int VaultCommands::listTrash(const QString &query, bool json)
{
    const VaultTrash trash(m_vault);
    QList<TrashedNote> notes = trash.list();
    if (!query.trimmed().isEmpty()) {
        VaultTrash::readText(notes);
        notes = VaultTrash::matching(notes, query);
    }
    if (json) {
        QJsonArray array;
        for (const TrashedNote &note : std::as_const(notes))
            array.append(QJsonObject{{u"path"_s, note.path},
                                     {u"deleted"_s, note.deleted.toString(Qt::ISODate)},
                                     {u"location"_s, note.location}});
        print(m_out, array);
        return 0;
    }
    for (const TrashedNote &note : std::as_const(notes))
        m_out << m_paint.dim(QLocale().toString(note.deleted, QLocale::ShortFormat)) << "  "
              << note.path << "\n";
    if (notes.isEmpty())
        m_err << (query.trimmed().isEmpty() ? tr("The trash is empty.") : tr("Nothing matches."))
              << "\n";
    return 0;
}

int VaultCommands::restoreFromTrash(const QString &which, bool json)
{
    if (which.trimmed().isEmpty()) {
        m_err << tr("usage: jot trash restore <path or words>") << "\n";
        return 2;
    }
    const VaultTrash trash(m_vault);
    QList<TrashedNote> notes = trash.list();
    QList<TrashedNote> found;
    for (const TrashedNote &note : std::as_const(notes)) {
        if (note.path == which.trimmed() || note.path == which.trimmed() + u".md"_s)
            found.append(note);
    }
    if (found.isEmpty()) {
        VaultTrash::readText(notes);
        found = VaultTrash::matching(notes, which);
    }
    if (found.size() != 1) {
        m_err << (found.isEmpty() ? tr("jot: nothing in the trash says %1").arg(which)
                                  : tr("jot: %1 notes in the trash say %2; give its path, as jot "
                                       "trash lists them")
                                        .arg(found.size())
                                        .arg(which))
              << "\n";
        return 1;
    }
    QString error;
    const std::optional<QString> path = trash.restore(found.first(), &error);
    if (!path) {
        m_err << tr("jot: could not bring %1 back: %2").arg(found.first().path, error) << "\n";
        return 1;
    }
    if (!error.isEmpty())
        m_err << tr("jot: %1").arg(error) << "\n";
    m_index.update({*path});
    if (json)
        print(m_out, QJsonObject{{u"path"_s, *path}});
    else
        m_out << *path << "\n";
    return 0;
}

int VaultCommands::history(const QString &name, int version, bool restore, bool json)
{
    // Putting a version back writes, so only a note named exactly.
    const QString path = restore ? findExactly(name) : find(name);
    if (path.isEmpty()) {
        m_err << tr("jot: no note called %1").arg(name) << "\n";
        return 1;
    }
    const NoteHistory history(m_vault);
    const QList<NoteHistory::Version> versions = history.versions(path);
    if (version <= 0) {
        if (json) {
            QJsonArray array;
            for (qsizetype i = 0; i < versions.size(); ++i)
                array.append(
                    QJsonObject{{u"version"_s, int(i + 1)},
                                {u"written"_s, versions.at(i).written.toString(Qt::ISODate)},
                                {u"path"_s, versions.at(i).path}});
            print(m_out, array);
            return 0;
        }
        for (qsizetype i = 0; i < versions.size(); ++i)
            m_out << (i + 1) << "  "
                  << QLocale().toString(versions.at(i).written, QLocale::ShortFormat) << "\n";
        if (versions.isEmpty())
            m_err << tr("%1 has no past versions yet.").arg(path) << "\n";
        return 0;
    }
    if (version > versions.size()) {
        m_err << tr("jot: %1 has %n past versions", "", int(versions.size())).arg(path) << "\n";
        return 1;
    }
    QString error;
    const std::optional<QString> text =
        notefile::read(m_vault.absolute(versions.at(version - 1).path), &error);
    if (!text) {
        m_err << tr("jot: could not read that version: %1").arg(error) << "\n";
        return 1;
    }
    if (!restore) {
        m_out << *text;
        return 0;
    }
    if (!m_vault.writable()) {
        m_err << tr("jot: this vault is from a newer Jot, so this one only reads it") << "\n";
        return 1;
    }
    // What it says now is kept as a version first, so putting this one back can be undone.
    const QString file = m_vault.absolute(path);
    const std::optional<QString> now = notefile::read(file, &error);
    if (!now || !history.keep(path, *now, QDateTime::currentDateTime(), &error) ||
        !notefile::write(file, *text, &error)) {
        m_err << tr("jot: could not put that version back: %1").arg(error) << "\n";
        return 1;
    }
    m_index.update({path});
    if (json)
        print(m_out, QJsonObject{{u"path"_s, path}, {u"version"_s, version}});
    else
        m_out << tr("%1 is back as it was in version %2").arg(path).arg(version) << "\n";
    return 0;
}

int VaultCommands::addTask(const QString &typed, bool json)
{
    const QuickTask task = readQuickTask(typed, QDateTime::currentDateTime());
    if (task.title.isEmpty()) {
        m_err << tr("usage: jot add <to-do, with a day, time, repeat, @labels and #tags>") << "\n";
        return 2;
    }
    if (!m_vault.writable()) {
        m_err << tr("jot: this vault is from a newer Jot, so this one only reads it") << "\n";
        return 1;
    }
    const QString path = inboxPath(m_vault);
    QString error;
    const QString file = m_vault.absolute(path);
    QString note;
    if (QFileInfo::exists(file)) {
        const std::optional<QString> read = notefile::read(file, &error);
        if (!read) {
            m_err << tr("jot: could not read %1: %2").arg(path, error) << "\n";
            return 1;
        }
        note = *read;
    }
    if (!QDir().mkpath(QFileInfo(file).path()) ||
        !notefile::write(file, withTaskAdded(note, task.line), &error)) {
        m_err << tr("jot: could not add to %1: %2").arg(path, error) << "\n";
        return 1;
    }
    m_index.update({path});
    if (json)
        print(m_out, QJsonObject{{u"path"_s, path},
                                 {u"line"_s, task.line},
                                 {u"title"_s, task.title},
                                 {u"due"_s, task.due},
                                 {u"repeat"_s, task.repeat}});
    else
        m_out << path << ": - [ ] " << task.line << "\n";
    return 0;
}

QString VaultCommands::find(const QString &name) const
{
    if (name.isEmpty())
        return {};
    // A path or a name as a link would write it; else the closest title.
    const QString linked = m_index.resolve(name, {});
    if (Vault::isListed(linked))
        return linked;
    QString best;
    int bestScore = 0;
    for (const NoteInfo &note : m_index.notesIn({})) {
        for (const QString &candidate : QStringList{note.title} + note.aliases) {
            const std::optional<int> score = fuzzyScore(name, candidate);
            if (score && (best.isEmpty() || *score > bestScore)) {
                best = note.path;
                bestScore = *score;
            }
        }
    }
    return best;
}

QString VaultCommands::findExactly(const QString &name) const
{
    // Its path, with or without .md.
    const QString clean = QDir::cleanPath(name.trimmed());
    if (insideVault(clean) && !clean.startsWith(u'.')) {
        for (const QString &path : {clean, clean + u".md"_s}) {
            if (Vault::isListed(path) && QFileInfo(m_vault.absolute(path)).isFile())
                return path;
        }
    }
    // Else its title, file name or an alias, when only one note has it.
    QString found;
    for (const NoteInfo &note : m_index.notesIn({})) {
        const QStringList names =
            QStringList{note.title, Vault::titleFromPath(note.path)} + note.aliases;
        const bool named = std::ranges::any_of(names, [&name](const QString &each) {
            return each.compare(name.trimmed(), Qt::CaseInsensitive) == 0;
        });
        if (!named)
            continue;
        if (!found.isEmpty())
            return {};
        found = note.path;
    }
    return found;
}

int VaultCommands::daily(const QString &day, bool json)
{
    const QDateTime now = QDateTime::currentDateTime();
    const QString words = day.trimmed().toLower();
    QDate date = words.isEmpty() || words == u"today" ? now.date()
                 : words == u"yesterday"              ? now.date().addDays(-1)
                 : words == u"tomorrow"               ? now.date().addDays(1)
                                                      : QDate::fromString(words, Qt::ISODate);
    if (!date.isValid())
        date = QDate::fromString(dueNamedAlone(words, now).left(10), Qt::ISODate);
    if (!date.isValid()) {
        m_err << tr("jot: %1 is not a day").arg(day) << "\n";
        return 2;
    }
    const bool made = !QFileInfo::exists(m_vault.absolute(dailyNotePath(m_vault, date)));
    QString error;
    const std::optional<QString> path =
        makeDailyNote(m_vault, date, QDateTime(date, now.time()), &error);
    if (!path) {
        m_err << tr("jot: could not make the daily note: %1").arg(error) << "\n";
        return 1;
    }
    m_index.update({*path});
    if (json)
        print(m_out, QJsonObject{{u"path"_s, *path},
                                 {u"file"_s, m_vault.absolute(*path)},
                                 {u"made"_s, made}});
    else
        m_out << m_vault.absolute(*path) << "\n";
    return 0;
}

int VaultCommands::rename(const QString &name, const QString &title, bool json)
{
    const QString wanted = title.trimmed();
    if (name.trimmed().isEmpty() || Vault::fileNameFor(wanted).isEmpty() || wanted.contains(u'/')) {
        m_err << tr("usage: jot rename <note or notebook> <new name>") << "\n";
        return 2;
    }
    if (!m_vault.writable()) {
        m_err << tr("jot: this vault is from a newer Jot, so this one only reads it") << "\n";
        return 1;
    }
    QString error;
    // A notebook by its path, else a note by its path, title or alias.
    const QString folder = QDir::cleanPath(name.trimmed());
    if (QFileInfo(m_vault.absolute(folder)).isDir() && !folder.startsWith(u'.')) {
        // A name valid on every disk and sync service, as the app makes it.
        const QString base = Vault::fileNameFor(wanted);
        if (base.startsWith(u'.')) {
            m_err << tr("jot: a notebook's name cannot start with .") << "\n";
            return 2;
        }
        const QString parent = folder.contains(u'/') ? folder.section(u'/', 0, -2) : QString();
        const QString to = parent.isEmpty() ? base : parent + u'/' + base;
        const std::optional<QStringList> written =
            moveNotebook(m_vault, m_index, folder, to, &error);
        if (!written) {
            m_err << tr("jot: could not rename %1: %2").arg(folder, error) << "\n";
            return 1;
        }
        if (json)
            print(m_out, QJsonObject{{u"from"_s, folder},
                                     {u"to"_s, to},
                                     {u"rewritten"_s, QJsonArray::fromStringList(*written)}});
        else
            m_out << to << "\n";
        return 0;
    }
    // Exactly, as a rename rewrites links across the vault.
    const QString path = findExactly(name);
    if (path.isEmpty()) {
        m_err << tr("jot: no one note or notebook is called exactly %1; give its path").arg(name)
              << "\n";
        return 1;
    }
    if (Vault::isDataFile(path)) {
        m_err << tr("jot: %1 is a data file; rename it in the app").arg(path) << "\n";
        return 1;
    }
    const QString notebook = path.contains(u'/') ? path.section(u'/', 0, -2) : QString();
    QString to =
        (notebook.isEmpty() ? QString() : notebook + u'/') + Vault::fileNameFor(wanted) + u".md"_s;
    if (to != path && QFileInfo::exists(m_vault.absolute(to)))
        to = m_vault.freePathLike(path, notebook, wanted);
    QStringList written;
    if (to != path) {
        const std::optional<QStringList> moved = renameNote(m_vault, m_index, path, to, &error);
        if (!moved) {
            m_err << tr("jot: could not rename %1: %2").arg(path, error) << "\n";
            return 1;
        }
        written = *moved;
    }
    // The title key holds what the file name cannot; when the name can, it goes, as in the app.
    const std::optional<QString> text = notefile::read(m_vault.absolute(to), &error);
    const QString titled = text ? withTitleFor(*text, to, wanted) : QString();
    if (!text || (titled != *text && !notefile::write(m_vault.absolute(to), titled, &error))) {
        m_err << tr("jot: could not set the title of %1: %2").arg(to, error) << "\n";
        return 1;
    }
    if (titled != *text) {
        m_index.update({to});
        if (!written.contains(to))
            written.append(to);
    }
    if (json)
        print(m_out, QJsonObject{{u"from"_s, path},
                                 {u"to"_s, to},
                                 {u"rewritten"_s, QJsonArray::fromStringList(written)}});
    else
        m_out << to << "\n";
    return 0;
}

int VaultCommands::show(const QString &name)
{
    const QString path = find(name);
    if (path.isEmpty()) {
        m_err << tr("jot: no note called %1").arg(name) << "\n";
        return 1;
    }
    QString error;
    const std::optional<QString> text = notefile::read(m_vault.absolute(path), &error);
    if (!text) {
        m_err << tr("jot: could not read %1: %2").arg(path, error) << "\n";
        return 1;
    }
    m_out << *text;
    return 0;
}

int VaultCommands::listTasks(bool json, const QString &view, const QString &tag,
                             const QString &priority, const QString &query)
{
    const std::optional<ToDoView> shown = toDoView(view.isEmpty() ? u"all"_s : view);
    const int level = priorityOf(priority);
    const bool none = priority.compare(u"none"_s, Qt::CaseInsensitive) == 0;
    if (!shown || (!priority.isEmpty() && level == 0 && !none)) {
        m_err << tr("usage: jot todos [today|upcoming|anytime|all|done|cancelled|inbox] "
                    "[p1|p2|p3|p4|none] "
                    "[search] [--tag name]")
              << "\n";
        return 2;
    }
    const QDate today = QDate::currentDate();
    // Written with its mark or without: #calls or calls.
    const QString tagName = tag.startsWith(u'#') ? tag.mid(1) : tag;
    const std::optional<int> wanted = priority.isEmpty() ? std::nullopt : std::optional(level);
    QList<ToDo> list;
    if (query.trimmed().isEmpty()) {
        list = toDos(m_index, *shown, today, tagName, wanted);
    } else {
        // Done ones only come when asked for, as --view done does.
        const bool finished = *shown == ToDoView::Done || *shown == ToDoView::Cancelled;
        const QString text = finished ? u"is:done "_s + query : query;
        const std::optional<SearchQuery> parsed = readSearch(text, today);
        if (!parsed)
            return 2;
        list = !view.isEmpty() || !tag.isEmpty() || !priority.isEmpty()
                   ? searchToDosIn(m_index, *parsed, *shown, today, tagName, wanted,
                                   inboxPath(m_vault))
                   : searchToDos(m_index, *parsed, today);
    }
    if (json) {
        QJsonArray array;
        for (const ToDo &each : list)
            array.append(QJsonObject{{u"path"_s, each.path},
                                     {u"line"_s, each.line},
                                     {u"title"_s, each.title},
                                     {u"note"_s, each.note},
                                     {u"due"_s, each.due},
                                     {u"priority"_s, each.priority},
                                     {u"repeat"_s, each.repeat},
                                     {u"tags"_s, QJsonArray::fromStringList(each.tags)},
                                     {u"done"_s, each.done},
                                     {u"checked"_s, each.checked},
                                     {u"cancelled"_s, each.cancelled}});
        print(m_out, array);
        return 0;
    }
    // Under the day it is due, or the note it is in, as the app lists them; done ones under the
    // day they were done.
    QString last;
    for (const ToDo &each : list) {
        const bool done = each.checked;
        const QDate due = each.dueDate();
        const QDate doneOn = each.doneAt().date();
        const QString group =
            done ? (doneOn.isValid() ? doneOn.toString(Qt::ISODate) : tr("No day written"))
            : due.isValid() && due < today ? tr("Overdue")
            : due == today                 ? tr("Today")
            : due.isValid()                ? due.toString(Qt::ISODate)
                                           : each.path;
        if (group != last) {
            m_out << m_paint.dim(group) << "\n";
            last = group;
        }
        QStringList extra;
        if (each.priority > 0)
            extra << priorityMarker(each.priority);
        if (!each.repeat.isEmpty())
            extra << each.repeat;
        if (!done && due.isValid() && due != today)
            extra << (due < today ? m_paint.danger(each.due) : each.due);
        else if (!done && due.isValid() && each.due.size() > 10)
            extra << each.due.mid(11);
        m_out << (each.cancelled ? "  [-] "
                  : done         ? "  [x] "
                                 : "  [ ] ")
              << each.title
              << (extra.isEmpty() ? QString() : u"  "_s + m_paint.dim(extra.join(u"  "_s))) << "\n";
    }
    if (list.isEmpty())
        m_err << (!query.trimmed().isEmpty()      ? tr("Nothing matches.")
                  : *shown == ToDoView::Done      ? tr("Nothing done yet.")
                  : *shown == ToDoView::Cancelled ? tr("Nothing cancelled.")
                                                  : tr("Nothing left to do."))
              << "\n";
    return 0;
}

int VaultCommands::sync(const QString &remote, bool json)
{
    if (remote.isEmpty()) {
        m_err << tr("jot: this vault does not sync; choose where in the app, under Settings, Sync")
              << "\n";
        return 1;
    }
    QString error;
    QString secret;
    if (remoteNeedsSecret(remote)) {
        const std::optional<QString> kept = secrets::read(remoteSecretKey(remote), &error);
        if (!kept) {
            m_err << tr("jot: could not read the key for %1 from the keyring: %2")
                         .arg(remoteLabel(remote), error)
                  << "\n";
            return 1;
        }
        secret = *kept;
    }
    // A Git remote's SSH passphrase, when the app was given one; without it SSH goes on as
    // before.
    if (remote.startsWith(u"git:"_s)) {
        QString ignored;
        secret = secrets::read(remoteSecretKey(remote), &ignored).value_or(QString());
    }
    const SyncReport report =
        syncVault(m_vault.root(), remote, secret, syncStateDir(m_vault.root(), remote),
                  QSysInfo::machineHostName());
    if (!report.failure.isEmpty()) {
        m_err << tr("jot: could not sync: %1").arg(report.failure) << "\n";
        return 1;
    }
    m_index.update(report.pulled + report.merged + report.conflicts);
    for (const QString &each : report.errors)
        m_err << tr("jot: did not sync %1").arg(each) << "\n";
    if (json) {
        print(m_out, QJsonObject{{u"remote"_s, remoteLabel(remote)},
                                 {u"pulled"_s, QJsonArray::fromStringList(report.pulled)},
                                 {u"pushed"_s, QJsonArray::fromStringList(report.pushed)},
                                 {u"merged"_s, QJsonArray::fromStringList(report.merged)},
                                 {u"conflicts"_s, QJsonArray::fromStringList(report.conflicts)},
                                 {u"errors"_s, QJsonArray::fromStringList(report.errors)}});
    } else {
        m_out << tr("Synced with %1: %2 brought here, %3 sent, %4 merged")
                     .arg(remoteLabel(remote))
                     .arg(report.pulled.size())
                     .arg(report.pushed.size())
                     .arg(report.merged.size())
              << "\n";
        for (const QString &each : report.conflicts)
            m_out << tr("Kept both versions; the other is %1").arg(each) << "\n";
    }
    return report.errors.isEmpty() ? 0 : 1;
}

int VaultCommands::open(const QString &name, const QString &program, const Launcher &launch)
{
    const QString path = find(name);
    if (path.isEmpty()) {
        m_err << tr("jot: no note called %1").arg(name) << "\n";
        return 1;
    }
    if (program.isEmpty()) {
        m_err << tr("jot: jot-gui is not installed") << "\n";
        return 1;
    }
    if (!launch(program, {u"--vault"_s, m_vault.root(), u"--note"_s, path})) {
        m_err << tr("jot: could not start %1").arg(program) << "\n";
        return 1;
    }
    return 0;
}

int VaultCommands::checkLinks(bool json)
{
    QJsonArray found;
    int count = 0;
    for (const NoteLink &link : m_index.unresolved()) {
        // Hidden notes, as templates, may hold links meant to be filled in.
        if (m_index.isHidden(link.source))
            continue;
        ++count;
        const QString missing = QUrl::fromPercentEncoding(link.raw.section(u'#', 0, 0).toUtf8());
        if (json)
            found.append(QJsonObject{{u"path"_s, link.source},
                                     {u"line"_s, link.line},
                                     {u"link"_s, link.raw},
                                     {u"message"_s, tr("No note or file at %1").arg(missing)}});
        else
            m_out << link.source << ':' << link.line << ": "
                  << tr("No note or file at %1").arg(missing) << "\n";
    }
    // Attachments nothing links to are worth knowing of, but break nothing.
    const QStringList unlinked = m_index.unlinkedAttachments();
    for (const QString &path : unlinked) {
        if (json)
            found.append(QJsonObject{{u"path"_s, path},
                                     {u"attachment"_s, true},
                                     {u"message"_s, tr("No note links to this attachment")}});
        else
            m_out << path << ": " << m_paint.dim(tr("No note links to this attachment")) << "\n";
    }
    if (json)
        print(m_out, found);
    else if (count == 0 && unlinked.isEmpty())
        m_out << tr("Every link reaches a note or file.") << "\n";
    return count == 0 ? 0 : 1;
}

int VaultCommands::listTags(bool json)
{
    const QList<TagCount> tags = m_index.tagCounts();
    if (json) {
        QJsonArray array;
        for (const TagCount &each : tags)
            array.append(QJsonObject{{u"tag"_s, each.tag}, {u"notes"_s, each.notes}});
        print(m_out, array);
        return 0;
    }
    for (const TagCount &each : tags)
        m_out << m_paint.bold(each.tag) << "  " << m_paint.dim(QString::number(each.notes)) << "\n";
    return 0;
}

int VaultCommands::importJoplin(const QString &file, const QString &notebook, bool dryRun,
                                bool json)
{
    // With nothing named, Joplin's own database on this computer, history and all.
    const QString source = file.isEmpty() ? joplinProfileDatabase() : file;
    if (source.isEmpty()) {
        m_err << tr("jot: Joplin's database is not on this computer, so name an export: %1")
                     .arg(tr("usage: jot import joplin [export.jex | database.sqlite | profile "
                             "folder] [--notebook name] [--dry-run]"))
              << "\n";
        return 2;
    }
    if (!insideVault(notebook)) {
        m_err << tr("jot: %1 is not a notebook in this vault").arg(notebook) << "\n";
        return 2;
    }
    QString error;
    const std::optional<JoplinExport> from = readJoplin(source, &error);
    if (!from) {
        m_err << tr("jot: could not read %1: %2").arg(source, error) << "\n";
        return 1;
    }
    // "." and "a/.." are the top of the vault, which the importer calls "".
    const QString folder = QDir::cleanPath(notebook);
    const std::optional<JoplinImport> done =
        jot::importJoplin(m_vault, *from, folder == u"." ? QString() : folder, dryRun, &error);
    if (!done) {
        m_err << tr("jot: %1").arg(error) << "\n";
        return 1;
    }
    if (!dryRun)
        m_index.refresh();

    using Outcome = JoplinImport::Outcome;
    const auto name = [](Outcome outcome) {
        switch (outcome) {
        case Outcome::Created: return u"created"_s;
        case Outcome::Updated: return u"updated"_s;
        case Outcome::Unchanged: return u"unchanged"_s;
        case Outcome::ChangedInJot: return u"changedInJot"_s;
        case Outcome::Removed: return u"removed"_s;
        }
        return QString();
    };
    if (json) {
        QJsonArray notes;
        for (const auto &note : done->notes)
            notes.append(QJsonObject{{u"path"_s, note.path},
                                     {u"title"_s, note.title},
                                     {u"outcome"_s, name(note.outcome)}});
        print(m_out, QJsonObject{{u"dryRun"_s, dryRun},
                                 {u"notes"_s, notes},
                                 {u"notebooks"_s, QJsonArray::fromStringList(done->notebooks)},
                                 {u"attachments"_s, done->attachments},
                                 {u"versions"_s, done->versions},
                                 {u"skipped"_s, QJsonArray::fromStringList(done->skipped)}});
        return 0;
    }

    const auto plural = [](int n, const QString &one, const QString &many) {
        return n == 1 ? one : many.arg(n);
    };
    const int created = done->count(Outcome::Created);
    const int updated = done->count(Outcome::Updated);
    const QString origin =
        file.isEmpty() ? tr("the Joplin app on this computer") : QFileInfo(file).fileName();
    m_out << m_paint.bold(dryRun ? tr("Would import from %1").arg(origin)
                                 : tr("Imported from %1").arg(origin))
          << "\n";
    m_out << "  " << plural(created, tr("1 new note"), tr("%1 new notes")) << ", "
          << plural(updated, tr("1 updated"), tr("%1 updated")) << ", "
          << plural(int(done->notebooks.size()), tr("1 new notebook"), tr("%1 new notebooks"))
          << ", " << plural(done->attachments, tr("1 attachment"), tr("%1 attachments"));
    if (done->versions > 0)
        m_out << ", " << plural(done->versions, tr("1 past version"), tr("%1 past versions"));
    m_out << "\n";
    if (const int same = done->count(Outcome::Unchanged))
        m_out << "  "
              << plural(same, tr("1 note unchanged since the last import"),
                        tr("%1 notes unchanged since the last import"))
              << "\n";
    // What was left alone is worth naming, so nothing seems lost.
    for (const auto &note : done->notes) {
        if (note.outcome == Outcome::ChangedInJot)
            m_out << "  " << tr("Kept your edits to %1").arg(m_paint.bold(note.path)) << "\n";
        else if (note.outcome == Outcome::Removed)
            m_out
                << "  "
                << tr("Not brought back, as it was removed or moved and edited: %1").arg(note.path)
                << "\n";
    }
    for (const QString &why : done->skipped)
        m_out << "  " << m_paint.dim(tr("Left out: %1").arg(why)) << "\n";
    if (dryRun)
        m_out << m_paint.dim(tr("Nothing was written; run it again without --dry-run to import."))
              << "\n";
    return 0;
}

int VaultCommands::importTodoist(bool dryRun, bool json)
{
    QString error;
    QString token = qEnvironmentVariable("TODOIST_TOKEN");
    if (token.isEmpty())
        token = secrets::read(kTodoistTokenKey, &error).value_or(QString());
    if (token.isEmpty()) {
        m_err << tr("jot: no Todoist API token; set TODOIST_TOKEN, or paste it once in the app's "
                    "Import from Todoist")
              << "\n";
        // Whether it is not kept or the keyring could not be asked, its own words say which.
        if (!error.isEmpty())
            m_err << tr("jot: the keyring said: %1").arg(error) << "\n";
        return 2;
    }
    const std::optional<QByteArray> reply = fetchTodoistSync(token, &error);
    std::optional<TodoistData> from;
    if (reply)
        from = readTodoistSync(*reply, &error);
    if (!from) {
        m_err << tr("jot: %1").arg(error) << "\n";
        return 1;
    }
    const std::optional<TodoistImport> done = jot::importTodoist(m_vault, *from, dryRun, &error);
    if (!done) {
        m_err << tr("jot: %1").arg(error) << "\n";
        return 1;
    }
    if (!dryRun)
        m_index.refresh();

    using Outcome = TodoistImport::Outcome;
    const auto name = [](Outcome outcome) {
        switch (outcome) {
        case Outcome::Created: return u"created"_s;
        case Outcome::Updated: return u"updated"_s;
        case Outcome::Unchanged: return u"unchanged"_s;
        case Outcome::ChangedInJot: return u"changedInJot"_s;
        case Outcome::Removed: return u"removed"_s;
        }
        return QString();
    };
    if (json) {
        QJsonArray notes;
        for (const auto &note : done->notes)
            notes.append(QJsonObject{{u"path"_s, note.path},
                                     {u"title"_s, note.title},
                                     {u"tasks"_s, note.tasks},
                                     {u"outcome"_s, name(note.outcome)}});
        print(m_out, QJsonObject{{u"dryRun"_s, dryRun},
                                 {u"notes"_s, notes},
                                 {u"notebooks"_s, QJsonArray::fromStringList(done->notebooks)},
                                 {u"inbox"_s, done->inboxPath},
                                 {u"inboxTasks"_s, done->inboxTasks},
                                 {u"skipped"_s, QJsonArray::fromStringList(done->skipped)}});
        return 0;
    }

    const auto plural = [](int n, const QString &one, const QString &many) {
        return n == 1 ? one : many.arg(n);
    };
    m_out << m_paint.bold(dryRun ? tr("Would import from Todoist") : tr("Imported from Todoist"))
          << "\n";
    m_out
        << "  "
        << plural(done->count(Outcome::Created), tr("1 new task list"), tr("%1 new task lists"))
        << ", " << plural(done->count(Outcome::Updated), tr("1 updated"), tr("%1 updated")) << ", "
        << plural(done->inboxTasks, tr("1 task for %2"), tr("%1 tasks for %2")).arg(done->inboxPath)
        << "\n";
    if (const int same = done->count(Outcome::Unchanged))
        m_out << "  "
              << plural(same, tr("1 task list unchanged since the last import"),
                        tr("%1 task lists unchanged since the last import"))
              << "\n";
    for (const auto &note : done->notes) {
        if (note.outcome == Outcome::ChangedInJot)
            m_out << "  " << tr("Kept your edits to %1").arg(m_paint.bold(note.path)) << "\n";
        else if (note.outcome == Outcome::Removed)
            m_out << "  " << tr("Not brought back, as it was removed: %1").arg(note.path) << "\n";
    }
    for (const QString &why : done->skipped)
        m_out << "  " << m_paint.dim(tr("Left out: %1").arg(why)) << "\n";
    if (dryRun)
        m_out << m_paint.dim(tr("Nothing was written; run it again without --dry-run to import."))
              << "\n";
    return 0;
}

QString readToDoWords(const QStringList &words, QString *view, QString *priority)
{
    QStringList rest = words;
    if (!rest.isEmpty() && view->isEmpty() && toDoView(rest.first().toLower())) {
        *view = rest.first().toLower();
        rest.removeFirst();
    }
    // A priority NOT or OR joins to belongs to the search, as `NOT p1` lists all but urgent ones.
    const auto joined = [&rest](qsizetype i) {
        return (i > 0 && (rest.at(i - 1) == u"NOT" || rest.at(i - 1) == u"OR")) ||
               (i + 1 < rest.size() && rest.at(i + 1) == u"OR");
    };
    if (priority->isEmpty()) {
        for (qsizetype i = 0; i < rest.size(); ++i) {
            const QString word = rest.at(i).toLower();
            if ((priorityOf(word) > 0 || word == u"none") && !joined(i)) {
                *priority = word;
                rest.removeAt(i);
                break;
            }
        }
    }
    return rest.join(u' ');
}

QStringList negationsAsWords(const QStringList &arguments, const QList<QCommandLineOption> &options)
{
    QStringList known;
    QStringList withValues;
    for (const QCommandLineOption &option : options) {
        known += option.names();
        if (!option.valueName().isEmpty())
            withValues += option.names();
    }
    // Help and version, which the parser adds itself.
    known += {u"h"_s, u"help"_s, u"help-all"_s, u"?"_s, u"v"_s, u"version"_s};
    QStringList read;
    QString command;
    bool words = false;
    for (qsizetype i = 0; i < arguments.size(); ++i) {
        const QString &argument = arguments.at(i);
        // The program's own name, the end of the options, and what follows it, stay as they are.
        if (i == 0 || words || argument == u"--") {
            words = words || argument == u"--";
            read << argument;
            continue;
        }
        if (argument.startsWith(u'-') && argument.size() > 1) {
            const QString name =
                argument.mid(argument.startsWith(u"--") ? 2 : 1).section(u'=', 0, 0);
            if (known.contains(name) || argument.startsWith(u"--") ||
                (command != u"search" && command != u"tasks" && command != u"todos")) {
                read << argument;
                // Its value follows, unless it came with =.
                if (withValues.contains(name) && !argument.contains(u'=') &&
                    i + 1 < arguments.size())
                    read << arguments.at(++i);
                continue;
            }
            const QString word = argument.mid(1);
            read << u"NOT"_s << (word.contains(u' ') ? u'"' + word + u'"' : word);
            continue;
        }
        if (command.isEmpty())
            command = argument;
        read << argument;
    }
    return read;
}

} // namespace jot::cli
