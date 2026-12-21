#include "jot/Rename.h"

#include "jot/DataLinks.h"
#include "jot/FrontMatter.h"
#include "jot/Layout.h"
#include "jot/Logging.h"
#include "jot/NoteScan.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QUrl>
#include <functional>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

const QString kNoteSuffix = u".md"_s;

QString folderOf(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    return slash < 0 ? QString() : path.left(slash);
}

/// What the layout says about it goes with it. The move stands even when that cannot be
/// written, as the layout is only how things are shown.
void followInLayout(const Vault &vault, const QString &from, const QString &to)
{
    QString why;
    if (!Layout::follow(vault, from, to, &why))
        qCWarning(lcVault) << "could not update" << Layout::kPath << "after moving" << from << why;
}

/// The vault path a Markdown link's target names as written, as other tools read it: from the
/// vault's root when it starts with `/`, otherwise from `folder`.
QString literalPath(const QString &raw, const QString &folder)
{
    const QString path = QUrl::fromPercentEncoding(raw.section(u'#', 0, 0).toUtf8());
    if (path.startsWith(u'/'))
        return QDir::cleanPath(path.mid(1));
    return QDir::cleanPath(folder.isEmpty() ? path : folder + u'/' + path);
}

using Rewrite = std::function<std::optional<QString>(const QString &raw)>;

/// `text`, a note, with the links in its body rewritten by `body` and the [[ ]] values in its
/// front matter by `front`, each in place.
QString rewriteNoteLinks(const QString &text, const Rewrite &body, const Rewrite &front)
{
    const NoteParts parts = splitFrontMatter(text);
    const qsizetype bodyAt = parts.body.data() - text.data();
    QString head = text.first(bodyAt);
    if (parts.hasFrontMatter) {
        const qsizetype at = parts.frontMatter.data() - text.data();
        const qsizetype end = at + parts.frontMatter.size();
        head = text.first(at) + rewriteDataLinks(u"yaml"_s, parts.frontMatter.toString(), front) +
               text.sliced(end, bodyAt - end);
    }
    return head + rewriteLinks(parts.body, body);
}

} // namespace

QString withTitleFor(const QString &text, const QString &path, const QString &wanted)
{
    const bool fits = Vault::titleFromPath(path) == wanted;
    if (fits && !readFrontMatter(splitFrontMatter(text).frontMatter).contains(u"title"_s))
        return text;
    return setFrontMatterKey(text, u"title"_s, fits ? QVariant() : QVariant(wanted));
}

QString retarget(const QString &raw, const QString &source, const QString &to)
{
    const qsizetype hash = raw.indexOf(u'#');
    const QString anchor = hash < 0 ? QString() : raw.mid(hash);
    const QString target = hash < 0 ? raw : raw.left(hash);
    const QString decoded = QUrl::fromPercentEncoding(target.toUtf8());

    const QString folder = folderOf(source);
    // A link from the vault's root stays one.
    QString path = decoded.startsWith(u'/') ? u'/' + to
                   : folder.isEmpty()       ? to
                                            : QDir(u"/"_s + folder).relativeFilePath(u"/"_s + to);
    if (!decoded.endsWith(kNoteSuffix, Qt::CaseInsensitive) && path.endsWith(kNoteSuffix))
        path.chop(kNoteSuffix.size());
    return Vault::escapeLinkPath(path) + anchor;
}

QString retargetDataLink(const QString &raw, const QString &source, const QString &to)
{
    // Written plain as [[ ]] links are, but for what would read as an escape, a heading, a
    // label or the link's end.
    const auto plain = [](const QString &path) {
        return QString(path)
            .replace(u"%"_s, u"%25"_s)
            .replace(u"#"_s, u"%23"_s)
            .replace(u"|"_s, u"%7C"_s)
            .replace(u"["_s, u"%5B"_s)
            .replace(u"]"_s, u"%5D"_s);
    };
    const QString target = raw.section(u'#', 0, 0);
    const QString anchor = raw.contains(u'#') ? u'#' + raw.section(u'#', 1) : QString();
    // A note named alone, as [[Mara Vey]], is named by its new name; a path stays a path, in the
    // same style.
    if (!target.contains(u'/') && !target.endsWith(kNoteSuffix, Qt::CaseInsensitive))
        return plain(Vault::titleFromPath(to)) + anchor;
    const QString escaped = retarget(target, source, to);
    return plain(QUrl::fromPercentEncoding(escaped.toUtf8())) + anchor;
}

QString linksMovedTo(const VaultIndex &index, QStringView text, const QString &from,
                     const QString &to)
{
    return rewriteLinks(text, [&](const QString &raw) {
        const QString target = index.resolve(raw, from);
        if (target.isEmpty())
            return std::optional<QString>();
        const QString literal = literalPath(raw, folderOf(to));
        if (literal == target || literal + kNoteSuffix == target)
            return std::optional<QString>();
        return std::optional(retarget(raw, to, target));
    });
}

std::optional<QList<std::pair<QString, QString>>>
renameRewrites(const VaultIndex &index, const QString &from, const QString &to,
               const ReadNote &read, QString *error)
{
    // Worked out before the move, while the index still knows where links lead. The note's
    // attachments move with it, so links into them follow too.
    const QString assetsFrom = Vault::assetsFolderFor(from) + u'/';
    const QString assetsTo = Vault::assetsFolderFor(to) + u'/';
    const auto movedTo = [&](const QString &target) {
        if (target == from)
            return to;
        return target.startsWith(assetsFrom) ? assetsTo + target.sliced(assetsFrom.size())
                                             : QString();
    };
    QSet<QString> sources;
    for (const NoteLink &link : index.backlinks(from))
        sources.insert(link.source);
    for (const QString &source : index.sourcesLinkingInto(Vault::assetsFolderFor(from)))
        sources.insert(source);
    sources.remove(from);
    QList<std::pair<QString, QString>> rewrites;
    for (const QString &source : std::as_const(sources)) {
        const std::optional<QString> text = read(source, error);
        if (!text)
            return std::nullopt;
        // A data file's [[ ]] values, and a note's in its front matter, as well as its body's
        // links.
        const Rewrite value = [&](const QString &raw) {
            const QString moved = movedTo(index.resolve(raw, source));
            return moved.isEmpty() ? std::nullopt
                                   : std::optional(retargetDataLink(raw, source, moved));
        };
        const Rewrite link = [&](const QString &raw) {
            const QString moved = movedTo(index.resolve(raw, source));
            return moved.isEmpty() ? std::nullopt : std::optional(retarget(raw, source, moved));
        };
        const QString after =
            Vault::isDataFile(source)
                ? rewriteDataLinks(QFileInfo(source).suffix().toLower(), *text, value)
                : rewriteNoteLinks(*text, link, value);
        if (after != *text)
            rewrites.append({source, after});
    }

    // The note's own paths start from its folder, which is about to change.
    const std::optional<QString> own = read(from, error);
    if (!own)
        return std::nullopt;
    // Its [[ ]] values' paths from its folder must still lead where they did, to its own
    // attachments where they went; one named alone changes only for its own new name.
    const Rewrite ownValue = [&](const QString &raw) {
        const QString target = index.resolve(raw, from);
        if (target.isEmpty())
            return std::optional<QString>();
        const QString moved = movedTo(target).isEmpty() ? target : movedTo(target);
        const bool isPath = raw.section(u'#', 0, 0).contains(u'/');
        if (moved == target && (!isPath || raw.startsWith(u'/')))
            return std::optional<QString>();
        const QString literal = literalPath(raw, folderOf(to));
        if (isPath && (literal == moved || literal + kNoteSuffix == moved))
            return std::optional<QString>();
        return std::optional(retargetDataLink(raw, to, moved));
    };
    // A data file holds no Markdown links, only its [[ ]] values.
    if (Vault::isDataFile(from)) {
        const QString ownText =
            rewriteDataLinks(QFileInfo(from).suffix().toLower(), *own, ownValue);
        if (ownText != *own)
            rewrites.append({from, ownText});
        return rewrites;
    }
    const QString ownText = rewriteNoteLinks(
        *own,
        [&](const QString &raw) {
            const QString target = index.resolve(raw, from);
            if (target.isEmpty())
                return std::optional<QString>();
            const QString moved = movedTo(target).isEmpty() ? target : movedTo(target);
            // Other tools read a Markdown path literally, so it must
            // still name the file from the new folder, even where Jot
            // would find it by name.
            const QString literal = literalPath(raw, folderOf(to));
            if (literal == moved || literal + kNoteSuffix == moved)
                return std::optional<QString>();
            return std::optional(retarget(raw, to, moved));
        },
        ownValue);
    if (ownText != *own)
        rewrites.append({from, ownText});
    return rewrites;
}

std::optional<QStringList> renameNote(const Vault &vault, VaultIndex &index, const QString &from,
                                      const QString &to, QString *error,
                                      const BeforeWrite &beforeWrite)
{
    const ReadNote read = [&vault](const QString &path, QString *why) {
        return notefile::read(vault.absolute(path), why);
    };
    const std::optional<QList<std::pair<QString, QString>>> rewrites =
        renameRewrites(index, from, to, read, error);
    if (!rewrites)
        return std::nullopt;

    if (!vault.moveNote(from, to, error))
        return std::nullopt;
    followInLayout(vault, from, to);
    // The note's own text is written where it now is; the others are where they were.
    QStringList written;
    for (const auto &[source, text] : *rewrites) {
        const QString path = source == from ? to : source;
        if (beforeWrite)
            beforeWrite(path, text);
        if (!notefile::write(vault.absolute(path), text, error))
            return std::nullopt;
        if (source != from)
            written.append(source);
    }
    index.update(QStringList{from, to} + written);
    written.sort();
    return written;
}

std::optional<QStringList> moveNotebook(const Vault &vault, VaultIndex &index, const QString &from,
                                        const QString &to, QString *error,
                                        const BeforeWrite &beforeWrite)
{
    // Everything inside goes with it, notes and attachments alike.
    const auto inside = [&from](const QString &path) { return path.startsWith(from + u'/'); };
    const auto after = [&](const QString &path) {
        return inside(path) ? to + path.mid(from.size()) : path;
    };
    QStringList notesInside;
    for (const NoteInfo &note : index.notesIn(from))
        notesInside.append(note.path);

    // Every note inside, and every note with a link to anything inside, may need its links
    // redone; worked out while the index still knows where links lead.
    QSet<QString> sources(notesInside.cbegin(), notesInside.cend());
    for (const QString &source : index.sourcesLinkingInto(from))
        sources.insert(source);
    QList<std::pair<QString, QString>> rewrites;
    for (const QString &source : std::as_const(sources)) {
        const std::optional<QString> text = notefile::read(vault.absolute(source), error);
        if (!text)
            return std::nullopt;
        const QString newSource = after(source);
        // A data file's links are its [[ ]] values; a note named alone needs nothing, a path is
        // redone to lead where it did.
        const Rewrite value = [&](const QString &raw) {
            const QString target = index.resolve(raw, source);
            if (target.isEmpty() || (!inside(target) && !inside(source)) ||
                !raw.section(u'#', 0, 0).contains(u'/'))
                return std::optional<QString>();
            const QString newTarget = after(target);
            const QString literal = literalPath(raw, folderOf(newSource));
            if (!raw.startsWith(u'/') &&
                (literal == newTarget || literal + kNoteSuffix == newTarget))
                return std::optional<QString>();
            return std::optional(retargetDataLink(raw, newSource, newTarget));
        };
        if (Vault::isDataFile(source)) {
            const QString moved =
                rewriteDataLinks(QFileInfo(source).suffix().toLower(), *text, value);
            if (moved != *text)
                rewrites.append({newSource, moved});
            continue;
        }
        // And a note's front matter's, with its body's links.
        const QString moved = rewriteNoteLinks(
            *text,
            [&](const QString &raw) {
                const QString target = index.resolve(raw, source);
                if (target.isEmpty() || (!inside(target) && !inside(source)))
                    return std::optional<QString>();
                const QString newTarget = after(target);
                // Other tools read a Markdown path literally, so it must name the file from the
                // note's folder after the move.
                const QString literal = literalPath(raw, folderOf(newSource));
                if (literal == newTarget || literal + kNoteSuffix == newTarget)
                    return std::optional<QString>();
                return std::optional(retarget(raw, newSource, newTarget));
            },
            value);
        if (moved != *text)
            rewrites.append({newSource, moved});
    }

    if (!vault.moveFolder(from, to, error))
        return std::nullopt;
    followInLayout(vault, from, to);
    QStringList written;
    for (const auto &[path, text] : std::as_const(rewrites)) {
        if (beforeWrite)
            beforeWrite(path, text);
        if (!notefile::write(vault.absolute(path), text, error))
            return std::nullopt;
        written.append(path);
    }
    QStringList changed = written;
    for (const QString &note : std::as_const(notesInside))
        changed << note << after(note);
    index.update(changed);
    written.sort();
    return written;
}

} // namespace jot
