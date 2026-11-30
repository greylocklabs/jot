#include "jot/Templates.h"

#include "jot/FrontMatter.h"
#include "jot/Vault.h"

#include <QFileInfo>
#include <QHash>
#include <QObject>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// A notebook named by `key` in `.jot/vault.yaml`, or `fallback`. Only one inside the vault
/// and outside Jot's own folder counts, with no part of its path hidden, as notebooks are.
QString folderSetting(const Vault &vault, const QString &key, const QString &fallback)
{
    QString ignored;
    const std::optional<QString> settings =
        notefile::read(vault.absolute(u".jot/vault.yaml"_s), &ignored);
    QString folder =
        settings ? readFrontMatter(*settings).value(key).toString().trimmed() : QString();
    while (folder.endsWith(u'/'))
        folder.chop(1);
    if (folder.isEmpty() || folder.startsWith(u'/') ||
        std::ranges::any_of(folder.split(u'/'), [](const QString &part) {
            return part.isEmpty() || part.startsWith(u'.');
        }))
        return fallback;
    return folder;
}

/// `now` written in a format as Obsidian and moment.js write it, such as `dddd D MMMM YYYY`.
QString formatted(const QString &format, const QDateTime &now)
{
    // Text in square brackets is kept as it is, without them.
    static const QRegularExpression token(
        uR"(\[[^\]]*\]|YYYY|YY|MMMM|MMM|MM|M|DD|D|dddd|ddd|HH|H|hh|h|mm|m|ss|s|A|a)"_s);
    static const QHash<QString, QString> qt{
        {u"YYYY"_s, u"yyyy"_s}, {u"YY"_s, u"yy"_s},   {u"MMMM"_s, u"MMMM"_s}, {u"MMM"_s, u"MMM"_s},
        {u"MM"_s, u"MM"_s},     {u"M"_s, u"M"_s},     {u"DD"_s, u"dd"_s},     {u"D"_s, u"d"_s},
        {u"dddd"_s, u"dddd"_s}, {u"ddd"_s, u"ddd"_s}, {u"HH"_s, u"HH"_s},     {u"H"_s, u"H"_s},
        {u"mm"_s, u"mm"_s},     {u"m"_s, u"m"_s},     {u"ss"_s, u"ss"_s},     {u"s"_s, u"s"_s},
        {u"A"_s, u"AP"_s},      {u"a"_s, u"ap"_s}};
    QString out;
    qsizetype at = 0;
    for (const QRegularExpressionMatch &m : token.globalMatch(format)) {
        out += format.mid(at, m.capturedStart() - at);
        const QString part = m.captured();
        if (part.startsWith(u'[')) {
            out += part.mid(1, part.size() - 2);
        } else if (part == u"h" || part == u"hh") {
            // Always the 12-hour clock, which Qt gives only beside AM or PM.
            const int hour = now.time().hour() % 12 == 0 ? 12 : now.time().hour() % 12;
            out += part == u"hh" ? u"%1"_s.arg(hour, 2, 10, QChar(u'0')) : QString::number(hour);
        } else {
            out += now.toString(qt.value(part));
        }
        at = m.capturedEnd();
    }
    return out + format.mid(at);
}

/// The key a front matter line starts, or nothing for a line that carries on the one above.
QString keyOf(const QString &line)
{
    if (line.isEmpty() || line.front().isSpace() || line.startsWith(u'-') || line.startsWith(u'#'))
        return {};
    const qsizetype colon = line.indexOf(u':');
    return colon > 0 ? line.first(colon).trimmed() : QString();
}

} // namespace

QString templatesFolder(const Vault &vault)
{
    return folderSetting(vault, u"templates"_s, u"Templates"_s);
}

QString dailyFolder(const Vault &vault)
{
    return folderSetting(vault, u"daily"_s, u"Daily"_s);
}

QString dailyNotePath(const Vault &vault, QDate day)
{
    return dailyFolder(vault) + u'/' + day.toString(Qt::ISODate) + u".md"_s;
}

QString dailyTemplatePath(const Vault &vault)
{
    return templatesFolder(vault) + u"/Daily.md"_s;
}

std::optional<QString> makeDailyNote(const Vault &vault, QDate day, const QDateTime &now,
                                     QString *error)
{
    const QString path = dailyNotePath(vault, day);
    if (QFileInfo::exists(vault.absolute(path)))
        return path;
    const std::optional<QString> made =
        vault.createNote(dailyFolder(vault), day.toString(Qt::ISODate), now.toUTC(), error);
    std::optional<QString> text =
        made ? notefile::read(vault.absolute(*made), error) : std::nullopt;
    QString ignored;
    if (const std::optional<QString> pattern =
            notefile::read(vault.absolute(dailyTemplatePath(vault)), &ignored);
        text && pattern)
        text = noteFromTemplate(*text, fillTemplate(*pattern, Vault::titleFromPath(path), now));
    if (made && *made != path)
        *error = QObject::tr("%1 was made as %2").arg(path, *made);
    if (!made || *made != path || !text || !notefile::write(vault.absolute(path), *text, error))
        return std::nullopt;
    return path;
}

QString fillTemplate(const QString &text, const QString &title, const QDateTime &now)
{
    static const QRegularExpression variable(uR"(\{\{\s*(title|date|time)(?::([^}]*))?\s*\}\})"_s);
    QString out;
    qsizetype at = 0;
    for (const QRegularExpressionMatch &m : variable.globalMatch(text)) {
        out += QStringView(text).sliced(at, m.capturedStart() - at);
        const QString name = m.captured(1);
        const QString format = m.captured(2).trimmed();
        if (name == u"title")
            out += title;
        else if (!format.isEmpty())
            out += formatted(format, now);
        else
            out += now.toString(name == u"date" ? u"yyyy-MM-dd"_s : u"HH:mm"_s);
        at = m.capturedEnd();
    }
    return out + text.mid(at);
}

QString noteFromTemplate(const QString &made, const QString &filled)
{
    const NoteParts mine = splitFrontMatter(made);
    const NoteParts theirs = splitFrontMatter(filled);
    if (!theirs.hasFrontMatter)
        return made + filled;
    QStringList kept = mine.frontMatter.toString().split(u'\n');
    if (!kept.isEmpty() && kept.last().isEmpty())
        kept.removeLast();
    QStringList taken;
    for (const QString &line : std::as_const(kept)) {
        if (const QString key = keyOf(line); !key.isEmpty())
            taken << key;
    }
    // The new note's own keys, such as when it was made, win over the template's.
    bool skipping = false;
    for (const QString &line : theirs.frontMatter.toString().split(u'\n')) {
        if (const QString key = keyOf(line); !key.isEmpty())
            skipping = taken.contains(key);
        if (!skipping && !line.isEmpty())
            kept << line;
    }
    return u"---\n"_s + kept.join(u'\n') + u"\n---\n"_s +
           afterFrontMatter(mine.body.toString() + theirs.body.toString());
}

QString withTemplateKeys(const QString &note, const QString &filled, const QStringList &skip)
{
    const NoteParts mine = splitFrontMatter(note);
    const NoteParts theirs = splitFrontMatter(filled);
    if (!theirs.hasFrontMatter)
        return note;
    QStringList taken = skip;
    for (const QString &line : mine.frontMatter.toString().split(u'\n')) {
        if (const QString key = keyOf(line); !key.isEmpty())
            taken << key;
    }
    // Each key's own line and those under it, as a list's items are.
    QStringList added;
    bool skipping = false;
    for (const QString &line : theirs.frontMatter.toString().split(u'\n')) {
        if (const QString key = keyOf(line); !key.isEmpty())
            skipping = taken.contains(key);
        if (!skipping && !line.isEmpty())
            added << line;
    }
    if (added.isEmpty())
        return note;
    const QString lines = added.join(u'\n') + u'\n';
    if (!mine.hasFrontMatter)
        return u"---\n"_s + lines + u"---\n"_s + afterFrontMatter(note);
    const qsizetype end = mine.frontMatter.data() - note.data() + mine.frontMatter.size();
    return note.first(end) + lines + note.sliced(end);
}

} // namespace jot
