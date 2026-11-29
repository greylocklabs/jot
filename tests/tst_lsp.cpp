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

QTEST_GUILESS_MAIN(TestLsp)
#include "tst_lsp.moc"
