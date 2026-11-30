#pragma once

#include "jot/SearchQuery.h"
#include "jot/Vault.h"
#include "jot/VaultIndex.h"
#include "jot/VaultWatcher.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <optional>

namespace jot::cli {

/// A language server for the notes of a vault, as `jot lsp` runs it: links lead to their notes,
/// a note's backlinks are its references, and link targets, headings and tags complete. It
/// speaks JSON-RPC framed as the Language Server Protocol frames it.
class LspServer : public QObject
{
    Q_OBJECT

public:
    using Send = std::function<void(const QByteArray &)>;

    /// `send` writes each framed message to the client. `fallbackVault` is the vault to serve
    /// when the client names no folder inside one, as the app's last vault.
    explicit LspServer(Send send, QString fallbackVault = {}, QObject *parent = nullptr);
    ~LspServer() override;

    /// Takes bytes as they arrive from the client, however they are split.
    void receive(const QByteArray &bytes);

    /// The vault being served, once initialized; nothing before, or when none was found.
    [[nodiscard]] const Vault *vault() const { return m_vault.get(); }

Q_SIGNALS:
    /// The client said exit: 0 after a shutdown request, 1 without one, as the protocol says.
    void exited(int code);

private:
    void handle(const QJsonObject &message);
    void reply(const QJsonValue &id, const QJsonValue &result);
    void fail(const QJsonValue &id, int code, const QString &message);
    void write(const QJsonObject &message);
    void notify(const QString &method, const QJsonObject &params);
    /// Sends the warnings of the open note at `path`: links that reach nothing, and headings
    /// that are not there.
    void publish(const QString &path);
    void publishAll();
    [[nodiscard]] QJsonArray diagnostics(const QString &path) const;

    QJsonObject initialize(const QJsonObject &params);
    void open(const QString &root);
    void opened(const QJsonObject &params);
    void changed(const QJsonObject &params);
    void closed(const QJsonObject &params);
    void saved(const QJsonObject &params);

    QJsonValue definition(const QJsonObject &params) const;
    QJsonValue references(const QJsonObject &params) const;
    QJsonValue hover(const QJsonObject &params) const;
    QJsonValue completion(const QJsonObject &params) const;
    QJsonValue documentSymbols(const QJsonObject &params) const;
    QJsonValue workspaceSymbols(const QJsonObject &params) const;
    QJsonValue prepareRename(const QJsonObject &params) const;
    /// What `workspace/executeCommand` runs, for editor plugins: `jot.follow`, `jot.daily`,
    /// `jot.new`, `jot.toggle`, `jot.tasks`, `jot.tasks.apply`, `jot.search`, `jot.tags`,
    /// `jot.diary`, `jot.notes` and `jot.vault`. Nothing,
    /// with `error` saying why, when it cannot.
    std::optional<QJsonValue> execute(const QJsonObject &params, QString *error);
    std::optional<QJsonValue> follow(const QJsonObject &where, QString *error);
    /// `text` as a search, or nothing with `error` saying what it could not read.
    [[nodiscard]] std::optional<SearchQuery> readSearch(const QString &text, const QDate &today,
                                                        QString *error) const;
    std::optional<QJsonValue> toggle(const QJsonObject &where, QString *error);
    /// Makes a to-do list's changes in the notes they come from: words, ticks and removals by
    /// each to-do's place and words, and new ones added to the inbox. One edit for every note,
    /// and the changes whose to-do was not found.
    std::optional<QJsonValue> applyTasks(const QJsonObject &args, QString *error);
    /// The note made or found at `path`, as a command gives it back.
    QJsonObject madeNote(const QString &path);
    /// The edit that renames the note, as a WorkspaceEdit, or nothing with `error` saying why.
    std::optional<QJsonObject> rename(const QJsonObject &params, QString *error);

    /// The note's vault path for a `file:` URI, or nothing for one outside the vault.
    [[nodiscard]] std::optional<QString> pathOf(const QString &uri) const;
    [[nodiscard]] QString uriOf(const QString &path) const;
    /// The note's text: as the client has it while open, else as saved.
    [[nodiscard]] QString textOf(const QString &path) const;
    /// The note and offset a position names, from params with textDocument and position.
    struct Place
    {
        QString path;
        QString text;
        qsizetype offset = 0;
    };
    [[nodiscard]] std::optional<Place> placeOf(const QJsonObject &params) const;
    /// Moves the history and layout of each note renamed, once its file has moved.
    void followRenames();
    /// The note a rename at a place renames: the one a link there leads to, else its own.
    [[nodiscard]] QString renamed(const Place &place) const;
    /// The line, from 0, where the heading `anchor` names starts in the note at `path`.
    [[nodiscard]] std::optional<int> headingLine(const QString &path, const QString &anchor) const;

    Send m_send;
    QString m_fallbackVault;
    QByteArray m_pending;
    bool m_shutdown = false;
    std::unique_ptr<Vault> m_vault;
    std::unique_ptr<VaultIndex> m_index;
    std::unique_ptr<VaultWatcher> m_watcher;
    /// The text of each note the client has open, by vault path.
    QHash<QString, QString> m_open;
    /// Notes the editor was asked to rename, from their path to the new one.
    QHash<QString, QString> m_renaming;
};

} // namespace jot::cli
