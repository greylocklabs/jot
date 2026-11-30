#include "LspServer.h"

#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>

using namespace Qt::StringLiterals;
using namespace jot;

class TestLsp : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();
    void speaksTheProtocol();
    void findsTheVaultAroundTheFolder();
    void followsLinks();
    void findsBacklinks();
    void showsTheLinkedNote();
    void completesLinkTargets();
    void completesHeadingsAndTags();
    void listsHeadingsAndNotes();
    void followsChangesOnDisk();
    void warnsOfBrokenLinks();
    void renamesANote();
    void refusesARenameThatCannotBe();
    void followsAndMakesNotes();
    void ticksToDosAndTheirParents();
    void listsForThePlugin();
    void editsToDosFromAList();

private:
    /// Sends a request and gives its response, or a notification and gives nothing.
    QJsonObject send(const QString &method, const QJsonObject &params, bool request = true);
    /// Every message the server sent since the last look, unframed, but for the diagnostics it
    /// published, which are kept in m_diagnostics.
    QList<QJsonObject> sent();
    /// The messages of the warnings last published for `path`, after reading what was sent.
    QStringList warnings(const QString &path);
    QJsonObject start(const QString &folder = {});
    QString uri(const QString &path) const;
    /// Opens `path` in the client with `text`, unsaved.
    void open(const QString &path, const QString &text);
    static QJsonObject position(int line, int character);
    QJsonObject at(const QString &uriPath, const QString &text, const QString &before);

    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_root;
    std::unique_ptr<cli::LspServer> m_server;
    QByteArray m_out;
    QHash<QString, QJsonArray> m_diagnostics;
    int m_id = 0;
};

void TestLsp::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    // The index is kept in the cache folder, which must never be the real one.
    qputenv("XDG_CACHE_HOME", m_dir->filePath(u"cache"_s).toUtf8());
    m_root = m_dir->filePath(u"Notes"_s);
    const QString sample = QStringLiteral(JOT_SAMPLE_VAULT);
    QDirIterator files(sample, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString from = files.next();
        if (from.contains(u"/.jot/"_s) && !from.endsWith(u"/vault.yaml"_s))
            continue;
        const QString to = m_root + from.mid(sample.size());
        QVERIFY(QDir().mkpath(QFileInfo(to).path()));
        QVERIFY(QFile::copy(from, to));
    }
    m_out.clear();
    m_diagnostics.clear();
    m_id = 0;
    m_server =
        std::make_unique<cli::LspServer>([this](const QByteArray &bytes) { m_out += bytes; });
}

void TestLsp::cleanup()
{
    m_server.reset();
}

QList<QJsonObject> TestLsp::sent()
{
    QList<QJsonObject> messages;
    while (!m_out.isEmpty()) {
        const qsizetype headerEnd = m_out.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            break;
        const qsizetype length = m_out.first(headerEnd).split(':').value(1).trimmed().toLongLong();
        const QJsonObject message =
            QJsonDocument::fromJson(m_out.sliced(headerEnd + 4, length)).object();
        m_out.remove(0, headerEnd + 4 + length);
        if (message.value(u"method"_s) == u"textDocument/publishDiagnostics"_s) {
            const QJsonObject params = message.value(u"params"_s).toObject();
            m_diagnostics.insert(params.value(u"uri"_s).toString(),
                                 params.value(u"diagnostics"_s).toArray());
        } else {
            messages.append(message);
        }
    }
    return messages;
}

QStringList TestLsp::warnings(const QString &path)
{
    sent();
    QStringList messages;
    for (const QJsonValue &each : m_diagnostics.value(uri(path)))
        messages.append(each.toObject().value(u"message"_s).toString());
    return messages;
}

QJsonObject TestLsp::send(const QString &method, const QJsonObject &params, bool request)
{
    QJsonObject message{{u"jsonrpc"_s, u"2.0"_s}, {u"method"_s, method}, {u"params"_s, params}};
    if (request)
        message.insert(u"id"_s, ++m_id);
    const QByteArray body = QJsonDocument(message).toJson(QJsonDocument::Compact);
    m_server->receive("Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
    const QList<QJsonObject> replies = sent();
    return replies.isEmpty() ? QJsonObject() : replies.last();
}

QString TestLsp::uri(const QString &path) const
{
    return QUrl::fromLocalFile(m_root + u'/' + path).toString();
}

QJsonObject TestLsp::start(const QString &folder)
{
    const QJsonObject reply =
        send(u"initialize"_s,
             {{u"rootUri"_s, QUrl::fromLocalFile(folder.isEmpty() ? m_root : folder).toString()},
              {u"capabilities"_s, QJsonObject()}});
    send(u"initialized"_s, {}, false);
    return reply;
}

void TestLsp::open(const QString &path, const QString &text)
{
    send(u"textDocument/didOpen"_s,
         {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(path)},
                                          {u"languageId"_s, u"markdown"_s},
                                          {u"version"_s, 1},
                                          {u"text"_s, text}}}},
         false);
}

QJsonObject TestLsp::position(int line, int character)
{
    return {{u"line"_s, line}, {u"character"_s, character}};
}

/// Params for the place in `text`, open as `path`, just after the first `before`.
QJsonObject TestLsp::at(const QString &path, const QString &text, const QString &before)
{
    const qsizetype offset = text.indexOf(before) + before.size();
    const qsizetype lineStart = offset > 0 ? text.lastIndexOf(u'\n', offset - 1) + 1 : 0;
    return {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(path)}}},
            {u"position"_s, QJsonObject{{u"line"_s, int(text.first(lineStart).count(u'\n'))},
                                        {u"character"_s, int(offset - lineStart)}}}};
}

void TestLsp::speaksTheProtocol()
{
    // Nothing is served before the client says where.
    const QJsonObject early = send(u"textDocument/hover"_s, {});
    QCOMPARE(early.value(u"error"_s).toObject().value(u"code"_s).toInt(), -32002);

    const QJsonObject reply = start();
    const QJsonObject capabilities =
        reply.value(u"result"_s).toObject().value(u"capabilities"_s).toObject();
    QVERIFY(capabilities.value(u"definitionProvider"_s).toBool());
    QVERIFY(capabilities.value(u"referencesProvider"_s).toBool());
    QCOMPARE(reply.value(u"result"_s).toObject().value(u"serverInfo"_s).toObject().value(u"name"_s),
             u"jot"_s);

    // A message split across reads, and two in one, are each read whole.
    const QByteArray body =
        QJsonDocument(
            QJsonObject{{u"jsonrpc"_s, u"2.0"_s}, {u"id"_s, 90}, {u"method"_s, u"nope"_s}})
            .toJson(QJsonDocument::Compact);
    const QByteArray framed =
        "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    m_server->receive(framed.first(10));
    QVERIFY(sent().isEmpty());
    m_server->receive(framed.sliced(10) + framed);
    const QList<QJsonObject> replies = sent();
    QCOMPARE(replies.size(), 2);
    QCOMPARE(replies.first().value(u"id"_s).toInt(), 90);
    QCOMPARE(replies.first().value(u"error"_s).toObject().value(u"code"_s).toInt(), -32601);

    // Exit says whether a shutdown came first.
    QSignalSpy exited(m_server.get(), &cli::LspServer::exited);
    QVERIFY(send(u"shutdown"_s, {}).value(u"result"_s).isNull());
    send(u"exit"_s, {}, false);
    QCOMPARE(exited.size(), 1);
    QCOMPARE(exited.first().first().toInt(), 0);
}

void TestLsp::findsTheVaultAroundTheFolder()
{
    // An editor opened in a notebook serves the whole vault around it.
    start(m_root + u"/Ashfall/Characters"_s);
    QVERIFY(m_server->vault());
    QCOMPARE(m_server->vault()->root(), QDir(m_root).absolutePath());

    // A folder that is no vault is not read, and with no vault of the app's, nothing is served.
    const QString elsewhere = m_dir->filePath(u"Elsewhere"_s);
    QVERIFY(QDir().mkpath(elsewhere));
    m_server =
        std::make_unique<cli::LspServer>([this](const QByteArray &bytes) { m_out += bytes; });
    start(elsewhere);
    QVERIFY(!m_server->vault());
    QCOMPARE(send(u"workspace/symbol"_s, {}).value(u"error"_s).toObject().value(u"code"_s).toInt(),
             -32002);

    // The app's vault serves instead, when it has one.
    m_server = std::make_unique<cli::LspServer>([this](const QByteArray &bytes) { m_out += bytes; },
                                                m_root);
    start(elsewhere);
    QVERIFY(m_server->vault());
    QCOMPARE(m_server->vault()->root(), QDir(m_root).absolutePath());
}

void TestLsp::followsLinks()
{
    start();
    const QString pitch = u"Ashfall/Pitch.md"_s;
    QFile file(m_root + u'/' + pitch);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(file.readAll());
    open(pitch, text);
    const QJsonObject found =
        send(u"textDocument/definition"_s, at(pitch, text, u"[Ma"_s)).value(u"result"_s).toObject();
    QCOMPARE(found.value(u"uri"_s).toString(), uri(u"Ashfall/Characters/Mara Vey.md"_s));

    // A heading the link names is where it lands, in the client's unsaved text too.
    const QString edited = text + u"\nHer [voice](Characters/Mara%20Vey.md#Voice).\n"_s;
    open(pitch, edited);
    const QJsonObject voice = send(u"textDocument/definition"_s, at(pitch, edited, u"[voi"_s))
                                  .value(u"result"_s)
                                  .toObject();
    QCOMPARE(
        voice.value(u"range"_s).toObject().value(u"start"_s).toObject().value(u"line"_s).toInt(),
        9);

    // A web link, and a word that is no link, lead nowhere the server knows.
    const QString web = u"See [site](https://example.com) and words.\n"_s;
    open(u"Web.md"_s, web);
    QVERIFY(send(u"textDocument/definition"_s, at(u"Web.md"_s, web, u"[si"_s))
                .value(u"result"_s)
                .isNull());
    QVERIFY(send(u"textDocument/definition"_s, at(u"Web.md"_s, web, u"wor"_s))
                .value(u"result"_s)
                .isNull());
}

void TestLsp::findsBacklinks()
{
    start();
    const QString mara = u"Ashfall/Characters/Mara Vey.md"_s;
    const QJsonArray found = send(u"textDocument/references"_s,
                                  {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(mara)}}},
                                   {u"position"_s, position(0, 0)},
                                   {u"context"_s, QJsonObject{{u"includeDeclaration"_s, false}}}})
                                 .value(u"result"_s)
                                 .toArray();
    QStringList sources;
    for (const QJsonValue &each : found)
        sources.append(
            QUrl(each.toObject().value(u"uri"_s).toString()).toLocalFile().mid(m_root.size() + 1));
    sources.sort();
    QCOMPARE(sources, (QStringList{u"Ashfall/Crossings.md"_s, u"Ashfall/Pitch.md"_s,
                                   u"Ashfall/Places/The Ferry.md"_s, u"Welcome.md"_s}));
    // Each points at the link itself.
    for (const QJsonValue &each : found) {
        if (each.toObject().value(u"uri"_s).toString().endsWith(u"Pitch.md"_s)) {
            const QJsonObject range = each.toObject().value(u"range"_s).toObject();
            QCOMPARE(range.value(u"start"_s).toObject().value(u"line"_s).toInt(), 3);
            QCOMPARE(range.value(u"start"_s).toObject().value(u"character"_s).toInt(), 4);
        }
    }
}

void TestLsp::showsTheLinkedNote()
{
    start();
    const QString text =
        u"Ask [her](Ashfall/Characters/Mara%20Vey.md), or [no one](Nobody.md).\n"_s;
    open(u"Draft.md"_s, text);
    const QString shown = send(u"textDocument/hover"_s, at(u"Draft.md"_s, text, u"[he"_s))
                              .value(u"result"_s)
                              .toObject()
                              .value(u"contents"_s)
                              .toObject()
                              .value(u"value"_s)
                              .toString();
    QVERIFY2(shown.startsWith(u"**Mara Vey**"_s), qPrintable(shown));
    QVERIFY2(shown.contains(u"last ferry"_s) && !shown.contains(u"type: character"_s),
             qPrintable(shown));
    const QString missing = send(u"textDocument/hover"_s, at(u"Draft.md"_s, text, u"[no"_s))
                                .value(u"result"_s)
                                .toObject()
                                .value(u"contents"_s)
                                .toObject()
                                .value(u"value"_s)
                                .toString();
    QVERIFY2(missing.contains(u"Nobody.md"_s), qPrintable(missing));
}

void TestLsp::completesLinkTargets()
{
    start();
    const QString idea = u"Inbox/Idea.md"_s;
    const QString text = u"Ask [](Mar\n"_s;
    open(idea, text);
    QJsonObject result = send(u"textDocument/completion"_s, at(idea, text, u"](Mar"_s))
                             .value(u"result"_s)
                             .toObject();
    QVERIFY(result.value(u"isIncomplete"_s).toBool());
    QJsonObject first = result.value(u"items"_s).toArray().first().toObject();
    QCOMPARE(first.value(u"label"_s).toString(), u"Mara Vey"_s);
    // Written from the note's own folder, closed, and the empty link takes the title.
    QCOMPARE(first.value(u"textEdit"_s).toObject().value(u"newText"_s).toString(),
             u"../Ashfall/Characters/Mara%20Vey.md)"_s);
    const QJsonObject words = first.value(u"additionalTextEdits"_s).toArray().first().toObject();
    QCOMPARE(words.value(u"newText"_s).toString(), u"Mara Vey"_s);
    QCOMPARE(words.value(u"range"_s)
                 .toObject()
                 .value(u"start"_s)
                 .toObject()
                 .value(u"character"_s)
                 .toInt(),
             5);

    // An alias finds its note, and a link with words keeps them and its closing parenthesis.
    const QString named = u"Ask [the boss](Ferrywo)\n"_s;
    open(idea, named);
    result = send(u"textDocument/completion"_s, at(idea, named, u"(Ferrywo"_s))
                 .value(u"result"_s)
                 .toObject();
    first = result.value(u"items"_s).toArray().first().toObject();
    QCOMPARE(first.value(u"label"_s).toString(), u"Mara Vey"_s);
    QCOMPARE(first.value(u"textEdit"_s).toObject().value(u"newText"_s).toString(),
             u"../Ashfall/Characters/Mara%20Vey.md"_s);
    QVERIFY(!first.contains(u"additionalTextEdits"_s));
}

void TestLsp::completesHeadingsAndTags()
{
    start();
    const QString idea = u"Inbox/Idea.md"_s;
    const QString text = u"Her [voice](../Ashfall/Characters/Mara%20Vey.md#Vo\n#ash\n"_s;
    open(idea, text);
    QStringList labels;
    for (const QJsonValue &item : send(u"textDocument/completion"_s, at(idea, text, u"#Vo"_s))
                                      .value(u"result"_s)
                                      .toObject()
                                      .value(u"items"_s)
                                      .toArray())
        labels.append(item.toObject().value(u"label"_s).toString());
    QVERIFY2(labels.contains(u"Voice"_s) && labels.contains(u"Relationships"_s),
             qPrintable(labels.join(u", "_s)));

    labels.clear();
    for (const QJsonValue &item : send(u"textDocument/completion"_s, at(idea, text, u"\n#ash"_s))
                                      .value(u"result"_s)
                                      .toObject()
                                      .value(u"items"_s)
                                      .toArray())
        labels.append(item.toObject().value(u"label"_s).toString());
    QVERIFY2(labels.contains(u"ashfall/act-two"_s), qPrintable(labels.join(u", "_s)));
}

void TestLsp::listsHeadingsAndNotes()
{
    start();
    const QString crossings = u"Ashfall/Crossings.md"_s;
    const QJsonArray symbols = send(u"textDocument/documentSymbol"_s,
                                    {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(crossings)}}}})
                                   .value(u"result"_s)
                                   .toArray();
    QStringList names;
    std::function<void(const QJsonArray &)> collect = [&](const QJsonArray &each) {
        for (const QJsonValue &symbol : each) {
            names.append(symbol.toObject().value(u"name"_s).toString());
            collect(symbol.toObject().value(u"children"_s).toArray());
        }
    };
    collect(symbols);
    QVERIFY2(names.contains(u"Ledger"_s) && names.contains(u"Fare rule"_s),
             qPrintable(names.join(u", "_s)));

    const QJsonArray notes =
        send(u"workspace/symbol"_s, {{u"query"_s, u"ferry"_s}}).value(u"result"_s).toArray();
    QVERIFY(!notes.isEmpty());
    QCOMPARE(notes.first().toObject().value(u"name"_s).toString(), u"The Ferry"_s);
    QCOMPARE(notes.first().toObject().value(u"containerName"_s).toString(), u"Ashfall/Places"_s);
}

void TestLsp::followsChangesOnDisk()
{
    start();
    // A note written by another program links to Mara, and becomes one of her references.
    QFile note(m_root + u"/Inbox/Later.md"_s);
    QVERIFY(note.open(QIODevice::WriteOnly));
    note.write("Call [Mara](../Ashfall/Characters/Mara%20Vey.md).\n");
    note.close();
    const QString mara = u"Ashfall/Characters/Mara Vey.md"_s;
    const auto sources = [&] {
        QStringList found;
        for (const QJsonValue &each : send(u"textDocument/references"_s,
                                           {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(mara)}}},
                                            {u"position"_s, position(0, 0)}})
                                          .value(u"result"_s)
                                          .toArray())
            found.append(each.toObject().value(u"uri"_s).toString());
        return found;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sources().contains(uri(u"Inbox/Later.md"_s)), 5000);
}

void TestLsp::warnsOfBrokenLinks()
{
    start();
    const QString draft = u"Ashfall/Draft.md"_s;
    const QString text = u"# Top\n\n"
                         u"[gone](Nobody.md), [there](Pitch.md), [web](https://example.com)\n"
                         u"[no such part](Characters/Mara%20Vey.md#Nope) and "
                         u"[her voice](Characters/Mara%20Vey.md#Voice)\n\n"
                         u"```\n[in code](Missing.md)\n```\n"_s;
    open(draft, text);
    // As it is opened: what reaches nothing, and a heading that is not there, but not code.
    QStringList found = warnings(draft);
    found.sort();
    QCOMPARE(found,
             (QStringList{u"Mara Vey has no heading Nope"_s, u"No note or file at Nobody.md"_s}));
    for (const QJsonValue &each : m_diagnostics.value(uri(draft))) {
        const QJsonObject range = each.toObject().value(u"range"_s).toObject();
        if (range.value(u"start"_s).toObject().value(u"line"_s).toInt() != 2)
            continue;
        // The target as written.
        QCOMPARE(range.value(u"start"_s).toObject().value(u"character"_s).toInt(), 7);
        QCOMPARE(range.value(u"end"_s).toObject().value(u"character"_s).toInt(), 16);
    }

    // As it is typed, in the client's text.
    const QString mended = QString(text).replace(u"#Nope"_s, u"#Relationships"_s);
    send(u"textDocument/didChange"_s,
         {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(draft)}, {u"version"_s, 2}}},
          {u"contentChanges"_s, QJsonArray{QJsonObject{{u"text"_s, mended}}}}},
         false);
    QCOMPARE(warnings(draft), QStringList{u"No note or file at Nobody.md"_s});

    // A note made elsewhere mends the link to it.
    QFile made(m_root + u"/Ashfall/Nobody.md"_s);
    QVERIFY(made.open(QIODevice::WriteOnly));
    made.write("Here now.\n");
    made.close();
    QTRY_VERIFY_WITH_TIMEOUT(warnings(draft).isEmpty(), 5000);

    // Closed, its warnings are taken back.
    send(u"textDocument/didChange"_s,
         {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(draft)}, {u"version"_s, 3}}},
          {u"contentChanges"_s, QJsonArray{QJsonObject{{u"text"_s, text}}}}},
         false);
    QVERIFY(!warnings(draft).isEmpty());
    send(u"textDocument/didClose"_s, {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(draft)}}}},
         false);
    QVERIFY(warnings(draft).isEmpty());
}

/// `text` with the protocol's `edits` made, last first so each range still holds.
static QString applied(QString text, const QJsonArray &edits)
{
    const auto offset = [&text](const QJsonObject &position) {
        qsizetype at = 0;
        for (int line = 0; line < position.value(u"line"_s).toInt(); ++line)
            at = text.indexOf(u'\n', at) + 1;
        return at + position.value(u"character"_s).toInt();
    };
    QList<QJsonObject> ordered;
    for (const QJsonValue &each : edits)
        ordered.append(each.toObject());
    std::ranges::sort(ordered, [&offset](const QJsonObject &a, const QJsonObject &b) {
        return offset(a.value(u"range"_s).toObject().value(u"start"_s).toObject()) >
               offset(b.value(u"range"_s).toObject().value(u"start"_s).toObject());
    });
    for (const QJsonObject &each : ordered) {
        const QJsonObject range = each.value(u"range"_s).toObject();
        const qsizetype from = offset(range.value(u"start"_s).toObject());
        const qsizetype to = offset(range.value(u"end"_s).toObject());
        text.replace(from, to - from, each.value(u"newText"_s).toString());
    }
    return text;
}

void TestLsp::renamesANote()
{
    start();
    const QString pitch = u"Ashfall/Pitch.md"_s;
    QFile file(m_root + u'/' + pitch);
    QVERIFY(file.open(QIODevice::ReadOnly));
    // Unsaved words in an open note are kept, and its edits made on them.
    const QString text = QString::fromUtf8(file.readAll()) + u"Unsaved line.\n"_s;
    open(pitch, text);

    // On a link, the note it leads to is renamed; anywhere else, the note itself.
    const QJsonObject onLink = send(u"textDocument/prepareRename"_s, at(pitch, text, u"[Ma"_s))
                                   .value(u"result"_s)
                                   .toObject();
    QCOMPARE(onLink.value(u"placeholder"_s).toString(), u"Mara Vey"_s);
    QCOMPARE(send(u"textDocument/prepareRename"_s, at(pitch, text, u"cozy"_s))
                 .value(u"result"_s)
                 .toObject()
                 .value(u"placeholder"_s)
                 .toString(),
             u"Pitch"_s);

    // Notes saved with Windows line endings, and with a byte order mark, which the editor keeps
    // for itself.
    QFile crlf(m_root + u"/Ashfall/Crlf.md"_s);
    QVERIFY(crlf.open(QIODevice::WriteOnly));
    crlf.write("Meet [Mara](Characters/Mara%20Vey.md).\r\nMore.\r\n");
    crlf.close();
    QFile bom(m_root + u"/Ashfall/Bom.md"_s);
    QVERIFY(bom.open(QIODevice::WriteOnly));
    bom.write("\xEF\xBB\xBFMeet [Mara](Characters/Mara%20Vey.md).\n");
    bom.close();
    for (const QString &each : {u"Ashfall/Crlf.md"_s, u"Ashfall/Bom.md"_s})
        send(u"textDocument/didSave"_s, {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(each)}}}},
             false);

    // Her history, which moves once she does.
    const QString history =
        m_root + u'/' + Vault::historyFolderFor(u"Ashfall/Characters/Mara Vey.md"_s);
    QVERIFY(QDir().mkpath(history));
    QFile kept(history + u"/2026-11-01T10-00-00.md"_s);
    QVERIFY(kept.open(QIODevice::WriteOnly));
    kept.write("An older Mara.\n");
    kept.close();

    QJsonObject params = at(pitch, text, u"[Ma"_s);
    params.insert(u"newName"_s, u"Mara Ashe"_s);
    const QJsonArray changes = send(u"textDocument/rename"_s, params)
                                   .value(u"result"_s)
                                   .toObject()
                                   .value(u"documentChanges"_s)
                                   .toArray();
    QHash<QString, QJsonArray> edits;
    QList<std::pair<QString, QString>> moves;
    for (const QJsonValue &each : changes) {
        const QJsonObject change = each.toObject();
        if (change.value(u"kind"_s) == u"rename"_s) {
            moves.append(
                {change.value(u"oldUri"_s).toString(), change.value(u"newUri"_s).toString()});
            continue;
        }
        // Text edits come before the moves, so they name the notes as they are.
        QVERIFY(moves.isEmpty());
        edits.insert(change.value(u"textDocument"_s).toObject().value(u"uri"_s).toString(),
                     change.value(u"edits"_s).toArray());
    }
    // Every note that links to her follows, in the style each was written in.
    QCOMPARE(edits.size(), 7);
    // Each line is changed as the editor holds it, so its ending and mark stay its own.
    QCOMPARE(applied(u"Meet [Mara](Characters/Mara%20Vey.md).\nMore.\n"_s,
                     edits.value(uri(u"Ashfall/Crlf.md"_s))),
             u"Meet [Mara](Characters/Mara%20Ashe.md).\nMore.\n"_s);
    QCOMPARE(applied(u"Meet [Mara](Characters/Mara%20Vey.md).\n"_s,
                     edits.value(uri(u"Ashfall/Bom.md"_s))),
             u"Meet [Mara](Characters/Mara%20Ashe.md).\n"_s);
    const QString pitchAfter = applied(text, edits.value(uri(pitch)));
    QVERIFY2(pitchAfter.contains(u"[Mara](Characters/Mara%20Ashe.md)"_s), qPrintable(pitchAfter));
    QVERIFY(pitchAfter.endsWith(u"Unsaved line.\n"_s));
    QFile welcome(m_root + u"/Welcome.md"_s);
    QVERIFY(welcome.open(QIODevice::ReadOnly));
    QVERIFY(applied(QString::fromUtf8(welcome.readAll()), edits.value(uri(u"Welcome.md"_s)))
                .contains(u"(/Ashfall/Characters/Mara%20Ashe.md)"_s));
    // Her own link into her attachments follows them.
    QFile mara(m_root + u"/Ashfall/Characters/Mara Vey.md"_s);
    QVERIFY(mara.open(QIODevice::ReadOnly));
    QVERIFY(applied(QString::fromUtf8(mara.readAll()),
                    edits.value(uri(u"Ashfall/Characters/Mara Vey.md"_s)))
                .contains(u"![](Mara%20Ashe.assets/voice%20memo.ogg)"_s));
    // Then she and her attachments move.
    QCOMPARE(moves,
             (QList<std::pair<QString, QString>>{{uri(u"Ashfall/Characters/Mara Vey.md"_s),
                                                  uri(u"Ashfall/Characters/Mara Ashe.md"_s)},
                                                 {uri(u"Ashfall/Characters/Mara Vey.assets"_s),
                                                  uri(u"Ashfall/Characters/Mara Ashe.assets"_s)}}));

    // Her history waits for the editor to move her, and follows when it has.
    QVERIFY(QFileInfo::exists(history));
    const QString characters = m_root + u"/Ashfall/Characters/"_s;
    QVERIFY(QFile::rename(characters + u"Mara Vey.md"_s, characters + u"Mara Ashe.md"_s));
    open(u"Ashfall/Characters/Mara Ashe.md"_s, u"Mara.\n"_s);
    QVERIFY(!QFileInfo::exists(history));
    QVERIFY(QFileInfo::exists(m_root + u'/' +
                              Vault::historyFolderFor(u"Ashfall/Characters/Mara Ashe.md"_s) +
                              u"/2026-11-01T10-00-00.md"_s));

    // A title key the file name can now hold goes, as in the app.
    QFile ideas(m_root + u"/Inbox/Ideas.md"_s);
    QVERIFY(ideas.open(QIODevice::WriteOnly));
    ideas.write("---\ntitle: Ideas\ntags: [later]\n---\nSome ideas.\n");
    ideas.close();
    send(u"textDocument/didSave"_s,
         {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(u"Inbox/Ideas.md"_s)}}}}, false);
    params = {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(u"Inbox/Ideas.md"_s)}}},
              {u"position"_s, position(4, 0)},
              {u"newName"_s, u"Plans"_s}};
    const QJsonArray own = send(u"textDocument/rename"_s, params)
                               .value(u"result"_s)
                               .toObject()
                               .value(u"documentChanges"_s)
                               .toArray();
    QCOMPARE(applied(u"---\ntitle: Ideas\ntags: [later]\n---\nSome ideas.\n"_s,
                     own.first().toObject().value(u"edits"_s).toArray()),
             u"---\ntags: [later]\n---\nSome ideas.\n"_s);
}

void TestLsp::refusesARenameThatCannotBe()
{
    start();
    const QString mara = u"Ashfall/Characters/Mara Vey.md"_s;
    const auto refusal = [&](const QString &name) {
        return send(u"textDocument/rename"_s,
                    {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(mara)}}},
                     {u"position"_s, position(7, 0)},
                     {u"newName"_s, name}})
            .value(u"error"_s)
            .toObject()
            .value(u"message"_s)
            .toString();
    };
    // Not onto another note, not to no name, and not to the name it has.
    QVERIFY2(refusal(u"Soren"_s).contains(u"already a note"_s), qPrintable(refusal(u"Soren"_s)));
    QVERIFY(!refusal(u"  "_s).isEmpty());
    QVERIFY(!refusal(u"Mara Vey"_s).isEmpty());
    // Nor onto a note whose name differs only in case, where that is another file.
    QFile lower(m_root + u"/Ashfall/Characters/mara vey.md"_s);
    QVERIFY(lower.open(QIODevice::WriteOnly));
    lower.close();
    if (!QFileInfo(m_root + u"/Ashfall/Characters/MARA VEY.md"_s).exists())
        QVERIFY2(refusal(u"mara vey"_s).contains(u"already a note"_s),
                 qPrintable(refusal(u"mara vey"_s)));
    // Nor in a vault from a newer Jot, which this one only reads.
    QFile settings(m_root + u"/.jot/vault.yaml"_s);
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("format: 99\n");
    settings.close();
    m_server =
        std::make_unique<cli::LspServer>([this](const QByteArray &bytes) { m_out += bytes; });
    start();
    QVERIFY2(refusal(u"Mara Ashe"_s).contains(u"newer Jot"_s), qPrintable(refusal(u"Mara Ashe"_s)));
    // A web link is not a note to rename.
    const QString text = u"See [site](https://example.com).\n"_s;
    open(u"Web.md"_s, text);
    QVERIFY(send(u"textDocument/prepareRename"_s, at(u"Web.md"_s, text, u"[si"_s))
                .value(u"result"_s)
                .isNull());
}

/// Runs one of the server's commands with `arguments`, and gives its reply.
static QJsonObject
command(const std::function<QJsonObject(const QString &, const QJsonObject &)> &send,
        const QString &name, const QJsonObject &arguments)
{
    return send(u"workspace/executeCommand"_s,
                {{u"command"_s, name}, {u"arguments"_s, QJsonArray{arguments}}});
}

void TestLsp::followsAndMakesNotes()
{
    start();
    const auto run = [this](const QString &method, const QJsonObject &params) {
        return send(method, params);
    };
    const QString draft = u"Ashfall/Draft.md"_s;
    const QString text =
        u"Her [voice](Characters/Mara%20Vey.md#Voice), a [plan](Plans/Brand%20New.md), "
        u"a [site](https://example.com), a [picture](Places/The%20Ferry.assets/ferry.png) "
        u"and words.\n"_s;
    open(draft, text);

    // A note, at the heading the link names.
    QJsonObject result =
        command(run, u"jot.follow"_s, at(draft, text, u"[voi"_s)).value(u"result"_s).toObject();
    QCOMPARE(result.value(u"uri"_s).toString(), uri(u"Ashfall/Characters/Mara Vey.md"_s));
    QCOMPARE(result.value(u"line"_s).toInt(), 9);
    QVERIFY(!result.value(u"made"_s).toBool());

    // One not there yet is made where the link says, so the link finds it.
    result = command(run, u"jot.follow"_s, at(draft, text, u"[pl"_s)).value(u"result"_s).toObject();
    QVERIFY(result.value(u"made"_s).toBool());
    QCOMPARE(result.value(u"uri"_s).toString(), uri(u"Ashfall/Plans/Brand New.md"_s));
    QVERIFY(QFileInfo::exists(m_root + u"/Ashfall/Plans/Brand New.md"_s));

    // A web page or an attachment opens in its own program; words that are no link, nowhere.
    QCOMPARE(command(run, u"jot.follow"_s, at(draft, text, u"[si"_s))
                 .value(u"result"_s)
                 .toObject()
                 .value(u"url"_s)
                 .toString(),
             u"https://example.com"_s);
    QVERIFY(command(run, u"jot.follow"_s, at(draft, text, u"[pic"_s))
                .value(u"result"_s)
                .toObject()
                .value(u"url"_s)
                .toString()
                .endsWith(u"ferry.png"_s));
    QVERIFY(command(run, u"jot.follow"_s, at(draft, text, u"wor"_s)).value(u"result"_s).isNull());

    // Today's note, made once, and a new note in a notebook.
    const QJsonObject today = command(run, u"jot.daily"_s, {}).value(u"result"_s).toObject();
    const QString day = QDate::currentDate().toString(Qt::ISODate);
    QCOMPARE(today.value(u"uri"_s).toString(), uri(u"Daily/"_s + day + u".md"_s));
    QCOMPARE(command(run, u"jot.daily"_s, {{u"date"_s, day}}).value(u"result"_s).toObject(), today);
    QVERIFY(command(run, u"jot.daily"_s, {{u"date"_s, u"someday"_s}}).contains(u"error"_s));
    const QJsonObject made =
        command(run, u"jot.new"_s, {{u"title"_s, u"Fresh idea"_s}, {u"folder"_s, u"Inbox"_s}})
            .value(u"result"_s)
            .toObject();
    QCOMPARE(made.value(u"uri"_s).toString(), uri(u"Inbox/Fresh idea.md"_s));
    QVERIFY(command(run, u"jot.nope"_s, {}).contains(u"error"_s));
}

void TestLsp::ticksToDosAndTheirParents()
{
    start();
    const auto run = [this](const QString &method, const QJsonObject &params) {
        return send(method, params);
    };
    const QString list = u"Inbox/List.md"_s;
    const QString text =
        u"- [ ] Pack\n    - [ ] Tent\n    - [x] Stove @done 2026-11-01\n- [ ] Go\n"_s;
    open(list, text);
    const auto tick = [&](const QString &before, int line) {
        const QJsonObject edit = command(run, u"jot.toggle"_s,
                                         {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(list)}}},
                                          {u"position"_s, position(line, 0)}})
                                     .value(u"result"_s)
                                     .toObject()
                                     .value(u"edit"_s)
                                     .toObject();
        return applied(before, edit.value(u"changes"_s).toObject().value(uri(list)).toArray());
    };
    // The last of a parent's to-dos done, the parent is too, with its day as the app writes it.
    const QString ticked = tick(text, 1);
    QStringList lines = ticked.split(u'\n');
    QVERIFY2(lines.at(0).startsWith(u"- [x] Pack @done "_s), qPrintable(ticked));
    QVERIFY(lines.at(1).startsWith(u"    - [x] Tent @done "_s));
    QVERIFY(lines.at(3).startsWith(u"- [ ] Go"_s));
    // One of them undone, the parent is not done either.
    open(list, ticked);
    lines = tick(ticked, 1).split(u'\n');
    QVERIFY(lines.at(0).startsWith(u"- [ ] Pack"_s) && !lines.at(0).contains(u"@done"_s));
    QVERIFY(lines.at(2).startsWith(u"    - [x] Stove"_s));
    // Nor in a vault from a newer Jot, which this one only reads.
    QFile settings(m_root + u"/.jot/vault.yaml"_s);
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("format: 99\n");
    settings.close();
    m_server =
        std::make_unique<cli::LspServer>([this](const QByteArray &bytes) { m_out += bytes; });
    start();
    open(list, text);
    QVERIFY(command(run, u"jot.toggle"_s,
                    {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(list)}}},
                     {u"position"_s, position(1, 0)}})
                .value(u"error"_s)
                .toObject()
                .value(u"message"_s)
                .toString()
                .contains(u"newer Jot"_s));
    // Nor is a note moved to the trash.
    QVERIFY(command(run, u"jot.trash"_s, {{u"uri"_s, uri(u"Welcome.md"_s)}})
                .value(u"error"_s)
                .toObject()
                .value(u"message"_s)
                .toString()
                .contains(u"newer Jot"_s));
    QVERIFY(QFileInfo::exists(m_root + u"/Welcome.md"_s));
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("format: 1\n");
    settings.close();
    m_server =
        std::make_unique<cli::LspServer>([this](const QByteArray &bytes) { m_out += bytes; });
    start();
    // A line that is no to-do changes nothing.
    open(list, u"Just words.\n"_s);
    QVERIFY(command(run, u"jot.toggle"_s,
                    {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(list)}}},
                     {u"position"_s, position(0, 0)}})
                .value(u"result"_s)
                .isNull());
}

void TestLsp::listsForThePlugin()
{
    start();
    const auto run = [this](const QString &method, const QJsonObject &params) {
        return send(method, params);
    };
    const auto titles = [&](const QString &name, const QJsonObject &arguments) {
        QStringList found;
        for (const QJsonValue &each : command(run, name, arguments).value(u"result"_s).toArray())
            found.append(each.toObject().value(u"title"_s).toString());
        return found;
    };
    // A to-do's title keeps its tags, as the CLI's JSON does.
    QVERIFY(
        !titles(u"jot.tasks"_s, {{u"view"_s, u"all"_s}}).filter(u"Fares for act two"_s).isEmpty());
    const QStringList tagged = titles(u"jot.tasks"_s, {{u"tag"_s, u"#ashfall"_s}});
    QVERIFY(!tagged.filter(u"Fares for act two"_s).isEmpty() &&
            tagged.filter(u"oat milk"_s).isEmpty());
    QVERIFY(command(run, u"jot.tasks"_s, {{u"view"_s, u"someday"_s}}).contains(u"error"_s));
    QVERIFY(titles(u"jot.search"_s, {{u"query"_s, u"ferry"_s}}).contains(u"The Ferry"_s));
    // A search it cannot read says why, rather than finding nothing.
    const QJsonObject wrong = command(run, u"jot.search"_s, {{u"query"_s, u"ferry due:soonish"_s}});
    QVERIFY(wrong.contains(u"error"_s));
    QVERIFY(
        wrong.value(u"error"_s).toObject().value(u"message"_s).toString().contains(u"soonish"_s));
    // jot.todos, jot.tasks' new name, takes a search too, which the rest narrow.
    QVERIFY(!titles(u"jot.todos"_s, {{u"query"_s, u"fares"_s}})
                 .filter(u"Fares for act two"_s)
                 .isEmpty());
    QVERIFY(titles(u"jot.todos"_s, {{u"query"_s, u"fares"_s}, {u"tag"_s, u"#cast"_s}}).isEmpty());
    QVERIFY(command(run, u"jot.todos"_s, {{u"query"_s, u"due:soonish"_s}}).contains(u"error"_s));
    // In the order the search asks for, not soonest due first.
    QCOMPARE(titles(u"jot.todos"_s, {{u"query"_s, u"act sort:title"_s}}),
             (QStringList{u"decide what he wants by act two"_s,
                          u"Fares for act two #ashfall/act-two"_s}));
    // Not while a note it would rewrite has edits the editor has not saved.
    open(u"Recipes/Pancakes.md"_s, u"Unsaved.\n"_s);
    QVERIFY(command(run, u"jot.renameNotebook"_s,
                    {{u"path"_s, u"Recipes"_s}, {u"name"_s, u"Cooking"_s}})
                .contains(u"error"_s));
    QFile pancakes(m_root + u"/Recipes/Pancakes.md"_s);
    QVERIFY(pancakes.open(QIODevice::ReadOnly));
    open(u"Recipes/Pancakes.md"_s, QString::fromUtf8(pancakes.readAll()));
    // A notebook renamed, with its notes' links, as the app does.
    QCOMPARE(command(run, u"jot.renameNotebook"_s,
                     {{u"path"_s, u"Recipes"_s}, {u"name"_s, u"Cooking"_s}})
                 .value(u"result"_s)
                 .toObject()
                 .value(u"path"_s)
                 .toString(),
             u"Cooking"_s);
    QVERIFY(command(run, u"jot.renameNotebook"_s, {{u"path"_s, u"Nowhere"_s}, {u"name"_s, u"X"_s}})
                .contains(u"error"_s));
    // A note deleted from an editor goes to the vault's trash, to come back.
    QFile gone(m_root + u"/Inbox/Gone.md"_s);
    QVERIFY(gone.open(QIODevice::WriteOnly));
    gone.write("Soon gone.\n");
    gone.close();
    const QJsonObject trashed = command(run, u"jot.trash"_s, {{u"uri"_s, uri(u"Inbox/Gone.md"_s)}});
    QVERIFY2(!trashed.value(u"result"_s).toObject().value(u"trash"_s).toString().isEmpty(),
             QJsonDocument(trashed).toJson().constData());
    QVERIFY(!gone.exists());
    // Only a note: not Jot's own files, nor a data file.
    QVERIFY(
        command(run, u"jot.trash"_s, {{u"uri"_s, uri(u".jot/vault.yaml"_s)}}).contains(u"error"_s));
    QVERIFY(QFileInfo::exists(m_root + u"/.jot/vault.yaml"_s));
    QVERIFY(titles(u"jot.tags"_s, {{u"tag"_s, u"ashfall"_s}}).contains(u"Pitch"_s));
    QStringList tags;
    for (const QJsonValue &each : command(run, u"jot.tags"_s, {}).value(u"result"_s).toArray())
        tags.append(each.toObject().value(u"tag"_s).toString());
    QVERIFY(tags.contains(u"ashfall"_s));
    // Every note, with how a link to it is written from the one asked from.
    QJsonObject mara;
    for (const QJsonValue &each :
         command(run, u"jot.notes"_s, {{u"from"_s, uri(u"Inbox/Idea.md"_s)}})
             .value(u"result"_s)
             .toArray()) {
        if (each.toObject().value(u"title"_s) == u"Mara Vey"_s)
            mara = each.toObject();
    }
    QCOMPARE(mara.value(u"link"_s).toString(), u"../Ashfall/Characters/Mara%20Vey.md"_s);
    QCOMPARE(
        command(run, u"jot.vault"_s, {}).value(u"result"_s).toObject().value(u"root"_s).toString(),
        QDir(m_root).absolutePath());
    // A command that needs nothing can be sent with no arguments at all.
    QCOMPARE(send(u"workspace/executeCommand"_s, {{u"command"_s, u"jot.vault"_s}})
                 .value(u"result"_s)
                 .toObject()
                 .value(u"root"_s)
                 .toString(),
             QDir(m_root).absolutePath());
    QVERIFY(send(u"workspace/executeCommand"_s,
                 {{u"command"_s, u"jot.tags"_s}, {u"arguments"_s, QJsonArray()}})
                .value(u"result"_s)
                .isArray());
    // The diary, newest day first.
    command(run, u"jot.daily"_s, {{u"date"_s, u"2026-01-02"_s}});
    command(run, u"jot.daily"_s, {{u"date"_s, u"2026-03-04"_s}});
    QCOMPARE(titles(u"jot.diary"_s, {}).mid(0, 2), (QStringList{u"2026-03-04"_s, u"2026-01-02"_s}));
}

void TestLsp::editsToDosFromAList()
{
    start();
    const auto run = [this](const QString &method, const QJsonObject &params) {
        return send(method, params);
    };
    const QString fares = u"Fares for act two #ashfall/act-two @due 2026-10-27 @p2"_s;
    const QString crossings = u"Ashfall/Crossings.md"_s;
    const QString groceries = u"Inbox/Groceries.md"_s;
    const auto read = [this](const QString &path) {
        QFile file(m_root + u'/' + path);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    };

    // Each to-do is listed with its text as written, which finds it again; done ones say so.
    QJsonObject listed;
    for (const QJsonValue &each : command(run, u"jot.tasks"_s, {}).value(u"result"_s).toArray()) {
        if (each.toObject().value(u"text"_s) == fares)
            listed = each.toObject();
    }
    QCOMPARE(listed.value(u"line"_s).toInt(), 17);
    // Narrowed by priority, as the app's list can be.
    QStringList urgent;
    for (const QJsonValue &each :
         command(run, u"jot.tasks"_s, {{u"priority"_s, 2}}).value(u"result"_s).toArray())
        urgent.append(each.toObject().value(u"text"_s).toString());
    QCOMPARE(urgent, QStringList{fares});
    QVERIFY(!listed.value(u"done"_s).toBool());
    for (const QJsonValue &each :
         command(run, u"jot.tasks"_s, {{u"view"_s, u"done"_s}}).value(u"result"_s).toArray())
        QVERIFY(each.toObject().value(u"done"_s).toBool());

    // A list's changes, in the notes they come from: new words, a tick, a removal, a new one for
    // the inbox, and one whose to-do no longer says what the list did.
    const QJsonObject result =
        command(
            run, u"jot.todos.apply"_s,
            {{u"changes"_s,
              QJsonArray{
                  QJsonObject{{u"uri"_s, uri(crossings)},
                              {u"line"_s, 17},
                              {u"text"_s, fares},
                              {u"words"_s, u"Fares for act three #ashfall/act-two @p2"_s}},
                  QJsonObject{{u"uri"_s, uri(crossings)},
                              {u"line"_s, 18},
                              {u"text"_s, u"Ask playtesters about the stranger @p4"_s},
                              {u"done"_s, true}},
                  QJsonObject{{u"uri"_s, uri(groceries)},
                              {u"line"_s, 2},
                              {u"text"_s, u"oat milk"_s},
                              {u"remove"_s, true}},
                  QJsonObject{{u"uri"_s, uri(groceries)},
                              {u"line"_s, 1},
                              {u"text"_s, u"words it never said"_s},
                              {u"done"_s, true}},
                  QJsonObject{{u"uri"_s, uri(groceries)}, {u"line"_s, 0}, {u"remove"_s, true}}}},
             {u"add"_s, QJsonArray{u"Call Soren tomorrow"_s}}})
            .value(u"result"_s)
            .toObject();
    // Nor one without its words, which could be any to-do that has come to its line.
    QCOMPARE(result.value(u"missed"_s).toArray().size(), 2);
    QStringList missedWords;
    for (const QJsonValue &each : result.value(u"missed"_s).toArray())
        missedWords.append(each.toObject().value(u"text"_s).toString());
    missedWords.sort();
    QCOMPARE(missedWords, (QStringList{QString(), u"words it never said"_s}));
    QHash<QString, QJsonArray> edits;
    bool madeInbox = false;
    for (const QJsonValue &each :
         result.value(u"edit"_s).toObject().value(u"documentChanges"_s).toArray()) {
        const QJsonObject change = each.toObject();
        if (change.value(u"kind"_s) == u"create"_s) {
            // Made before its words go in.
            QVERIFY(!edits.contains(change.value(u"uri"_s).toString()));
            madeInbox = change.value(u"uri"_s).toString() == uri(u"Inbox.md"_s);
            continue;
        }
        edits.insert(change.value(u"textDocument"_s).toObject().value(u"uri"_s).toString(),
                     change.value(u"edits"_s).toArray());
    }
    const QString crossed = applied(read(crossings), edits.value(uri(crossings)));
    QVERIFY2(crossed.contains(u"- [ ] Fares for act three #ashfall/act-two @p2\n"_s),
             qPrintable(crossed));
    QVERIFY2(crossed.contains(u"- [x] Ask playtesters about the stranger @p4 @done "_s),
             qPrintable(crossed));
    const QString bought = applied(read(groceries), edits.value(uri(groceries)));
    QVERIFY(!bought.contains(u"oat milk"_s));
    QVERIFY(bought.contains(u"- [ ] watercolor paper\n"_s));
    QVERIFY(bought.startsWith(u"- [ ] Groceries"_s));
    QVERIFY(madeInbox);
    const QString inbox = applied(QString(), edits.value(uri(u"Inbox.md"_s)));
    QVERIFY2(inbox.startsWith(u"- [ ] Call Soren @due "_s), qPrintable(inbox));

    // Ticked from a list made before a line came in above it, the to-do that says the same is.
    const QString moved = u"A new first line\n"_s + read(groceries);
    open(groceries, moved);
    const QJsonObject ticked =
        command(run, u"jot.toggle"_s,
                {{u"textDocument"_s, QJsonObject{{u"uri"_s, uri(groceries)}}},
                 {u"position"_s, position(1, 0)},
                 {u"text"_s, u"watercolor paper"_s}})
            .value(u"result"_s)
            .toObject();
    const QString after = applied(moved, ticked.value(u"edit"_s)
                                             .toObject()
                                             .value(u"changes"_s)
                                             .toObject()
                                             .value(uri(groceries))
                                             .toArray());
    QVERIFY2(after.split(u'\n').at(2).startsWith(u"- [x] watercolor paper"_s), qPrintable(after));
    QVERIFY(after.split(u'\n').at(1).startsWith(u"- [ ] Groceries"_s));
}

QTEST_GUILESS_MAIN(TestLsp)
#include "tst_lsp.moc"
