#include "LspServer.h"

#include "jot/FrontMatter.h"
#include "jot/Fuzzy.h"
#include "jot/Layout.h"
#include "jot/Logging.h"
#include "jot/MarkdownEdit.h"
#include "jot/NoteScan.h"
#include "jot/QuickAdd.h"
#include "jot/Rename.h"
#include "jot/Settings.h"
#include "jot/Templates.h"
#include "jot/ToDos.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot::cli {

namespace {

// JSON-RPC's and the protocol's error codes.
constexpr int kInvalidRequest = -32600;
constexpr int kMethodNotFound = -32601;
constexpr int kServerNotInitialized = -32002;
constexpr int kRequestFailed = -32803;

// The protocol's kinds, as numbers.
constexpr int kCompletionFile = 17;
constexpr int kCompletionReference = 18;
constexpr int kCompletionKeyword = 14;
constexpr int kSymbolFile = 1;
constexpr int kSymbolString = 15;
constexpr int kWarning = 2;

/// How many notes a completion or a workspace search lists, best first.
constexpr int kListed = 50;
/// How much of a note a hover shows.
constexpr int kHoverLines = 12;

/// Where each line of `text` starts.
QList<qsizetype> lineStarts(const QString &text)
{
    QList<qsizetype> starts{0};
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) == u'\n')
            starts.append(i + 1);
    }
    return starts;
}

/// The offset of a protocol position, counted in UTF-16 units as QString counts them.
qsizetype offsetOf(const QString &text, const QJsonObject &position)
{
    const QList<qsizetype> starts = lineStarts(text);
    const int line = std::clamp(position.value(u"line"_s).toInt(), 0, int(starts.size()) - 1);
    const qsizetype start = starts.at(line);
    const qsizetype end = line + 1 < starts.size() ? starts.at(line + 1) - 1 : text.size();
    return std::min(start + qsizetype(position.value(u"character"_s).toInt()), end);
}

QJsonObject positionOf(const QString &text, qsizetype offset)
{
    const QList<qsizetype> starts = lineStarts(text);
    const auto after = std::upper_bound(starts.cbegin(), starts.cend(), offset);
    const auto line = qsizetype(after - starts.cbegin()) - 1;
    return {{u"line"_s, int(line)}, {u"character"_s, int(offset - starts.at(line))}};
}

QJsonObject rangeOf(const QString &text, qsizetype from, qsizetype to)
{
    return {{u"start"_s, positionOf(text, from)}, {u"end"_s, positionOf(text, to)}};
}

QJsonObject lineRange(int line, int from = 0, int to = 0)
{
    return {{u"start"_s, QJsonObject{{u"line"_s, line}, {u"character"_s, from}}},
            {u"end"_s, QJsonObject{{u"line"_s, line}, {u"character"_s, to}}}};
}

/// A Markdown link as written: where it is, and its target without the angle brackets.
struct WrittenLink
{
    qsizetype start = 0;
    qsizetype end = 0;
    qsizetype targetStart = 0;
    qsizetype targetEnd = 0;
    QString target;
    bool embed = false;
};

/// Every Markdown link on the line of `text` from `from` to `to`, as NoteScan finds them.
QList<WrittenLink> linksIn(const QString &text, qsizetype from, qsizetype to)
{
    static const QRegularExpression link(
        uR"((!?)\[(?:[^\[\]]|\[[^\[\]]*\])*\]\(\s*(<[^>]*>|[^\s)]+)(?:\s+(?:"[^"]*"|'[^']*'))?\s*\))"_s);
    QList<WrittenLink> found;
    QRegularExpressionMatchIterator matches = link.globalMatch(text.sliced(from, to - from));
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        WrittenLink each;
        each.start = from + match.capturedStart(0);
        each.end = from + match.capturedEnd(0);
        each.targetStart = from + match.capturedStart(2);
        each.targetEnd = from + match.capturedEnd(2);
        each.target = match.captured(2);
        if (each.target.startsWith(u'<') && each.target.endsWith(u'>')) {
            each.target = each.target.mid(1, each.target.size() - 2);
            ++each.targetStart;
            --each.targetEnd;
        }
        each.embed = !match.captured(1).isEmpty();
        found.append(each);
    }
    return found;
}

std::pair<qsizetype, qsizetype> lineAround(const QString &text, qsizetype offset)
{
    // From -1, lastIndexOf() would search from the end.
    const qsizetype start = offset > 0 ? text.lastIndexOf(u'\n', offset - 1) + 1 : 0;
    const qsizetype newline = text.indexOf(u'\n', offset);
    return {start, newline < 0 ? text.size() : newline};
}

/// The link the offset is in, or touches at either end.
std::optional<WrittenLink> linkAt(const QString &text, qsizetype offset)
{
    const auto [start, end] = lineAround(text, offset);
    for (const WrittenLink &link : linksIn(text, start, end)) {
        if (offset >= link.start && offset <= link.end)
            return link;
    }
    return std::nullopt;
}

bool hasScheme(const QString &target)
{
    static const QRegularExpression scheme(u"^[A-Za-z][A-Za-z0-9+.-]*:"_s);
    return scheme.match(target).hasMatch();
}

/// A heading's text as a link's `#anchor` gives it, in the spelling GitHub uses, so either
/// form finds it.
QString slug(const QString &heading)
{
    QString slugged;
    for (const QChar c : heading.toLower()) {
        if (c.isLetterOrNumber() || c == u'_' || c == u'-')
            slugged.append(c);
        else if (c.isSpace())
            slugged.append(u'-');
    }
    return slugged;
}

/// `text` as an editor holds it: without a byte order mark, and with `\r\n` as `\n`, since the
/// editor keeps both for itself and writes them back.
QString asEdited(QString text)
{
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    return text.replace(u"\r\n"_s, u"\n"_s);
}

/// The edits that make `before` into `after`, as an editor holds them: each changed line, or,
/// when lines come or go, the stretch between what the two start and end with.
QJsonArray editsBetween(const QString &saved, const QString &changed)
{
    const QString before = asEdited(saved);
    const QString after = asEdited(changed);
    const QStringList was = before.split(u'\n');
    const QStringList now = after.split(u'\n');
    QJsonArray edits;
    if (was.size() == now.size()) {
        for (int line = 0; line < was.size(); ++line) {
            if (was.at(line) != now.at(line))
                edits.append(QJsonObject{{u"range"_s, lineRange(line, 0, int(was.at(line).size()))},
                                         {u"newText"_s, now.at(line)}});
        }
        return edits;
    }
    qsizetype head = 0;
    while (head < before.size() && head < after.size() && before.at(head) == after.at(head))
        ++head;
    qsizetype tail = 0;
    while (tail < before.size() - head && tail < after.size() - head &&
           before.at(before.size() - 1 - tail) == after.at(after.size() - 1 - tail))
        ++tail;
    edits.append(QJsonObject{{u"range"_s, rangeOf(before, head, before.size() - tail)},
                             {u"newText"_s, after.sliced(head, after.size() - tail - head)}});
    return edits;
}

/// How a note's body starts, for a hover: its own lines, without front matter.
QString opening(const QString &text)
{
    const QString body = splitFrontMatter(text).body.toString().trimmed();
    QStringList lines = body.split(u'\n');
    if (lines.size() > kHoverLines) {
        lines = lines.first(kHoverLines);
        lines.append(u"..."_s);
    }
    return lines.join(u'\n');
}

} // namespace

LspServer::LspServer(Send send, QString fallbackVault, QObject *parent)
    : QObject(parent), m_send(std::move(send)), m_fallbackVault(std::move(fallbackVault))
{}

LspServer::~LspServer() = default;

void LspServer::receive(const QByteArray &bytes)
{
    m_pending += bytes;
    for (;;) {
        const qsizetype headerEnd = m_pending.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        qsizetype length = -1;
        for (const QByteArray &line : m_pending.first(headerEnd).split('\n')) {
            const QByteArray header = line.trimmed();
            if (header.toLower().startsWith("content-length:"))
                length = header.mid(15).trimmed().toLongLong();
        }
        const qsizetype bodyStart = headerEnd + 4;
        if (length < 0) {
            // A frame without a length cannot be read; what follows starts after it.
            qCWarning(lcVault) << "lsp: a message without Content-Length";
            m_pending.remove(0, bodyStart);
            continue;
        }
        if (m_pending.size() < bodyStart + length)
            return;
        const QByteArray body = m_pending.sliced(bodyStart, length);
        m_pending.remove(0, bodyStart + length);
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(body, &error);
        if (!document.isObject()) {
            qCWarning(lcVault) << "lsp: could not read a message:" << error.errorString();
            fail(QJsonValue::Null, kInvalidRequest, error.errorString());
            continue;
        }
        handle(document.object());
    }
}

void LspServer::write(const QJsonObject &message)
{
    QJsonObject full = message;
    full.insert(u"jsonrpc"_s, u"2.0"_s);
    const QByteArray body = QJsonDocument(full).toJson(QJsonDocument::Compact);
    m_send("Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
}

void LspServer::reply(const QJsonValue &id, const QJsonValue &result)
{
    write({{u"id"_s, id}, {u"result"_s, result}});
}

void LspServer::fail(const QJsonValue &id, int code, const QString &message)
{
    write({{u"id"_s, id}, {u"error"_s, QJsonObject{{u"code"_s, code}, {u"message"_s, message}}}});
}

void LspServer::handle(const QJsonObject &message)
{
    const QString method = message.value(u"method"_s).toString();
    const QJsonObject params = message.value(u"params"_s).toObject();
    const bool request = message.contains(u"id"_s);
    const QJsonValue id = message.value(u"id"_s);

    if (method == u"exit") {
        Q_EMIT exited(m_shutdown ? 0 : 1);
        return;
    }
    if (method == u"initialize") {
        reply(id, initialize(params));
        return;
    }
    if (method == u"shutdown") {
        m_shutdown = true;
        reply(id, QJsonValue::Null);
        return;
    }
    if (!m_index) {
        if (request)
            fail(id, kServerNotInitialized, u"no vault is open"_s);
        return;
    }

    if (method == u"textDocument/didOpen")
        opened(params);
    else if (method == u"textDocument/didChange")
        changed(params);
    else if (method == u"textDocument/didClose")
        closed(params);
    else if (method == u"textDocument/didSave")
        saved(params);
    else if (method == u"textDocument/definition")
        reply(id, definition(params));
    else if (method == u"textDocument/references")
        reply(id, references(params));
    else if (method == u"textDocument/hover")
        reply(id, hover(params));
    else if (method == u"textDocument/completion")
        reply(id, completion(params));
    else if (method == u"textDocument/documentSymbol")
        reply(id, documentSymbols(params));
    else if (method == u"workspace/symbol")
        reply(id, workspaceSymbols(params));
    else if (method == u"textDocument/prepareRename")
        reply(id, prepareRename(params));
    else if (method == u"workspace/executeCommand") {
        QString error;
        if (const std::optional<QJsonValue> result = execute(params, &error))
            reply(id, *result);
        else
            fail(id, kRequestFailed, error);
    } else if (method == u"textDocument/rename") {
        QString error;
        if (const std::optional<QJsonObject> edit = rename(params, &error))
            reply(id, *edit);
        else
            fail(id, kRequestFailed, error);
    } else if (request)
        fail(id, kMethodNotFound, u"jot lsp does not handle %1"_s.arg(method));
}

QJsonObject LspServer::initialize(const QJsonObject &params)
{
    // The client's folder, or the vault around it; else the app's.
    QString root = QUrl(params.value(u"rootUri"_s).toString()).toLocalFile();
    const QJsonArray folders = params.value(u"workspaceFolders"_s).toArray();
    if (!folders.isEmpty())
        root = QUrl(folders.first().toObject().value(u"uri"_s).toString()).toLocalFile();
    if (root.isEmpty())
        root = params.value(u"rootPath"_s).toString();
    for (QDir dir(root); !root.isEmpty();) {
        if (dir.exists(u".jot"_s)) {
            root = dir.absolutePath();
            break;
        }
        if (!dir.cdUp())
            break;
    }
    // Only a vault is read, never whatever folder an editor happens to start in.
    if (root.isEmpty() || !QFileInfo(root + u"/.jot"_s).isDir())
        root = m_fallbackVault;
    open(root);

    const QJsonObject completion{{u"triggerCharacters"_s, QJsonArray{u"("_s, u"#"_s, u"/"_s}}};
    const QJsonObject sync{{u"openClose"_s, true},
                           {u"change"_s, 1},
                           {u"save"_s, QJsonObject{{u"includeText"_s, false}}}};
    return {{u"capabilities"_s,
             QJsonObject{{u"textDocumentSync"_s, sync},
                         {u"definitionProvider"_s, true},
                         {u"referencesProvider"_s, true},
                         {u"hoverProvider"_s, true},
                         {u"completionProvider"_s, completion},
                         {u"documentSymbolProvider"_s, true},
                         {u"workspaceSymbolProvider"_s, true},
                         {u"executeCommandProvider"_s,
                          QJsonObject{{u"commands"_s,
                                       QJsonArray{u"jot.follow"_s, u"jot.daily"_s, u"jot.new"_s,
                                                  u"jot.toggle"_s, u"jot.todos"_s, u"jot.tasks"_s,
                                                  u"jot.search"_s, u"jot.tags"_s, u"jot.diary"_s,
                                                  u"jot.notes"_s, u"jot.todos.apply"_s,
                                                  u"jot.tasks.apply"_s, u"jot.vault"_s,
                                                  u"jot.renameNotebook"_s, u"jot.trash"_s}}}},
                         {u"renameProvider"_s, QJsonObject{{u"prepareProvider"_s, true}}}}},
            {u"serverInfo"_s, QJsonObject{{u"name"_s, u"jot"_s},
                                          {u"version"_s, QCoreApplication::applicationVersion()}}}};
}

void LspServer::open(const QString &root)
{
    if (root.isEmpty() || !QFileInfo(root).isDir()) {
        qCWarning(lcVault) << "lsp: no vault to serve at" << root;
        return;
    }
    m_vault = std::make_unique<Vault>(QDir(root).absolutePath());
    m_index = std::make_unique<VaultIndex>(*m_vault);
    QString error;
    if (!m_index->open(&error)) {
        qCWarning(lcVault) << "lsp: could not open the index:" << error;
        m_index.reset();
        return;
    }
    m_index->refresh();
    if (const std::optional<Layout> layout = Layout::read(*m_vault))
        m_index->setHidden(layout->hidden());
    // Notes change under the server too, from the app, a sync or another editor.
    m_watcher = std::make_unique<VaultWatcher>(*m_vault);
    // A note made or removed elsewhere can mend or break the links of those open.
    connect(m_watcher.get(), &VaultWatcher::changed, this, [this](const QStringList &notes) {
        m_index->update(notes);
        followRenames();
        publishAll();
    });
    connect(m_watcher.get(), &VaultWatcher::ignoreChanged, this, [this] {
        m_index->refresh();
        publishAll();
    });
    m_watcher->start();
    qCInfo(lcVault) << "lsp: serving" << m_vault->root();
}

std::optional<QString> LspServer::pathOf(const QString &uri) const
{
    const QString file = QUrl(uri).toLocalFile();
    if (file.isEmpty())
        return std::nullopt;
    const QString path = QDir(m_vault->root()).relativeFilePath(QFileInfo(file).absoluteFilePath());
    if (path.startsWith(u"../"_s) || QDir::isAbsolutePath(path))
        return std::nullopt;
    return path;
}

QString LspServer::uriOf(const QString &path) const
{
    return QUrl::fromLocalFile(m_vault->absolute(path)).toString();
}

QString LspServer::textOf(const QString &path) const
{
    if (const auto open = m_open.constFind(path); open != m_open.cend())
        return *open;
    QFile file(m_vault->absolute(path));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

std::optional<LspServer::Place> LspServer::placeOf(const QJsonObject &params) const
{
    const std::optional<QString> path =
        pathOf(params.value(u"textDocument"_s).toObject().value(u"uri"_s).toString());
    if (!path)
        return std::nullopt;
    Place place;
    place.path = *path;
    place.text = textOf(*path);
    place.offset = offsetOf(place.text, params.value(u"position"_s).toObject());
    return place;
}

void LspServer::opened(const QJsonObject &params)
{
    const QJsonObject document = params.value(u"textDocument"_s).toObject();
    if (const std::optional<QString> path = pathOf(document.value(u"uri"_s).toString())) {
        m_open.insert(*path, document.value(u"text"_s).toString());
        // A note opened under a new name may be one just renamed.
        followRenames();
        publish(*path);
    }
}

void LspServer::changed(const QJsonObject &params)
{
    const std::optional<QString> path =
        pathOf(params.value(u"textDocument"_s).toObject().value(u"uri"_s).toString());
    const QJsonArray changes = params.value(u"contentChanges"_s).toArray();
    // Sync is whole notes, so the last change is the note.
    if (path && !changes.isEmpty()) {
        m_open.insert(*path, changes.last().toObject().value(u"text"_s).toString());
        publish(*path);
    }
}

void LspServer::closed(const QJsonObject &params)
{
    if (const std::optional<QString> path =
            pathOf(params.value(u"textDocument"_s).toObject().value(u"uri"_s).toString())) {
        m_open.remove(*path);
        // Closed, its warnings go, as the client shows only those of open notes.
        notify(u"textDocument/publishDiagnostics"_s,
               {{u"uri"_s, uriOf(*path)}, {u"diagnostics"_s, QJsonArray()}});
    }
}

void LspServer::saved(const QJsonObject &params)
{
    // Read now, rather than when the watcher settles, so links made in it lead at once.
    if (const std::optional<QString> path =
            pathOf(params.value(u"textDocument"_s).toObject().value(u"uri"_s).toString())) {
        m_index->update({*path});
        publishAll();
    }
}

void LspServer::notify(const QString &method, const QJsonObject &params)
{
    write({{u"method"_s, method}, {u"params"_s, params}});
}

void LspServer::publish(const QString &path)
{
    notify(u"textDocument/publishDiagnostics"_s,
           {{u"uri"_s, uriOf(path)}, {u"diagnostics"_s, diagnostics(path)}});
}

void LspServer::publishAll()
{
    for (auto open = m_open.cbegin(); open != m_open.cend(); ++open)
        publish(open.key());
}

QJsonArray LspServer::diagnostics(const QString &path) const
{
    const QString text = textOf(path);
    const NoteParts parts = splitFrontMatter(text);
    const QList<qsizetype> starts = lineStarts(text);
    // The scan skips code, as the index does; each link is then found on its line for where.
    const NoteScan scan = scanNote(parts.body, bodyFirstLine(text, parts.body));
    QHash<std::pair<int, QString>, int> seen;
    QJsonArray found;
    for (const NoteScan::Link &link : scan.links) {
        QString raw = link.raw;
        if (raw.startsWith(u'<') && raw.endsWith(u'>'))
            raw = raw.mid(1, raw.size() - 2);
        if (hasScheme(raw))
            continue;
        const int line = std::clamp(link.line - 1, 0, int(starts.size()) - 1);
        const qsizetype start = starts.at(line);
        const qsizetype end = line + 1 < starts.size() ? starts.at(line + 1) - 1 : text.size();
        // Its target as written, the nth on the line with that target; else the whole line, as
        // for a reference link's definition.
        int skip = seen[{line, raw}]++;
        QJsonObject range = rangeOf(text, start, end);
        for (const WrittenLink &written : linksIn(text, start, end)) {
            if (written.target == raw && skip-- == 0) {
                range = rangeOf(text, written.targetStart, written.targetEnd);
                break;
            }
        }
        const QString target = m_index->resolve(raw, path);
        QString problem;
        if (target.isEmpty()) {
            problem = tr("No note or file at %1")
                          .arg(QUrl::fromPercentEncoding(raw.section(u'#', 0, 0).toUtf8()));
        } else if (const qsizetype hash = raw.indexOf(u'#');
                   hash >= 0 && Vault::isListed(target) &&
                   !headingLine(target, raw.mid(hash + 1))) {
            problem = tr("%1 has no heading %2")
                          .arg(target == path ? tr("This note") : Vault::titleFromPath(target),
                               QUrl::fromPercentEncoding(raw.mid(hash + 1).toUtf8()));
        }
        if (!problem.isEmpty())
            found.append(QJsonObject{{u"range"_s, range},
                                     {u"severity"_s, kWarning},
                                     {u"source"_s, u"jot"_s},
                                     {u"message"_s, problem}});
    }
    return found;
}

std::optional<int> LspServer::headingLine(const QString &path, const QString &anchor) const
{
    const QString text = textOf(path);
    const NoteParts parts = splitFrontMatter(text);
    const qsizetype bodyStart = parts.body.data() - text.constData();
    const QString wanted = QUrl::fromPercentEncoding(anchor.toUtf8());
    for (const Heading &heading : allHeadingsOf(parts.body)) {
        if (heading.text.compare(wanted, Qt::CaseInsensitive) == 0 ||
            slug(heading.text) == wanted.toLower())
            return positionOf(text, bodyStart + heading.position).value(u"line"_s).toInt();
    }
    return std::nullopt;
}

QJsonValue LspServer::definition(const QJsonObject &params) const
{
    const std::optional<Place> place = placeOf(params);
    if (!place)
        return QJsonValue::Null;
    const std::optional<WrittenLink> link = linkAt(place->text, place->offset);
    if (!link || hasScheme(link->target))
        return QJsonValue::Null;
    const QString target = m_index->resolve(link->target, place->path);
    if (target.isEmpty())
        return QJsonValue::Null;
    int line = 0;
    if (const qsizetype hash = link->target.indexOf(u'#'); hash >= 0) {
        if (const std::optional<int> found = headingLine(target, link->target.mid(hash + 1)))
            line = *found;
    }
    return QJsonObject{{u"uri"_s, uriOf(target)}, {u"range"_s, lineRange(line)}};
}

QJsonValue LspServer::references(const QJsonObject &params) const
{
    const std::optional<Place> place = placeOf(params);
    if (!place)
        return QJsonValue::Null;
    // On a link, what reaches its note; anywhere else, what reaches this note.
    QString target = place->path;
    if (const std::optional<WrittenLink> link = linkAt(place->text, place->offset)) {
        if (hasScheme(link->target))
            return QJsonArray();
        target = m_index->resolve(link->target, place->path);
        if (target.isEmpty())
            return QJsonArray();
    }
    QJsonArray found;
    for (const NoteLink &link : m_index->backlinks(target)) {
        const QString text = textOf(link.source);
        const QList<qsizetype> starts = lineStarts(text);
        const int line = std::clamp(link.line - 1, 0, int(starts.size()) - 1);
        const qsizetype start = starts.at(line);
        const qsizetype end = line + 1 < starts.size() ? starts.at(line + 1) - 1 : text.size();
        // The link itself on its line, else the whole line.
        QJsonObject range = rangeOf(text, start, end);
        for (const WrittenLink &written : linksIn(text, start, end)) {
            if (written.target == link.raw) {
                range = rangeOf(text, written.start, written.end);
                break;
            }
        }
        found.append(QJsonObject{{u"uri"_s, uriOf(link.source)}, {u"range"_s, range}});
    }
    return found;
}

QJsonValue LspServer::hover(const QJsonObject &params) const
{
    const std::optional<Place> place = placeOf(params);
    if (!place)
        return QJsonValue::Null;
    const std::optional<WrittenLink> link = linkAt(place->text, place->offset);
    if (!link || hasScheme(link->target))
        return QJsonValue::Null;
    const QString target = m_index->resolve(link->target, place->path);
    QString shown;
    if (target.isEmpty()) {
        shown = tr("No note yet at %1.").arg(link->target);
    } else {
        const std::optional<NoteInfo> note = m_index->note(target);
        const QString title = note ? note->title : Vault::titleFromPath(target);
        shown = u"**"_s + title + u"**\n\n"_s +
                (Vault::isListed(target) ? opening(textOf(target)) : target);
    }
    return QJsonObject{
        {u"contents"_s, QJsonObject{{u"kind"_s, u"markdown"_s}, {u"value"_s, shown}}},
        {u"range"_s, rangeOf(place->text, link->start, link->end)}};
}

QJsonValue LspServer::completion(const QJsonObject &params) const
{
    const std::optional<Place> place = placeOf(params);
    if (!place)
        return QJsonValue::Null;
    const QString &text = place->text;
    const qsizetype cursor = place->offset;
    const auto [lineStart, lineEnd] = lineAround(text, cursor);
    const QString before = text.sliced(lineStart, cursor - lineStart);
    QJsonArray items;

    // A heading in a link's target, after its `#`.
    static const QRegularExpression anchorTyped(uR"(\]\(<?([^\s)#>]*)#([^\s)>]*)$)"_s);
    if (const QRegularExpressionMatch match = anchorTyped.match(before); match.hasMatch()) {
        const QString note = match.captured(1).isEmpty()
                                 ? place->path
                                 : m_index->resolve(match.captured(1), place->path);
        if (note.isEmpty())
            return QJsonObject{{u"isIncomplete"_s, false}, {u"items"_s, items}};
        const qsizetype from = lineStart + match.capturedStart(2);
        const QString noteText = textOf(note);
        for (const Heading &heading : allHeadingsOf(splitFrontMatter(noteText).body)) {
            const QString anchor = QString::fromUtf8(QUrl::toPercentEncoding(heading.text, "-_."));
            items.append(
                QJsonObject{{u"label"_s, heading.text},
                            {u"kind"_s, kCompletionReference},
                            {u"filterText"_s, match.captured(2)},
                            {u"textEdit"_s, QJsonObject{{u"range"_s, rangeOf(text, from, cursor)},
                                                        {u"newText"_s, anchor}}}});
        }
        return QJsonObject{{u"isIncomplete"_s, false}, {u"items"_s, items}};
    }

    // A note for the link whose target is being typed. The server ranks them, so the client is
    // given its own typing as each one's filter and asks again as it changes.
    if (const std::optional<markdownedit::LinkTargetQuery> query =
            markdownedit::linkTargetAt(text, cursor)) {
        qsizetype end = cursor;
        while (end < lineEnd && text.at(end) != u')' && text.at(end) != u'#' &&
               !text.at(end).isSpace())
            ++end;
        const bool closed = end < lineEnd && (text.at(end) == u')' || text.at(end) == u'#');
        const bool unnamed = query->labelStart == query->labelEnd;
        QList<std::pair<int, NoteInfo>> ranked;
        for (const NoteInfo &note : m_index->shownIn({})) {
            if (note.path == place->path)
                continue;
            std::optional<int> best;
            for (const QString &name : QStringList{note.title, note.path} + note.aliases) {
                const std::optional<int> score =
                    query->text.isEmpty() ? std::optional<int>(0) : fuzzyScore(query->text, name);
                if (score && (!best || *score > *best))
                    best = score;
            }
            if (best)
                ranked.append({*best, note});
        }
        std::stable_sort(ranked.begin(), ranked.end(),
                         [](const auto &a, const auto &b) { return a.first > b.first; });
        if (ranked.size() > kListed)
            ranked.resize(kListed);
        int rank = 0;
        for (const auto &[score, note] : std::as_const(ranked)) {
            QJsonObject item{{u"label"_s, note.title},
                             {u"kind"_s, kCompletionFile},
                             {u"detail"_s, note.path},
                             {u"sortText"_s, u"%1"_s.arg(rank++, 4, 10, QChar(u'0'))},
                             {u"filterText"_s, query->text},
                             {u"textEdit"_s,
                              QJsonObject{{u"range"_s, rangeOf(text, query->start, end)},
                                          {u"newText"_s, Vault::linkTarget(place->path, note.path) +
                                                             (closed ? QString() : u")"_s)}}}};
            // A link with no words yet takes the note's title, as in the app.
            if (unnamed)
                item.insert(u"additionalTextEdits"_s,
                            QJsonArray{QJsonObject{
                                {u"range"_s, rangeOf(text, query->labelStart, query->labelEnd)},
                                {u"newText"_s, note.title}}});
            items.append(item);
        }
        return QJsonObject{{u"isIncomplete"_s, true}, {u"items"_s, items}};
    }

    // A tag, as the index reads them: `#` at the start of a line or after a space.
    static const QRegularExpression tagTyped(uR"((?:^|(?<=[\s(,]))#([\p{L}\p{N}_/-]*)$)"_s);
    if (const QRegularExpressionMatch match = tagTyped.match(before); match.hasMatch()) {
        const qsizetype from = lineStart + match.capturedStart(1);
        for (const QString &tag : m_index->tags()) {
            items.append(
                QJsonObject{{u"label"_s, tag},
                            {u"kind"_s, kCompletionKeyword},
                            {u"textEdit"_s, QJsonObject{{u"range"_s, rangeOf(text, from, cursor)},
                                                        {u"newText"_s, tag}}}});
        }
        return QJsonObject{{u"isIncomplete"_s, false}, {u"items"_s, items}};
    }
    return QJsonObject{{u"isIncomplete"_s, false}, {u"items"_s, items}};
}

QJsonValue LspServer::documentSymbols(const QJsonObject &params) const
{
    const std::optional<QString> path =
        pathOf(params.value(u"textDocument"_s).toObject().value(u"uri"_s).toString());
    if (!path)
        return QJsonValue::Null;
    const QString text = textOf(*path);
    const NoteParts parts = splitFrontMatter(text);
    const qsizetype bodyStart = parts.body.data() - text.constData();
    const QList<Heading> headings = headingsOf(parts.body);

    // Nested by level: each heading holds the deeper ones after it, up to the next of its level.
    struct Node
    {
        QJsonObject symbol;
        int level = 0;
        QJsonArray children;
    };
    QList<Node> open;
    QJsonArray top;
    const auto close = [&open, &top] {
        Node node = open.takeLast();
        node.symbol.insert(u"children"_s, node.children);
        if (open.isEmpty())
            top.append(node.symbol);
        else
            open.last().children.append(node.symbol);
    };
    for (const Heading &heading : headings) {
        while (!open.isEmpty() && open.last().level >= heading.level)
            close();
        const qsizetype start = bodyStart + heading.position;
        const qsizetype newline = text.indexOf(u'\n', start);
        const QJsonObject range = rangeOf(text, start, newline < 0 ? text.size() : newline);
        open.append({QJsonObject{{u"name"_s, heading.text},
                                 {u"kind"_s, kSymbolString},
                                 {u"range"_s, range},
                                 {u"selectionRange"_s, range}},
                     heading.level,
                     {}});
    }
    while (!open.isEmpty())
        close();
    return top;
}

QString LspServer::renamed(const Place &place) const
{
    if (const std::optional<WrittenLink> link = linkAt(place.text, place.offset)) {
        if (hasScheme(link->target))
            return {};
        return m_index->resolve(link->target, place.path);
    }
    return place.path;
}

QJsonValue LspServer::prepareRename(const QJsonObject &params) const
{
    const std::optional<Place> place = placeOf(params);
    if (!place)
        return QJsonValue::Null;
    const QString note = renamed(*place);
    // Only a note is renamed here, with its links; a notebook or an attachment is moved in the
    // app.
    if (note.isEmpty() || !Vault::isListed(note) || Vault::isDataFile(note))
        return QJsonValue::Null;
    const std::optional<WrittenLink> link = linkAt(place->text, place->offset);
    const std::optional<NoteInfo> info = m_index->note(note);
    return QJsonObject{{u"range"_s, link ? rangeOf(place->text, link->start, link->end)
                                         : rangeOf(place->text, place->offset, place->offset)},
                       {u"placeholder"_s, info ? info->title : Vault::titleFromPath(note)}};
}

std::optional<QJsonObject> LspServer::rename(const QJsonObject &params, QString *error)
{
    const std::optional<Place> place = placeOf(params);
    const QString from = place ? renamed(*place) : QString();
    if (from.isEmpty() || !Vault::isListed(from) || Vault::isDataFile(from)) {
        *error = tr("Only a note can be renamed here");
        return std::nullopt;
    }
    // A vault from a newer Jot is only read, as core's moves refuse it.
    if (!m_vault->writable()) {
        *error = tr("This vault is from a newer Jot, so this one only reads it");
        return std::nullopt;
    }
    const QString wanted = params.value(u"newName"_s).toString().trimmed();
    const QString name = Vault::fileNameFor(wanted);
    if (wanted.isEmpty() || name.isEmpty()) {
        *error = tr("A note needs a name");
        return std::nullopt;
    }
    // It keeps its notebook: the new name is a title, not a place.
    const QString folder = from.contains(u'/') ? from.section(u'/', 0, -2) : QString();
    const QString to = (folder.isEmpty() ? QString() : folder + u'/') + name + u".md"_s;
    if (to == from) {
        *error = tr("%1 already has that name").arg(Vault::titleFromPath(from));
        return std::nullopt;
    }
    // A name differing only in case is the note's own file where names ignore case, and still a
    // rename; where they do not, it may be another note.
    const QFileInfo there(m_vault->absolute(to));
    if (there.exists() &&
        there.canonicalFilePath() != QFileInfo(m_vault->absolute(from)).canonicalFilePath()) {
        *error = tr("There is already a note called %1").arg(Vault::titleFromPath(to));
        return std::nullopt;
    }

    const ReadNote read = [this](const QString &path, QString *why) -> std::optional<QString> {
        if (m_open.contains(path))
            return m_open.value(path);
        return notefile::read(m_vault->absolute(path), why);
    };
    std::optional<QList<std::pair<QString, QString>>> rewrites =
        renameRewrites(*m_index, from, to, read, error);
    if (!rewrites)
        return std::nullopt;
    // The title key holds what the file name cannot; when the name can, it goes, as in the app.
    const std::optional<QString> own = read(from, error);
    if (!own)
        return std::nullopt;
    QString ownText = *own;
    for (const auto &[path, text] : std::as_const(*rewrites)) {
        if (path == from)
            ownText = text;
    }
    ownText = withTitleFor(ownText, to, wanted);
    rewrites->removeIf([&from](const auto &each) { return each.first == from; });
    if (ownText != *own)
        rewrites->append({from, ownText});

    // Each note's edits, under its name before the move; then the note and its attachments move.
    QJsonArray changes;
    for (const auto &[path, text] : std::as_const(*rewrites)) {
        const std::optional<QString> was = read(path, error);
        if (!was)
            return std::nullopt;
        changes.append(
            QJsonObject{{u"textDocument"_s,
                         QJsonObject{{u"uri"_s, uriOf(path)}, {u"version"_s, QJsonValue::Null}}},
                        {u"edits"_s, editsBetween(*was, text)}});
    }
    changes.append(QJsonObject{
        {u"kind"_s, u"rename"_s}, {u"oldUri"_s, uriOf(from)}, {u"newUri"_s, uriOf(to)}});
    if (QFileInfo(m_vault->absolute(Vault::assetsFolderFor(from))).isDir())
        changes.append(QJsonObject{{u"kind"_s, u"rename"_s},
                                   {u"oldUri"_s, uriOf(Vault::assetsFolderFor(from))},
                                   {u"newUri"_s, uriOf(Vault::assetsFolderFor(to))}});
    // The editor moves the files, or may not; Jot's own record of them, its history and layout,
    // follows once the note is seen to have moved.
    m_renaming.insert(from, to);
    return QJsonObject{{u"documentChanges"_s, changes}};
}

void LspServer::followRenames()
{
    for (auto each = m_renaming.begin(); each != m_renaming.end();) {
        const QString &from = each.key();
        const QString &to = each.value();
        if (QFileInfo::exists(m_vault->absolute(from)) ||
            !QFileInfo::exists(m_vault->absolute(to))) {
            ++each;
            continue;
        }
        if (!m_vault->moveHistory(from, to))
            qCWarning(lcVault) << "lsp: could not move the history of" << from;
        QString why;
        if (!Layout::follow(*m_vault, from, to, &why))
            qCWarning(lcVault) << "lsp: could not update the layout after renaming" << from << why;
        each = m_renaming.erase(each);
    }
}

QJsonObject LspServer::madeNote(const QString &path)
{
    m_index->update({path});
    const std::optional<NoteInfo> note = m_index->note(path);
    return {{u"uri"_s, uriOf(path)}, {u"title"_s, note ? note->title : Vault::titleFromPath(path)}};
}

std::optional<QJsonValue> LspServer::execute(const QJsonObject &params, QString *error)
{
    const QString command = params.value(u"command"_s).toString();
    // Arguments are optional, and most commands need none.
    const QJsonObject args = params.value(u"arguments"_s).toArray().at(0).toObject();
    const QDateTime now = QDateTime::currentDateTime();

    if (command == u"jot.follow")
        return follow(args, error);
    if (command == u"jot.toggle")
        return toggle(args, error);
    if (command == u"jot.todos.apply" || command == u"jot.tasks.apply")
        return applyTasks(args, error);
    if (command == u"jot.daily") {
        // A day as YYYY-MM-DD, or days from today, as -1 for yesterday.
        const QDate day = args.contains(u"date"_s)
                              ? QDate::fromString(args.value(u"date"_s).toString(), Qt::ISODate)
                              : now.date().addDays(args.value(u"offset"_s).toInt());
        if (!day.isValid()) {
            *error = tr("%1 is not a day").arg(args.value(u"date"_s).toString());
            return std::nullopt;
        }
        const std::optional<QString> path =
            makeDailyNote(*m_vault, day, QDateTime(day, now.time()), error);
        if (!path)
            return std::nullopt;
        return madeNote(*path);
    }
    if (command == u"jot.new") {
        const QString title = args.value(u"title"_s).toString().trimmed();
        if (title.isEmpty()) {
            *error = tr("A note needs a name");
            return std::nullopt;
        }
        const std::optional<QString> path =
            m_vault->createNote(args.value(u"folder"_s).toString(), title, now.toUTC(), error);
        if (!path)
            return std::nullopt;
        return madeNote(*path);
    }
    // jot.tasks is jot.todos's old name, kept for editors that use it.
    if (command == u"jot.todos" || command == u"jot.tasks") {
        const std::optional<ToDoView> view = toDoView(args.value(u"view"_s).toString(u"all"_s));
        if (!view) {
            *error = tr("A view is one of %1").arg(Settings::toDoViews().join(u", "_s));
            return std::nullopt;
        }
        QString tag = args.value(u"tag"_s).toString();
        if (tag.startsWith(u'#'))
            tag.remove(0, 1);
        QJsonArray found;
        // A priority from 1, urgent, to 4, or 0 for none; any when not given.
        const std::optional<int> priority = args.contains(u"priority"_s)
                                                ? std::optional(args.value(u"priority"_s).toInt())
                                                : std::nullopt;
        QList<ToDo> list;
        // A search, as jot todos takes one, which the view, tag and priority narrow.
        if (const QString text = args.value(u"query"_s).toString(); !text.trimmed().isEmpty()) {
            const std::optional<SearchQuery> query = readSearch(
                *view == ToDoView::Done || *view == ToDoView::Cancelled ? u"is:done "_s + text
                                                                        : text,
                now.date(), error);
            if (!query)
                return std::nullopt;
            list = searchToDosIn(*m_index, *query, *view, now.date(), tag, priority,
                                 inboxPath(*m_vault));
        } else {
            list = toDos(*m_index, *view, now.date(), tag, priority);
        }
        for (const ToDo &each : std::as_const(list))
            found.append(QJsonObject{{u"uri"_s, uriOf(each.path)},
                                     {u"line"_s, each.line - 1},
                                     {u"title"_s, each.title},
                                     {u"note"_s, each.note},
                                     {u"due"_s, each.due},
                                     {u"priority"_s, each.priority},
                                     {u"text"_s, each.text},
                                     // A ticked one need not have its day written.
                                     {u"done"_s, each.checked || *view == ToDoView::Done ||
                                                     *view == ToDoView::Cancelled},
                                     {u"cancelled"_s, each.cancelled}});
        return found;
    }
    if (command == u"jot.search") {
        static const QRegularExpression marks(u"</?mark>"_s);
        // Read as the app and jot search read it, saying what it cannot.
        const std::optional<SearchQuery> query =
            readSearch(args.value(u"query"_s).toString(), now.date(), error);
        if (!query)
            return std::nullopt;
        QJsonArray found;
        for (const SearchHit &hit : m_index->search(*query))
            found.append(QJsonObject{{u"uri"_s, uriOf(hit.path)},
                                     {u"title"_s, hit.title},
                                     {u"snippet"_s, QString(hit.snippet).remove(marks)}});
        return found;
    }
    if (command == u"jot.tags") {
        // Every tag with its count, or the notes with the one given.
        QJsonArray found;
        QString tag = args.value(u"tag"_s).toString();
        if (tag.startsWith(u'#'))
            tag.remove(0, 1);
        if (tag.isEmpty()) {
            for (const TagCount &each : m_index->tagCounts())
                found.append(QJsonObject{{u"tag"_s, each.tag}, {u"notes"_s, each.notes}});
            return found;
        }
        for (const QString &path : m_index->tagged(tag)) {
            const std::optional<NoteInfo> note = m_index->note(path);
            found.append(
                QJsonObject{{u"uri"_s, uriOf(path)},
                            {u"title"_s, note ? note->title : Vault::titleFromPath(path)}});
        }
        return found;
    }
    if (command == u"jot.notes") {
        // Every note listed, with the target a link to it is written with from `from`.
        const std::optional<QString> from = pathOf(args.value(u"from"_s).toString());
        QJsonArray found;
        for (const NoteInfo &note : m_index->shownIn({})) {
            QJsonObject each{{u"uri"_s, uriOf(note.path)},
                             {u"title"_s, note.title},
                             {u"path"_s, note.path},
                             {u"aliases"_s, QJsonArray::fromStringList(note.aliases)}};
            if (from)
                each.insert(u"link"_s, Vault::linkTarget(*from, note.path));
            found.append(each);
        }
        return found;
    }
    if (command == u"jot.vault")
        return QJsonObject{{u"root"_s, m_vault->root()}, {u"daily"_s, dailyFolder(*m_vault)}};
    if (command == u"jot.trash") {
        // A note moved to the vault's trash, as the app and jot rm do, so it can come back.
        const std::optional<QString> path = pathOf(args.value(u"uri"_s).toString());
        if (!path || !Vault::isListed(*path) || Vault::isDataFile(*path) ||
            path->startsWith(u'.') || path->contains(u"/."_s) ||
            !QFileInfo(m_vault->absolute(*path)).isFile()) {
            *error = tr("That is not a note in the vault");
            return std::nullopt;
        }
        if (!m_vault->writable()) {
            *error = tr("This vault is from a newer Jot, so this one only reads it");
            return std::nullopt;
        }
        QStringList sharing = m_index->sourcesLinkingInto(Vault::assetsFolderFor(*path));
        sharing.removeAll(*path);
        QString location;
        if (!m_vault->trashNote(*path, error, !sharing.isEmpty(), &location))
            return std::nullopt;
        m_index->refresh();
        return QJsonObject{{u"path"_s, *path}, {u"trash"_s, location}};
    }
    if (command == u"jot.renameNotebook") {
        // A notebook by its path from the vault's top, renamed with every link into it, as the
        // app does; textDocument/rename does notes.
        const QString from = QDir::cleanPath(args.value(u"path"_s).toString());
        const QString typed = args.value(u"name"_s).toString().trimmed();
        if (from.isEmpty() || from == u"." || from.startsWith(u'.') ||
            !QFileInfo(m_vault->absolute(from)).isDir()) {
            *error = tr("%1 is not a notebook").arg(from);
            return std::nullopt;
        }
        // A name valid on every disk and sync service, as the app makes it.
        const QString name = Vault::fileNameFor(typed);
        if (typed.contains(u'/') || name.isEmpty() || name.startsWith(u'.')) {
            *error = tr("A notebook needs a name without / that does not start with .");
            return std::nullopt;
        }
        // The editor holds what it has not saved; written beneath it, the edits would be lost.
        QStringList touched = m_index->sourcesLinkingInto(from);
        for (auto open = m_open.cbegin(); open != m_open.cend(); ++open) {
            const bool affected =
                open.key().startsWith(from + u'/') || touched.contains(open.key());
            if (affected && notefile::read(m_vault->absolute(open.key()), error) != open.value()) {
                *error = tr("Save %1 first, as renaming the notebook rewrites it")
                             .arg(Vault::titleFromPath(open.key()));
                return std::nullopt;
            }
        }
        const QString parent = from.contains(u'/') ? from.section(u'/', 0, -2) : QString();
        const QString to = parent.isEmpty() ? name : parent + u'/' + name;
        const std::optional<QStringList> written =
            moveNotebook(*m_vault, *m_index, from, to, error);
        if (!written)
            return std::nullopt;
        QJsonArray rewritten;
        for (const QString &path : *written)
            rewritten.append(uriOf(path));
        return QJsonObject{{u"path"_s, to}, {u"rewritten"_s, rewritten}};
    }
    if (command == u"jot.diary") {
        // The daily notes, newest first, as their names are their days.
        QList<NoteInfo> days = m_index->notesIn(dailyFolder(*m_vault));
        std::ranges::sort(days,
                          [](const NoteInfo &a, const NoteInfo &b) { return a.path > b.path; });
        QJsonArray found;
        for (const NoteInfo &note : std::as_const(days))
            found.append(QJsonObject{{u"uri"_s, uriOf(note.path)}, {u"title"_s, note.title}});
        return found;
    }
    *error = tr("jot lsp has no command %1").arg(command);
    return std::nullopt;
}

std::optional<SearchQuery> LspServer::readSearch(const QString &text, const QDate &today,
                                                 QString *error) const
{
    const SearchQuery query = parseSearch(text, today, m_index->propertyKeys());
    if (query.problems.isEmpty())
        return query;
    QStringList said;
    for (const SearchProblem &problem : query.problems)
        said << tr("%1: %2").arg(text.mid(problem.start, problem.length), problem.message);
    *error = said.join(u"; "_s);
    return std::nullopt;
}

std::optional<QJsonValue> LspServer::follow(const QJsonObject &where, QString *error)
{
    const std::optional<Place> place = placeOf(where);
    if (!place) {
        *error = tr("That is not a note in the vault");
        return std::nullopt;
    }
    const std::optional<WrittenLink> link = linkAt(place->text, place->offset);
    if (!link)
        return QJsonValue::Null;
    // A web page, or a file that is not a note, opens in its own program.
    if (hasScheme(link->target))
        return QJsonObject{{u"url"_s, link->target}};
    QString target = m_index->resolve(link->target, place->path);
    if (!target.isEmpty() && !Vault::isListed(target))
        return QJsonObject{{u"url"_s, uriOf(target)}};
    bool made = false;
    if (target.isEmpty()) {
        // A link to a note not there yet makes it, where the link says, as in the app.
        const std::optional<QString> wanted = Vault::notePathForLink(link->target, place->path);
        if (!wanted || QFileInfo::exists(m_vault->absolute(*wanted))) {
            *error = tr("%1 is not a note Jot can make").arg(link->target);
            return std::nullopt;
        }
        const QString folder = wanted->contains(u'/') ? wanted->section(u'/', 0, -2) : QString();
        const std::optional<QString> created = m_vault->createNote(
            folder, Vault::titleFromPath(*wanted), QDateTime::currentDateTimeUtc(), error);
        if (!created)
            return std::nullopt;
        target = *created;
        made = true;
    }
    QJsonObject result = madeNote(target);
    int line = 0;
    if (const qsizetype hash = link->target.indexOf(u'#'); hash >= 0) {
        if (const std::optional<int> found = headingLine(target, link->target.mid(hash + 1)))
            line = *found;
    }
    result.insert(u"line"_s, line);
    result.insert(u"made"_s, made);
    return result;
}

std::optional<QJsonValue> LspServer::toggle(const QJsonObject &where, QString *error)
{
    const std::optional<QString> path =
        pathOf(where.value(u"textDocument"_s).toObject().value(u"uri"_s).toString());
    if (!path) {
        *error = tr("That is not a note in the vault");
        return std::nullopt;
    }
    if (!m_vault->writable()) {
        *error = tr("This vault is from a newer Jot, so this one only reads it");
        return std::nullopt;
    }
    const QString text = textOf(*path);
    const NoteParts parts = splitFrontMatter(text);
    const QList<NoteScan::Task> tasks = scanNote(parts.body, bodyFirstLine(text, parts.body)).tasks;
    const int asked = where.value(u"position"_s).toObject().value(u"line"_s).toInt() + 1;
    auto at = std::ranges::find(tasks, asked, &NoteScan::Task::line);
    // Given what it says, as from a list made before the note changed, it is the one that says
    // that, when only one does.
    if (const QString said = where.value(u"text"_s).toString();
        !said.isEmpty() && (at == tasks.cend() || at->text != said)) {
        at = tasks.cend();
        for (auto each = tasks.cbegin(); each != tasks.cend(); ++each) {
            if (each->text != said)
                continue;
            if (at != tasks.cend())
                return QJsonValue::Null;
            at = each;
        }
    }
    if (at == tasks.cend())
        return QJsonValue::Null;
    const int line = at->line;

    // How far each to-do is indented, so a parent is the nearest one above with less.
    const QStringList lines = text.split(u'\n');
    const auto indent = [&lines](int taskLine) {
        int width = 0;
        for (const QChar c : lines.value(taskLine - 1)) {
            if (c == u' ')
                ++width;
            else if (c == u'\t')
                width += 4;
            else
                break;
        }
        return width;
    };
    QHash<int, bool> done;
    for (const NoteScan::Task &task : tasks)
        done.insert(task.line, task.done);
    done.insert(line, !at->done);
    std::optional<QString> after = setTaskDone(text, line, !at->done, at->text);
    if (!after)
        return QJsonValue::Null;

    // Up the list, each parent is done when all its own to-dos are. Ticking a repeating one adds
    // its next below the parents, so their lines hold.
    for (auto child = at; child != tasks.cbegin();) {
        const int depth = indent(child->line);
        auto parent = child;
        while (parent != tasks.cbegin()) {
            --parent;
            if (indent(parent->line) < depth)
                break;
        }
        if (indent(parent->line) >= depth)
            break;
        bool all = true;
        for (auto each = std::next(parent);
             each != tasks.cend() && indent(each->line) > indent(parent->line); ++each)
            all = all && done.value(each->line);
        if (all != done.value(parent->line)) {
            if (const std::optional<QString> changed =
                    setTaskDone(*after, parent->line, all, parent->text))
                after = changed;
            done.insert(parent->line, all);
        }
        child = parent;
    }
    return QJsonObject{
        {u"edit"_s,
         QJsonObject{{u"changes"_s, QJsonObject{{uriOf(*path), editsBetween(text, *after)}}}}}};
}

std::optional<QJsonValue> LspServer::applyTasks(const QJsonObject &args, QString *error)
{
    if (!m_vault->writable()) {
        *error = tr("This vault is from a newer Jot, so this one only reads it");
        return std::nullopt;
    }
    struct Change
    {
        int line = 0;
        QString text;
        std::optional<QString> words;
        std::optional<bool> done;
        bool remove = false;
        QJsonObject asked;
    };
    QMap<QString, QList<Change>> byNote;
    QJsonArray missed;
    for (const QJsonValue &each : args.value(u"changes"_s).toArray()) {
        const QJsonObject change = each.toObject();
        const std::optional<QString> path = pathOf(change.value(u"uri"_s).toString());
        // Without its words, a to-do cannot be told from another that came to its line since.
        if (!path || change.value(u"text"_s).toString().trimmed().isEmpty()) {
            missed.append(change);
            continue;
        }
        Change made;
        made.line = change.value(u"line"_s).toInt() + 1;
        made.text = change.value(u"text"_s).toString();
        if (change.contains(u"words"_s))
            made.words = change.value(u"words"_s).toString();
        if (change.contains(u"done"_s))
            made.done = change.value(u"done"_s).toBool();
        made.remove = change.value(u"remove"_s).toBool();
        made.asked = change;
        byNote[*path].append(made);
    }

    // Each note's changes from its end up, so the lines above each still hold.
    QMap<QString, std::pair<QString, QString>> written;
    for (auto note = byNote.begin(); note != byNote.end(); ++note) {
        const QString before = textOf(note.key());
        QString now = before;
        std::ranges::sort(*note, [](const Change &a, const Change &b) { return a.line > b.line; });
        for (const Change &change : std::as_const(*note)) {
            std::optional<QString> next;
            if (change.remove) {
                next = removeTask(now, change.line, change.text);
            } else {
                next = now;
                QString says = change.text;
                if (change.words && *change.words != change.text) {
                    next = setTaskText(now, change.line, change.text, *change.words);
                    says = *change.words;
                }
                if (next && change.done)
                    next = setTaskDone(*next, change.line, *change.done, says);
            }
            if (next)
                now = *next;
            else
                missed.append(change.asked);
        }
        if (now != before)
            written.insert(note.key(), {before, now});
    }

    // New ones go to the inbox, as `jot add` reads them.
    const QStringList typed = args.value(u"add"_s).toVariant().toStringList();
    if (!typed.isEmpty()) {
        const QString inbox = inboxPath(*m_vault);
        const QString before = written.contains(inbox) ? written.value(inbox).first : textOf(inbox);
        QString now = written.contains(inbox) ? written.value(inbox).second : before;
        for (const QString &each : typed) {
            const QuickTask task = readQuickTask(each, QDateTime::currentDateTime());
            if (task.title.isEmpty())
                missed.append(QJsonObject{{u"add"_s, each}});
            else
                now = withTaskAdded(now, task.line);
        }
        if (now != before)
            written.insert(inbox, {before, now});
    }

    QJsonArray changes;
    for (auto each = written.cbegin(); each != written.cend(); ++each) {
        const QString &path = each.key();
        // A note not there yet, as an inbox nothing was added to, is made first.
        if (!m_open.contains(path) && !QFileInfo::exists(m_vault->absolute(path)))
            changes.append(QJsonObject{{u"kind"_s, u"create"_s},
                                       {u"uri"_s, uriOf(path)},
                                       {u"options"_s, QJsonObject{{u"ignoreIfExists"_s, true}}}});
        changes.append(
            QJsonObject{{u"textDocument"_s,
                         QJsonObject{{u"uri"_s, uriOf(path)}, {u"version"_s, QJsonValue::Null}}},
                        {u"edits"_s, editsBetween(each->first, each->second)}});
    }
    return QJsonObject{{u"edit"_s, QJsonObject{{u"documentChanges"_s, changes}}},
                       {u"missed"_s, missed}};
}

QJsonValue LspServer::workspaceSymbols(const QJsonObject &params) const
{
    const QString query = params.value(u"query"_s).toString();
    QList<std::pair<int, NoteInfo>> ranked;
    for (const NoteInfo &note : m_index->shownIn({})) {
        std::optional<int> best;
        for (const QString &name : QStringList{note.title} + note.aliases) {
            const std::optional<int> score =
                query.isEmpty() ? std::optional<int>(0) : fuzzyScore(query, name);
            if (score && (!best || *score > *best))
                best = score;
        }
        if (best)
            ranked.append({*best, note});
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const auto &a, const auto &b) { return a.first > b.first; });
    QJsonArray found;
    for (const auto &[score, note] : std::as_const(ranked)) {
        if (found.size() == kListed)
            break;
        found.append(
            QJsonObject{{u"name"_s, note.title},
                        {u"kind"_s, kSymbolFile},
                        {u"containerName"_s,
                         note.path.contains(u'/') ? note.path.section(u'/', 0, -2) : QString()},
                        {u"location"_s,
                         QJsonObject{{u"uri"_s, uriOf(note.path)}, {u"range"_s, lineRange(0)}}}});
    }
    return found;
}

} // namespace jot::cli
