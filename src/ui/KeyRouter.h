#pragma once

#include "greylock/ui/KeyEngine.h"

#include <QKeyEvent>
#include <QKeySequence>
#include <QQmlEngine>
#include <QVariantList>

namespace jot {

/// Something the keyboard can do, and every way to do it.
struct KeyAction
{
    QString id;
    QString label;
    /// Where it works: "window" anywhere, "list" in the note list or sidebar, "note" while
    /// writing or in vi's normal mode, "visual" with text selected in vi's visual mode.
    QString scope;
    /// Shortcuts that always work, as QKeySequence::StandardKey values or text.
    QVariantList standard;
    /// The keys for it in vi mode, such as "j", "gg" or "Esc".
    QString vi;
    /// The key after the leader in vi mode.
    QString leader;
    /// Whether its standard shortcuts can be changed in Settings. Vi's keys, the leader's, and
    /// what a key does by its nature, such as Return in a list, cannot.
    bool editable = false;
};

/// Turns vi mode's keys into actions from one table, so the shortcuts and their help cannot
/// disagree. Text fields and popups keep their keys; the note's vi keys are ViEditor's.
class KeyRouter : public greylock::ui::KeyEngine
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit KeyRouter(QObject *parent = nullptr);

    /// Every action with its built-in shortcuts.
    [[nodiscard]] static QList<KeyAction> actions();
    /// actions() with the shortcuts chosen in Settings in place of the built-in ones.
    [[nodiscard]] static QList<KeyAction> chosenActions();
    /// chosenActions() for QML: maps with the fields of KeyAction, plus `keys`, the standard
    /// shortcuts as the platform writes them, `defaultKeys` the built-in ones the same way,
    /// `portable` the chosen ones as Settings keeps them, and `custom`, whether they differ.
    [[nodiscard]] static QVariantList actionList();
    /// The editable action in the note whose shortcut is `key` with `modifiers`, or empty. A
    /// punctuation key matches with Shift or without, for layouts that need Shift to type it.
    Q_INVOKABLE static QString noteAction(int key, int modifiers);
    /// The label of another action whose shortcuts include `sequence`, or empty. Those that
    /// cannot change count too, so their keys are never given away.
    Q_INVOKABLE static QString conflict(const QString &id, const QString &sequence);
    /// The id of the action conflict() names, or empty.
    Q_INVOKABLE static QString conflictId(const QString &id, const QString &sequence);
    /// The keys of the action `id`, as Settings keeps them, without `sequence`.
    Q_INVOKABLE static QString keysWithout(const QString &id, const QString &sequence);
    /// `key` with `modifiers` as Settings keeps a shortcut, or empty for a modifier alone.
    Q_INVOKABLE static QString sequenceFrom(int key, int modifiers);
    /// The first shortcut of `id` as the platform writes it, or empty when it has none.
    Q_INVOKABLE static QString keyText(const QString &id);
    /// The window's actions for the command palette, as actionList() gives them, best match
    /// for `query` first, leaving out those in `unavailable` and the palette itself.
    Q_INVOKABLE static QVariantList commands(const QString &query, const QStringList &unavailable);
    /// What vi's `:` calls action `id`: its id's words, each capitalized, as CopyLink.
    Q_INVOKABLE static QString commandName(const QString &id);
    /// The palette's actions as vi's `:` commands, each `{text, detail}`: its name and label.
    Q_INVOKABLE static QVariantList viCommands();
    /// The palette's action that `:` `typed` names in any case, with or without hyphens
    /// between its words, as `CopyLink`, `copylink` or `copy-link`; or empty.
    Q_INVOKABLE static QString viCommandAction(const QString &typed);
    /// Vi mode's action in Read mode for `keys`, as `{id, partial}`: its id or empty, and
    /// whether `keys` begins a longer one.
    Q_INVOKABLE static QVariantMap readAction(const QString &keys);
    /// The action in `scope` whose vi keys are `keys`, or empty. `partial` says whether
    /// `keys` begins a longer one.
    [[nodiscard]] static QString viAction(const QString &scope, const QString &keys,
                                          bool *partial = nullptr);
    /// The window's vi action for Ctrl and a letter, such as Ctrl+O to go back, or empty.
    [[nodiscard]] static QString viControlAction(const QKeyEvent *event);

    /// actionList(), again whenever the shortcuts chosen change.
    [[nodiscard]] QVariantList keyActions() const override { return actionList(); }

protected:
    [[nodiscard]] QString leaderAction(const QString &key) const override;
    /// The window's vi action, from viAction() in the "window" scope.
    [[nodiscard]] QString viAction(const QString &keys, bool *partial) const override;
    [[nodiscard]] QString controlAction(const QKeyEvent *event) const override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    [[nodiscard]] static QVariantList toList(const QList<KeyAction> &actions);
};

} // namespace jot
