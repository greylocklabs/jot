#pragma once

#include "greylock/cli/Paint.h"

#include "jot/Vault.h"
#include "jot/VaultIndex.h"

#include <QCommandLineOption>
#include <QCoreApplication>
#include <QTextStream>

#include <functional>
#include <optional>

namespace jot::cli {

/// The commands that work on a vault: status, ls, search, new, show, tasks, tags and import. Each
/// writes what it found to `out` and problems to `err`, and gives an exit code: 0 for
/// success, 1 for a failure, 2 for a mistake in how it was asked.
class VaultCommands
{
    Q_DECLARE_TR_FUNCTIONS(VaultCommands)

public:
    VaultCommands(const Vault &vault, VaultIndex &index, QTextStream &out, QTextStream &err);

    /// Colors for a terminal; output is plain without them.
    void setPaint(const greylock::cli::Paint &paint) { m_paint = paint; }

    int status(const QString &indexPath, bool json);
    /// Notes in `notebook` and those inside it, every note when it is empty.
    int list(const QString &notebook, const QString &order, bool json);
    /// The notes `query` finds, at most `limit`, as the app's search reads it.
    int search(const QString &query, bool json, int limit = VaultIndex::kSearchLimit);
    /// Makes a note called `title` in `notebook`, with `body` after its front matter.
    int create(const QString &title, const QString &notebook, const QString &body, bool json);
    /// Prints the note `name` names: a path, a title or an alias.
    int show(const QString &name);
    /// Prints the path of the daily note for `day`, today when empty, making it from the daily
    /// template when it is not there: today, yesterday, tomorrow, a date, or a day as quick add
    /// reads it, such as "next friday".
    int daily(const QString &day, bool json);
    /// Renames the note `name` names to `title`, or the notebook at `name` to `title`, with every
    /// link to it, as the app does.
    int rename(const QString &name, const QString &title, bool json);
    /// Adds a to-do, read from `typed` as quick add reads it, to the inbox note.
    int addTask(const QString &typed, bool json);
    /// Changes one to-do as `action` says: tick, untick, cancel (or open a cancelled one again),
    /// retitle to `words`, or rm. `which` is `path:line`, as `jot todos --json` gives them, or
    /// words only one to-do's title holds.
    int changeTask(const QString &action, const QString &which, const QString &words, bool json);
    /// Moves the note `name` names, or the notebook at `name`, to the vault's trash, as the app
    /// does, keeping attachments other notes link into.
    int remove(const QString &name, bool json);
    /// What the trash holds, newest first, or what in it holds every word of `query`.
    int listTrash(const QString &query, bool json);
    /// Brings back the one note in the trash whose path is `which`, or which alone holds its
    /// words.
    int restoreFromTrash(const QString &which, bool json);
    /// The past versions of the note `name` names, newest first; with `version`, from 1 for the
    /// newest, prints that one, or with `restore` puts it back, keeping what it says now.
    int history(const QString &name, int version, bool restore, bool json);
    /// The to-dos left in `view`, "all" when empty, with `tag` and of `priority`, p1 to p4 or
    /// none, when given; with `query`, those it finds, which the rest narrow further.
    int listTasks(bool json, const QString &view = {}, const QString &tag = {},
                  const QString &priority = {}, const QString &query = {});
    /// Every tag, with how many notes have it or a tag nested in it.
    int listTags(bool json);
    /// The links in the vault's notes that reach no note or file, 1 when there are any, and the
    /// attachments no note links to, which change nothing.
    int checkLinks(bool json);
    /// Imports the Joplin JEX export at `file` under `notebook`, or says what it would do.
    int importJoplin(const QString &file, const QString &notebook, bool dryRun, bool json);
    /// Imports the Todoist account whose API token is `TODOIST_TOKEN`, or the one kept in the
    /// keyring, or says what it would do.
    int importTodoist(bool dryRun, bool json);
    /// Syncs the vault once with `remote`, as the app's sync setting writes it.
    int sync(const QString &remote, bool json);
    /// Starts `program`, as the app, with these arguments; says whether it started.
    using Launcher = std::function<bool(const QString &program, const QStringList &arguments)>;
    /// Opens the note `name` names in the app at `program`, through `launch`.
    int open(const QString &name, const QString &program, const Launcher &launch);

    /// The note `name` names, by path, title or alias, or empty.
    [[nodiscard]] QString find(const QString &name) const;
    /// The note `name` names exactly, by path, title, file name or alias, for what writes to it;
    /// empty when none or several do.
    [[nodiscard]] QString findExactly(const QString &name) const;

private:
    /// `text` as a search, or nothing once what it could not read is said.
    [[nodiscard]] std::optional<SearchQuery> readSearch(const QString &text,
                                                        const QDate &today) const;

    const Vault &m_vault;
    VaultIndex &m_index;
    QTextStream &m_out;
    QTextStream &m_err;
    greylock::cli::Paint m_paint;
};

/// The words after `jot todos`, as `:Jot todos` reads them: a view (today, upcoming, anytime,
/// all, done, cancelled or inbox) first, put in `view` when that is empty, a priority (p1 to p4
/// or none) put in `priority` likewise, and the rest, `#tags` among them, given back as a search.
[[nodiscard]] QString readToDoWords(const QStringList &words, QString *view, QString *priority);

/// `arguments` with each word after `search` or `todos` that starts with a single "-", and is
/// none of `options`, given as NOT and the word, so `jot search ferry -draft` leaves drafts out
/// rather than stopping at an unknown option.
[[nodiscard]] QStringList negationsAsWords(const QStringList &arguments,
                                           const QList<QCommandLineOption> &options);

} // namespace jot::cli
