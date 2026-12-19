#pragma once

#include "jot/Vault.h"
#include "jot/VaultIndex.h"

#include <QList>
#include <QStringList>

#include <functional>
#include <optional>

namespace jot {

/// Called with each note about to be written, so a watcher can expect the write.
using BeforeWrite = std::function<void(const QString &path, const QString &text)>;

/// Reads a note's text by its vault path, as saved or as an editor holds it.
using ReadNote = std::function<std::optional<QString>(const QString &path, QString *error)>;

/// The notes renaming the note at `from` to `to` would rewrite, each with its text after, by its
/// path before the move: those whose links reach it or its attachments, and the note itself when
/// its own links must change. Nothing is written.
std::optional<QList<std::pair<QString, QString>>>
renameRewrites(const VaultIndex &index, const QString &from, const QString &to,
               const ReadNote &read, QString *error);

/// Moves the note at `from` to `to`, with its attachments, and rewrites the links in other
/// notes that reached it so they still do, in the style each was written in. Gives the
/// notes it rewrote. The index is brought up to date with all of them.
std::optional<QStringList> renameNote(const Vault &vault, VaultIndex &index, const QString &from,
                                      const QString &to, QString *error,
                                      const BeforeWrite &beforeWrite = {});

/// Moves the notebook at `from` to `to`, with every note and attachment in it, and rewrites
/// links so they still reach the same notes: links from other notes to notes inside it, and
/// the Markdown paths in its notes that lead out of it. Gives the notes it rewrote, by their
/// paths after the move. The index is brought up to date with all of them.
std::optional<QStringList> moveNotebook(const Vault &vault, VaultIndex &index, const QString &from,
                                        const QString &to, QString *error,
                                        const BeforeWrite &beforeWrite = {});

/// `text`, a note's, with its title key holding `wanted` when the file name at `path` cannot,
/// and without one when it can.
[[nodiscard]] QString withTitleFor(const QString &text, const QString &path, const QString &wanted);

/// The target to write for a link that reached `from` from `source` and should now reach `to`:
/// a path from the source's folder, or from the vault's root when `raw` started with `/`, with
/// `.md` only when `raw` had it. Any `#heading` stays.
[[nodiscard]] QString retarget(const QString &raw, const QString &source, const QString &to);

/// What a `[[...]]` link in a data file at `source` should say once its note is at `to`: the
/// note's new name for one named alone, else a path in the style it was written in, unescaped.
[[nodiscard]] QString retargetDataLink(const QString &raw, const QString &source,
                                       const QString &to);

/// `text`, written in the note at `from`, with its links rewritten to reach the same notes and
/// files from the note at `to`, as when moving it there. Links that reach nothing, or read the
/// same from both, stay as written.
[[nodiscard]] QString linksMovedTo(const VaultIndex &index, QStringView text, const QString &from,
                                   const QString &to);

} // namespace jot
