#include "KeyRouter.h"
#include "SettingsForeign.h"

#include "jot/Settings.h"

#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestKeyRouter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void namesActionsForViCommands();
    void init();
    void singleKeysAct();
    void goesBackWithCtrlOAndTheMouse();
    void gStartsATwoKeyCommand();
    void leaderTakesTheNextKey();
    void leaderGivesUpAfterItsTimeout();
    void offLetsKeysThrough();
    void everyKeyMeansOneThing();
    void listsShortcutsAsThePlatformWritesThem();
    void paletteFindsCommandsByName();
    void builtInShortcutsDoNotClash();
    void viControlKeysAreTheirOwn();
    void chosenShortcutsTakeTheirPlace();
    void matchesTheNotesFormattingKeys();
    void recordsAKeyAsSettingsKeepIt();

private:
    std::unique_ptr<KeyRouter> m_router;
    std::unique_ptr<QSignalSpy> m_triggered;

    QStringList triggered() const
    {
        QStringList ids;
        for (const QList<QVariant> &call : *m_triggered)
            ids << call.first().toString();
        return ids;
    }
};

void TestKeyRouter::init()
{
    m_router = std::make_unique<KeyRouter>();
    m_router->setProperty("viMode", true);
    m_triggered = std::make_unique<QSignalSpy>(m_router.get(), &KeyRouter::triggered);
}

void TestKeyRouter::singleKeysAct()
{
    QVERIFY(m_router->press(u"j"_s));
    QVERIFY(m_router->press(u"G"_s));
    QVERIFY(m_router->press(u"?"_s));
    // The note's own keys are not the window's.
    QVERIFY(!m_router->press(u"x"_s));
    QCOMPARE(triggered(), (QStringList{u"nextNote"_s, u"lastNote"_s, u"help"_s}));
}

void TestKeyRouter::goesBackWithCtrlOAndTheMouse()
{
    QQuickWindow window;
    m_router->setWindow(&window);
    // What the window's events meet before anything in it.
    QObject *filter = m_router.get();
    // In vi mode, Ctrl+O and Ctrl+I go back and forward, as vim's jump list does.
    QKeyEvent back(QEvent::KeyPress, Qt::Key_O, Qt::ControlModifier, u"\x0f"_s);
    QVERIFY(filter->eventFilter(&window, &back));
    QKeyEvent forward(QEvent::KeyPress, Qt::Key_I, Qt::ControlModifier, u"\t"_s);
    QVERIFY(filter->eventFilter(&window, &forward));
    // Other Ctrl keys are left to the shortcuts.
    QKeyEvent bold(QEvent::KeyPress, Qt::Key_B, Qt::ControlModifier, u"\x02"_s);
    QVERIFY(!filter->eventFilter(&window, &bold));
    // A mouse's back and forward buttons, vi mode or not.
    m_router->setProperty("viMode", false);
    QVERIFY(!filter->eventFilter(&window, &back));
    for (const Qt::MouseButton button : {Qt::BackButton, Qt::ForwardButton, Qt::LeftButton}) {
        QMouseEvent press(QEvent::MouseButtonPress, QPointF(5, 5), QPointF(5, 5), button, button,
                          Qt::NoModifier);
        QCOMPARE(filter->eventFilter(&window, &press), button != Qt::LeftButton);
    }
    QCOMPARE(triggered(), (QStringList{u"goBack"_s, u"goForward"_s, u"goBack"_s, u"goForward"_s}));
}

void TestKeyRouter::gStartsATwoKeyCommand()
{
    QVERIFY(m_router->press(u"g"_s));
    QCOMPARE(m_router->pending(), u"g"_s);
    QVERIFY(m_router->press(u"g"_s));
    QCOMPARE(m_router->pending(), QString());
    // A g that leads nowhere lets the next key act on its own.
    m_router->press(u"g"_s);
    QVERIFY(m_router->press(u"k"_s));
    QCOMPARE(triggered(), (QStringList{u"firstNote"_s, u"previousNote"_s}));
}

void TestKeyRouter::leaderTakesTheNextKey()
{
    QSignalSpy pending(m_router.get(), &KeyRouter::pendingChanged);
    QVERIFY(m_router->press(u","_s));
    QCOMPARE(m_router->pending(), u"leader"_s);
    QVERIFY(m_router->press(u"t"_s));
    // A key the leader does not know is swallowed, not acted on.
    m_router->press(u","_s);
    QVERIFY(m_router->press(u"z"_s));
    QCOMPARE(triggered(), QStringList{u"tasks"_s});
    QCOMPARE(m_router->pending(), QString());
    QCOMPARE(pending.size(), 4);

    // Another leader, here Space.
    m_router->setProperty("leaderKey", u" "_s);
    QVERIFY(!m_router->press(u","_s));
    m_router->press(u" "_s);
    m_router->press(u"n"_s);
    QCOMPARE(triggered().last(), u"newNote"_s);
}

void TestKeyRouter::leaderGivesUpAfterItsTimeout()
{
    m_router->setProperty("leaderTimeout", 50);
    m_router->press(u","_s);
    QTRY_COMPARE(m_router->pending(), QString());
    // Then the key is an ordinary one again.
    m_router->press(u"j"_s);
    QCOMPARE(triggered(), QStringList{u"nextNote"_s});

    // With no timeout, it waits until told to stop.
    m_router->setProperty("leaderTimeout", 0);
    m_router->press(u","_s);
    QTest::qWait(100);
    QCOMPARE(m_router->pending(), u"leader"_s);
    m_router->cancel();
    QCOMPARE(m_router->pending(), QString());
}

void TestKeyRouter::offLetsKeysThrough()
{
    m_router->press(u","_s);
    // Turning vi mode off drops a command half typed.
    m_router->setProperty("viMode", false);
    QCOMPARE(m_router->pending(), QString());
    QVERIFY(!m_router->press(u"j"_s));
    QVERIFY(triggered().isEmpty());
}

void TestKeyRouter::everyKeyMeansOneThing()
{
    QSet<QString> ids, leader;
    QHash<QString, QSet<QString>> vi;
    for (const KeyAction &action : KeyRouter::actions()) {
        QVERIFY2(!ids.contains(action.id), qPrintable(action.id));
        ids.insert(action.id);
        QVERIFY2(QStringList({u"window"_s, u"list"_s, u"note"_s, u"visual"_s, u"read"_s})
                     .contains(action.scope),
                 qPrintable(action.id));
        // Each scope's vi keys are its own; a key may mean another thing elsewhere.
        if (!action.vi.isEmpty()) {
            QVERIFY2(!vi[action.scope].contains(action.vi), qPrintable(action.vi));
            vi[action.scope].insert(action.vi);
        }
        QVERIFY2(action.vi.isEmpty() || action.leader.isEmpty(), qPrintable(action.id));
        if (!action.leader.isEmpty()) {
            QVERIFY2(!leader.contains(action.leader), qPrintable(action.leader));
            leader.insert(action.leader);
        }
    }
    // No vi key may be a leader, or the leader could never be typed.
    for (const QString &scope : vi.keys()) {
        for (const QString &key : Settings::kLeaderKeys)
            QVERIFY2(!vi[scope].contains(key), qPrintable(scope + u' ' + key));
    }
    bool partial = false;
    QCOMPARE(KeyRouter::viAction(u"note"_s, u"d"_s, &partial), QString());
    QVERIFY(partial);
    QCOMPARE(KeyRouter::viAction(u"note"_s, u"dd"_s, &partial), u"deleteLine"_s);
    QVERIFY(!partial);
}

void TestKeyRouter::listsShortcutsAsThePlatformWritesThem()
{
    QHash<QString, QStringList> keys;
    for (const QVariant &action : KeyRouter::actionList()) {
        const QVariantMap map = action.toMap();
        keys.insert(map.value(u"id"_s).toString(), map.value(u"keys"_s).toStringList());
    }
    QCOMPARE(keys.value(u"goTo"_s), QStringList{u"Ctrl+P"_s});
    QVERIFY(keys.value(u"newNote"_s).contains(u"Ctrl+N"_s));
    QCOMPARE(keys.value(u"quit"_s), QStringList{u"Ctrl+Q"_s});
    QCOMPARE(keys.value(u"syncNow"_s), QStringList{u"F5"_s});
    // What is not a shortcut is shown as it is written.
    QCOMPARE(keys.value(u"linkTarget"_s), QStringList{u"]("_s});
    QCOMPARE(keys.value(u"follow"_s), QStringList{u"Ctrl+Click"_s});
    QCOMPARE(keys.value(u"left"_s), QStringList());
}

void TestKeyRouter::paletteFindsCommandsByName()
{
    const auto ids = [](const QVariantList &commands) {
        QStringList found;
        for (const QVariant &command : commands)
            found << command.toMap().value(u"id"_s).toString();
        return found;
    };
    // With nothing typed, every window command in the table's order, but not the palette.
    const QStringList all = ids(KeyRouter::commands({}, {}));
    QCOMPARE(all.first(), u"newNote"_s);
    QVERIFY(all.contains(u"about"_s));
    QVERIFY(!all.contains(u"commands"_s));
    // Neither the note's keys, which belong to the editor.
    QVERIFY(!all.contains(u"bold"_s));

    const QStringList joplin = ids(KeyRouter::commands(u"joplin"_s, {}));
    QCOMPARE(joplin, QStringList{u"importJoplin"_s});
    // A command that cannot run now is left out.
    QVERIFY(ids(KeyRouter::commands(u"joplin"_s, {u"importJoplin"_s})).isEmpty());
    // The best match comes first, and the keys come along.
    const QVariantList newNote = KeyRouter::commands(u"new note"_s, {});
    QCOMPARE(newNote.first().toMap().value(u"id"_s), u"newNote"_s);
    QVERIFY(newNote.first().toMap().value(u"keys"_s).toStringList().contains(u"Ctrl+N"_s));
}

// Standard shortcuts are the platform theme's, so this needs a GUI application.
void TestKeyRouter::builtInShortcutsDoNotClash()
{
    // Those Jot writes out; the platform's standard keys may share one, as Back and the
    // previous tab do in some desktops.
    for (const KeyAction &action : KeyRouter::actions()) {
        if (!action.editable)
            continue;
        for (const QVariant &key : action.standard) {
            if (key.typeId() == QMetaType::Int)
                continue;
            const QString taken = KeyRouter::conflict(action.id, key.toString());
            QVERIFY2(taken.isEmpty(), qPrintable(action.id + u' ' + key.toString() + u' ' + taken));
        }
    }
}

void TestKeyRouter::viControlKeysAreTheirOwn()
{
    // Every key a window action has, the platform's standard ones included.
    QHash<QString, QString> window;
    for (const KeyAction &action : KeyRouter::actions()) {
        if (action.scope != u"window")
            continue;
        for (const QVariant &key : action.standard) {
            QList<QKeySequence> sequences;
            if (key.typeId() == QMetaType::Int)
                sequences = QKeySequence::keyBindings(QKeySequence::StandardKey(key.toInt()));
            else
                sequences = QKeySequence::listFromString(key.toString());
            for (const QKeySequence &sequence : sequences)
                window.insert(sequence.toString(QKeySequence::PortableText), action.id);
        }
    }
    // A vi key held with Ctrl does only its own thing in normal mode.
    for (const KeyAction &action : KeyRouter::actions()) {
        if (!action.vi.startsWith(u"Ctrl+"))
            continue;
        const QString other = window.value(action.vi);
        QVERIFY2(other.isEmpty() || other == action.id,
                 qPrintable(action.id + u' ' + action.vi + u' ' + other));
    }
    // Find and replace is not on Ctrl+R, which some desktops give it.
    QVERIFY(window.value(u"Ctrl+R"_s).isEmpty());
}

void TestKeyRouter::chosenShortcutsTakeTheirPlace()
{
    QTemporaryDir dir;
    Settings settings(dir.filePath(u"settings.ini"_s));
    SettingsForeign::s_instance = &settings;
    KeyRouter router;
    QSignalSpy changed(&router, &KeyRouter::actionsChanged);
    settings.setKeys(u"goTo"_s, u"Ctrl+Shift+G"_s);
    settings.setKeys(u"syncNow"_s, QString());
    // What a key does by its nature is not a shortcut to change.
    settings.setKeys(u"listItem"_s, u"Ctrl+L"_s);
    QCOMPARE(changed.count(), 3);

    const auto find = [](const QString &id) {
        for (const QVariant &each : KeyRouter::actionList()) {
            if (each.toMap().value(u"id"_s) == id)
                return each.toMap();
        }
        return QVariantMap();
    };
    QCOMPARE(find(u"goTo"_s).value(u"standard"_s).toList(), QVariantList{u"Ctrl+Shift+G"_s});
    QVERIFY(find(u"goTo"_s).value(u"custom"_s).toBool());
    QCOMPARE(find(u"goTo"_s).value(u"defaultKeys"_s).toStringList(), QStringList{u"Ctrl+P"_s});
    QVERIFY(find(u"syncNow"_s).value(u"standard"_s).toList().isEmpty());
    QCOMPARE(KeyRouter::keyText(u"syncNow"_s), QString());
    QCOMPARE(find(u"listItem"_s).value(u"keys"_s).toStringList(), QStringList{u"Return"_s});
    QVERIFY(!find(u"listItem"_s).value(u"custom"_s).toBool());
    // The palette shows the keys chosen.
    const QVariantList goTo = KeyRouter::commands(u"go to a note"_s, {});
    QCOMPARE(goTo.first().toMap().value(u"keys"_s).toStringList(), QStringList{u"Ctrl+Shift+G"_s});

    settings.resetKeys(u"goTo"_s);
    QCOMPARE(KeyRouter::keyText(u"goTo"_s), u"Ctrl+P"_s);
    SettingsForeign::s_instance = nullptr;
}

void TestKeyRouter::matchesTheNotesFormattingKeys()
{
    QCOMPARE(KeyRouter::noteAction(Qt::Key_B, Qt::ControlModifier), u"bold"_s);
    QCOMPARE(KeyRouter::noteAction(Qt::Key_X, Qt::ControlModifier | Qt::ShiftModifier),
             u"strike"_s);
    QCOMPARE(KeyRouter::noteAction(Qt::Key_Enter, Qt::ControlModifier), u"checkbox"_s);
    // The slash with Shift, as layouts that need Shift to type it send it.
    QCOMPARE(KeyRouter::noteAction(Qt::Key_Slash, Qt::ControlModifier | Qt::ShiftModifier),
             u"sourceMode"_s);
    QCOMPARE(KeyRouter::noteAction(Qt::Key_B, Qt::NoModifier), QString());
    QCOMPARE(KeyRouter::noteAction(Qt::Key_B, Qt::ControlModifier | Qt::AltModifier), QString());

    QTemporaryDir dir;
    Settings settings(dir.filePath(u"settings.ini"_s));
    SettingsForeign::s_instance = &settings;
    settings.setKeys(u"bold"_s, u"Ctrl+J"_s);
    QCOMPARE(KeyRouter::noteAction(Qt::Key_J, Qt::ControlModifier), u"bold"_s);
    QCOMPARE(KeyRouter::noteAction(Qt::Key_B, Qt::ControlModifier), QString());
    // A key another action has is said, wherever it works.
    QCOMPARE(KeyRouter::conflict(u"italic"_s, u"Ctrl+J"_s), u"Bold"_s);
    QCOMPARE(KeyRouter::conflictId(u"italic"_s, u"Ctrl+J"_s), u"bold"_s);
    QCOMPARE(KeyRouter::keysWithout(u"bold"_s, u"Ctrl+J"_s), QString());
    QCOMPARE(KeyRouter::conflict(u"bold"_s, u"Ctrl+J"_s), QString());
    QCOMPARE(KeyRouter::conflict(u"bold"_s, u"Ctrl+P"_s), u"Go to a note"_s);
    QCOMPARE(KeyRouter::conflict(u"goTo"_s, u"Ctrl+Shift+Q"_s), QString());
    // Keys that cannot change are taken too.
    QCOMPARE(KeyRouter::conflict(u"bold"_s, u"Ctrl+1"_s), u"Headings"_s);
    QVERIFY(!KeyRouter::conflict(
                 u"goTo"_s, QKeySequence(QKeySequence::Paste).toString(QKeySequence::PortableText))
                 .isEmpty());
    SettingsForeign::s_instance = nullptr;
}

void TestKeyRouter::recordsAKeyAsSettingsKeepIt()
{
    QCOMPARE(KeyRouter::sequenceFrom(Qt::Key_K, Qt::ControlModifier | Qt::ShiftModifier),
             u"Ctrl+Shift+K"_s);
    QCOMPARE(KeyRouter::sequenceFrom(Qt::Key_F7, Qt::NoModifier), u"F7"_s);
    QCOMPARE(KeyRouter::sequenceFrom(Qt::Key_Comma, Qt::ControlModifier), u"Ctrl+,"_s);
    QCOMPARE(KeyRouter::sequenceFrom(Qt::Key_Control, Qt::ControlModifier), QString());
    QCOMPARE(KeyRouter::sequenceFrom(Qt::Key_Shift, Qt::ShiftModifier), QString());
}

void TestKeyRouter::namesActionsForViCommands()
{
    QCOMPARE(KeyRouter::commandName(u"copyLink"_s), u"CopyLink"_s);
    QCOMPARE(KeyRouter::commandName(u"rename"_s), u"Rename"_s);
    // In any case, with or without hyphens.
    QCOMPARE(KeyRouter::viCommandAction(u"MoveTicked"_s), u"moveTicked"_s);
    QCOMPARE(KeyRouter::viCommandAction(u"moveticked"_s), u"moveTicked"_s);
    QCOMPARE(KeyRouter::viCommandAction(u"move-ticked"_s), u"moveTicked"_s);
    QCOMPARE(KeyRouter::viCommandAction(u" sort-list "_s), u"sortList"_s);
    QVERIFY(KeyRouter::viCommandAction(u"no-such-thing"_s).isEmpty());
    // The palette itself is not one.
    QVERIFY(KeyRouter::viCommandAction(u"commands"_s).isEmpty());
    bool listed = false;
    for (const QVariant &each : KeyRouter::viCommands())
        listed |= each.toMap().value(u"text"_s) == u"UntickAll"_s;
    QVERIFY(listed);
}

QTEST_MAIN(TestKeyRouter)
#include "tst_keyrouter.moc"
