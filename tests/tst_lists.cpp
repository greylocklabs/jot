#include "SettingsForeign.h"
#include "TrashModel.h"
#include "VaultController.h"
#include "greylock/ui/Theme.h"

#include "jot/Layout.h"
#include "jot/Settings.h"
#include "jot/Vault.h"

#include <QDirIterator>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QMimeData>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <functional>

Q_IMPORT_QML_PLUGIN(Jot_UiPlugin)
Q_IMPORT_QML_PLUGIN(Greylock_UiPlugin)

using namespace jot;
using namespace Qt::StringLiterals;

/// Drives the sidebar and the note list in a window: making and renaming notebooks by hand,
/// and the menus on notes and notebooks.
class TestLists : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { QQuickStyle::setStyle(u"Basic"_s); }
    void init();
    void cleanup();

    void leavesRoomUnderTheTitleBar();
    void renamesANotebookByDoubleClick();
    void escapeKeepsTheOldName();
    void renamesANoteInItsRow();
    void makesANotebookReadyToName();
    void dropsNotesAndNotebooksOnNotebooks();
    void noteMenuOffersNoTask();
    void favoritesFromTheNoteMenuShowInTheSidebar();
    void inboxShowsInTheSidebarWhileItHasToDos();
    void foldsTheSidebarsSections();
    void choosesSeveralNotes();
    void escapeLetsChosenNotebooksGo();
    void opensNotesInTabsFromTheList();
    void showsANoteOpenedFromElsewhere();
    void notebookMenuMakesANotebookInside();
    void aNotebookNameKeepsWhenClickedAway();
    void notebookMenuMakesADataFile();
    void trashAsksFirst();
    void trashShowsWhatWasDeletedAndBringsItBack();
    void trashSitsAtTheFootWithItsOwnHighlight();
    void rowsShowAPointer();
    void backlinkListsFoldUnderTheirHeadings();
    void trashDeletesForGoodOnlyOnceAsked();
    void confirmDialogOffersAThirdChoice();
    void searchLeadsIntoTheTrash();
    void columnBordersDragToResize();
    void deleteAsksFirstForNotesAndNotebooks();
    void searchHandsTheKeysBackToTheList();
    void badgesShowADotOrHowMany();
    void sortTurnsRoundBesideItsMenu();
    void searchFindsToDosToTick();
    void searchSuggestsKeysAndValues();
    void taskViewsLineUpWithTheAddButton();
    void taskViewsFitANarrowColumn();
    void untickingInDoneOpensItAgain();
    void schedulesAToDoByDoubleClick();
    void toDoMenuActsOnItsToDo();

private:
    /// The visible menu entry reading `text`, anywhere in the window.
    QQuickItem *menuEntry(const QString &text) const;
    void click(QQuickItem *item, Qt::MouseButton button = Qt::LeftButton,
               Qt::KeyboardModifiers modifiers = {});
    /// The sidebar entry labeled `label`, among those shown.
    QQuickItem *entry(const QString &label) const;
    QQuickItem *findItem(const std::function<bool(QQuickItem *)> &match,
                         QQuickItem *from = nullptr) const;
    void type(const QString &text);
    /// Drags `format` holding `data` onto `target`, as the desktop delivers a drag and drop.
    void drop(QQuickItem *target, const QString &format, const QString &data);

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Settings> m_settings;
    std::unique_ptr<VaultController> m_vault;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QObject> m_sidebar;
    std::unique_ptr<QObject> m_noteList;
    QString m_root;
};

void TestLists::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    m_root = m_dir->filePath(u"Notes"_s);
    const QString sample = QStringLiteral(JOT_SAMPLE_VAULT);
    QDirIterator files(sample, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString from = files.next();
        const QString to = m_root + from.mid(sample.size());
        QVERIFY(QDir().mkpath(QFileInfo(to).path()));
        QVERIFY(QFile::copy(from, to));
    }
    // Its settings too, as the folder has them, but none of the history or stats kept beside.
    QVERIFY(QDir().mkpath(m_root + u"/.jot"_s));
    QVERIFY(QFile::copy(sample + u"/.jot/vault.yaml"_s, m_root + u"/.jot/vault.yaml"_s));
    m_settings = std::make_unique<Settings>(m_dir->filePath(u"settings.ini"_s));
    SettingsForeign::s_instance = m_settings.get();
    m_vault = std::make_unique<VaultController>(*m_settings);
    m_vault->setIndexPath(m_dir->filePath(u"index.sqlite"_s));
    VaultController::setInstance(m_vault.get());
    QVERIFY(m_vault->openPath(m_root));

    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "Sidebar");
    m_sidebar.reset(component.create());
    QVERIFY2(m_sidebar, qPrintable(component.errorString()));
    QQmlComponent list(m_engine.get());
    list.loadFromModule("Jot.Ui", "NoteList");
    m_noteList.reset(list.create());
    QVERIFY2(m_noteList, qPrintable(list.errorString()));
    m_window = std::make_unique<QQuickWindow>();
    m_window->resize(640, 700);
    auto *item = qobject_cast<QQuickItem *>(m_sidebar.get());
    item->setParentItem(m_window->contentItem());
    item->setSize({320, 700});
    auto *notes = qobject_cast<QQuickItem *>(m_noteList.get());
    notes->setParentItem(m_window->contentItem());
    notes->setPosition({320, 0});
    notes->setSize({320, 700});
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void TestLists::sortTurnsRoundBesideItsMenu()
{
    auto *list = qobject_cast<QQuickItem *>(m_noteList.get());
    auto *direction = list->findChild<QQuickItem *>(u"sortDirection"_s);
    QVERIFY(direction);
    QTRY_VERIFY(direction->isVisible());
    // Newest first, as notes start, and pressed, oldest first, kept as the default.
    QCOMPARE(m_settings->noteSort(), u"updated"_s);
    QCOMPARE(direction->property("glyph").toString(), u"arrow-down"_s);
    click(direction);
    QTRY_COMPARE(m_settings->noteSort(), u"-updated"_s);
    QCOMPARE(m_vault->notes()->order(), u"-updated"_s);
    QCOMPARE(direction->property("glyph").toString(), u"arrow-up"_s);
    click(direction);
    QTRY_COMPARE(m_settings->noteSort(), u"updated"_s);
}

void TestLists::taskViewsLineUpWithTheAddButton()
{
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "TaskList");
    std::unique_ptr<QObject> tasks(component.create());
    QVERIFY2(tasks, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(tasks.get());
    item->setParentItem(m_window->contentItem());
    item->setSize({320, 700});
    auto *views = item->findChild<QQuickItem *>(u"taskViews"_s);
    auto *add = item->findChild<QQuickItem *>(u"addTask"_s);
    QVERIFY(views && add);
    // The switch is shorter than the button beside it, so both sit on the row's middle.
    const auto middle = [](QQuickItem *of) { return of->mapToScene({0, of->height() / 2}).y(); };
    QTRY_COMPARE(middle(views), middle(add));
}

void TestLists::taskViewsFitANarrowColumn()
{
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "TaskList");
    std::unique_ptr<QObject> tasks(component.create());
    QVERIFY2(tasks, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(tasks.get());
    item->setParentItem(m_window->contentItem());
    auto *full = item->findChild<QQuickItem *>(u"taskViews"_s);
    auto *brief = item->findChild<QQuickItem *>(u"taskViewsShort"_s);
    auto *menu = item->findChild<QQuickItem *>(u"taskViewsMenu"_s);
    auto *add = item->findChild<QQuickItem *>(u"addTask"_s);
    QVERIFY(full && brief && menu && add);
    // Which of the three shows, with the + still in the column beside it.
    const auto shown = [&] {
        QList<QQuickItem *> visible;
        for (QQuickItem *views : {full, brief, menu}) {
            if (views->isVisible())
                visible.append(views);
        }
        if (visible.size() != 1 || !add->isVisible())
            return static_cast<QQuickItem *>(nullptr);
        const qreal right = add->mapToItem(item, {add->width(), 0}).x();
        const qreal views = visible.first()->mapToItem(item, {visible.first()->width(), 0}).x();
        return right <= item->width() && views < add->mapToItem(item, {0, 0}).x() ? visible.first()
                                                                                  : nullptr;
    };
    const qreal margins = 2 * 16 + 8 + add->width();

    item->setSize({full->implicitWidth() + margins, 700});
    QTRY_COMPARE(shown(), full);
    item->setSize({brief->implicitWidth() + margins, 700});
    QTRY_COMPARE(shown(), brief);
    item->setSize({brief->implicitWidth() + margins - 1, 700});
    QTRY_COMPARE(shown(), menu);
    item->setSize({140, 700});
    QTRY_COMPARE(shown(), menu);
    // Its menu is as wide as its entries need, however narrow the button.
    QMetaObject::invokeMethod(menu, "clicked");
    auto *card = menu->findChild<QObject *>(u"dropdownMenu"_s);
    QVERIFY(card);
    QTRY_VERIFY(card->property("opened").toBool());
    QVERIFY(card->property("width").toReal() > menu->width());
    auto *entries = card->property("contentItem").value<QQuickItem *>();
    QQuickItem *upcoming = findItem(
        [](QQuickItem *each) {
            return each->inherits("QQuickText") && each->property("text") == u"Upcoming"_s;
        },
        entries);
    QVERIFY(upcoming);
    QTRY_VERIFY(!upcoming->property("truncated").toBool());
    QMetaObject::invokeMethod(card, "close");

    // The menu shows and sets the same view as the switches.
    m_vault->tasks()->setProperty("view", u"anytime"_s);
    QCOMPARE(menu->property("currentValue").toString(), u"anytime"_s);
    QCOMPARE(brief->property("current").toInt(), 2);
}

void TestLists::untickingInDoneOpensItAgain()
{
    QVERIFY(m_vault->setTaskDone(u"Ashfall/Characters/Soren.md"_s, 7, true));
    m_vault->tasks()->setView(u"done"_s);
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "TaskList");
    std::unique_ptr<QObject> tasks(component.create());
    QVERIFY2(tasks, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(tasks.get());
    item->setParentItem(m_window->contentItem());
    item->setSize({480, 700});
    QQuickItem *box = nullptr;
    QTRY_VERIFY((box = findItem(
                     [](QQuickItem *each) {
                         const QQuickItem *row =
                             each->parentItem() ? each->parentItem()->parentItem() : nullptr;
                         return each->isVisible() && each->objectName() == u"taskBox"_s && row &&
                                row->property("path").toString() ==
                                    u"Ashfall/Characters/Soren.md"_s;
                     },
                     item)));
    const int count = m_vault->tasks()->rowCount();
    QVERIFY(QMetaObject::invokeMethod(box, "clicked"));
    QTRY_COMPARE(m_vault->tasks()->rowCount(), count - 1);
    QString error;
    QVERIFY(notefile::read(m_root + u"/Ashfall/Characters/Soren.md"_s, &error)
                ->contains(u"- [ ] decide what he wants"_s));
}

void TestLists::schedulesAToDoByDoubleClick()
{
    m_vault->tasks()->setView(u"all"_s);
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "TaskList");
    std::unique_ptr<QObject> tasks(component.create());
    QVERIFY2(tasks, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(tasks.get());
    item->setParentItem(m_window->contentItem());
    item->setSize({480, 700});
    const auto rowFor = [&](const QString &path) {
        return findItem(
            [&path](QQuickItem *each) {
                return each->isVisible() && each->property("path").toString() == path &&
                       each->property("wording").isValid();
            },
            item);
    };
    QQuickItem *row = nullptr;
    QTRY_VERIFY(row = rowFor(u"Ashfall/Characters/Soren.md"_s));
    const auto doubleClick = [&](QQuickItem *at) {
        QTest::mouseDClick(m_window.get(), Qt::LeftButton, {},
                           at->mapToScene({at->width() / 2, at->height() / 2}).toPoint());
    };
    const auto set = [&](const QString &when) {
        QQuickItem *input = nullptr;
        QTRY_VERIFY(input = findItem(
                        [](QQuickItem *each) {
                            return each->objectName() == u"scheduleInput"_s && each->isVisible();
                        },
                        m_window->contentItem()));
        input->setProperty("text", when);
        input->forceActiveFocus();
        QTest::keyClick(m_window.get(), Qt::Key_Return);
    };
    // A checkbox's day is written on its line in its note.
    doubleClick(row);
    set(u"2030-01-02 every week"_s);
    QString error;
    QTRY_VERIFY(
        notefile::read(m_root + u"/Ashfall/Characters/Soren.md"_s, &error)
            ->contains(u"- [ ] decide what he wants by act two @weekly @due 2030-01-02 @p3"_s));
    QTRY_VERIFY(row = rowFor(u"Inbox/Groceries.md"_s));
    doubleClick(row);
    set(u"2030-01-03"_s);
    QTRY_VERIFY(notefile::read(m_root + u"/Inbox/Groceries.md"_s, &error)
                    ->startsWith(u"- [ ] Groceries @due 2030-01-03 @p3"_s));
}

void TestLists::toDoMenuActsOnItsToDo()
{
    m_vault->tasks()->setView(u"all"_s);
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "TaskList");
    std::unique_ptr<QObject> tasks(component.create());
    QVERIFY2(tasks, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(tasks.get());
    item->setParentItem(m_window->contentItem());
    item->setSize({480, 700});
    const QString soren = u"Ashfall/Characters/Soren.md"_s;
    const auto rowFor = [&](const QString &path) {
        return findItem(
            [&path](QQuickItem *each) {
                return each->isVisible() && each->property("path").toString() == path &&
                       each->property("wording").isValid();
            },
            item);
    };
    const auto choose = [&](const QString &path, const QString &entry) {
        QQuickItem *row = nullptr;
        QTRY_VERIFY(row = rowFor(path));
        QTest::mouseClick(m_window.get(), Qt::RightButton, {},
                          row->mapToScene({row->width() / 2, row->height() / 2}).toPoint());
        QObject *menu = tasks->findChild<QObject *>(u"taskMenu"_s);
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("path").toString(), path);
        QObject *chosen = nullptr;
        QTRY_VERIFY(chosen = tasks->findChild<QObject *>(entry));
        QVERIFY(QMetaObject::invokeMethod(chosen, "triggered"));
        QMetaObject::invokeMethod(menu, "close");
    };
    const auto text = [this](const QString &path) {
        QString error;
        return notefile::read(m_root + u'/' + path, &error).value_or(QString());
    };

    choose(soren, u"taskPriority1"_s);
    QTRY_VERIFY(text(soren).contains(u"- [ ] decide what he wants by act two @p1"_s));
    choose(soren, u"taskTick"_s);
    QTRY_VERIFY(text(soren).contains(u"- [x] decide what he wants by act two"_s));

    // Deleted, its line goes, and comes back with undo.
    const QString before = text(soren);
    m_vault->tasks()->setView(u"all"_s);
    choose(u"Inbox/Groceries.md"_s, u"taskDelete"_s);
    QTRY_VERIFY(!text(u"Inbox/Groceries.md"_s).contains(u"Groceries @due"_s));
    QVERIFY(m_vault->undo());
    QVERIFY(text(u"Inbox/Groceries.md"_s).startsWith(u"- [ ] Groceries @due"_s));
    QCOMPARE(text(soren), before);

    // Going to the note leaves Tasks for its notebook, at the to-do's line.
    m_vault->setShowingTasks(true);
    choose(u"Inbox/Groceries.md"_s, u"taskGoToNote"_s);
    QVERIFY(!m_vault->showingTasks());
    QCOMPARE(m_vault->notes()->notebook(), u"Inbox"_s);
    QCOMPARE(m_vault->current(), u"Inbox/Groceries.md"_s);
}

void TestLists::cleanup()
{
    m_sidebar.reset();
    m_noteList.reset();
    m_window.reset();
    m_engine.reset();
    VaultController::setInstance(nullptr);
    m_vault.reset();
    SettingsForeign::s_instance = nullptr;
}

QQuickItem *TestLists::findItem(const std::function<bool(QQuickItem *)> &match,
                                QQuickItem *from) const
{
    if (!from)
        from = qobject_cast<QQuickItem *>(m_sidebar.get());
    for (QQuickItem *child : from->childItems()) {
        if (match(child))
            return child;
        if (QQuickItem *found = findItem(match, child))
            return found;
    }
    return nullptr;
}

QQuickItem *TestLists::entry(const QString &label) const
{
    return findItem([&label](QQuickItem *item) {
        return item->isVisible() && item->property("label").toString() == label;
    });
}

QQuickItem *TestLists::menuEntry(const QString &text) const
{
    return findItem(
        [&text](QQuickItem *item) {
            return item->isVisible() && item->inherits("QQuickMenuItem") &&
                   item->property("text").toString() == text;
        },
        m_window->contentItem());
}

void TestLists::click(QQuickItem *item, Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    // A row past the bottom of the window, which the list's order can put it, is scrolled into
    // view first, as a person would.
    for (QQuickItem *view = item->parentItem(); view; view = view->parentItem()) {
        if (!view->inherits("QQuickFlickable"))
            continue;
        const QRectF at = item->mapRectToItem(view, {0, 0, item->width(), item->height()});
        if (at.top() < 0 || at.bottom() > view->height()) {
            const qreal contentY = view->property("contentY").toReal();
            view->setProperty("contentY", std::max(0.0, contentY + at.top()));
            QCoreApplication::processEvents();
        }
        break;
    }
    QTest::mouseClick(m_window.get(), button, modifiers,
                      item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
}

void TestLists::type(const QString &text)
{
    for (const QChar c : text)
        QTest::keyClick(m_window.get(), c.toLatin1());
}

void TestLists::leavesRoomUnderTheTitleBar()
{
    QQuickItem *tasks = entry(u"Tasks"_s);
    QVERIFY(tasks);
    // With an emoji of its own, as Trash has.
    QVERIFY(findItem(
        [](QQuickItem *item) {
            return item->property("emoji").toString() == u"\u2705"_s &&
                   item->property("text").toString() == u"Tasks"_s;
        },
        tasks));
    QVERIFY(tasks->mapToScene({0, 0}).y() >= greylock::ui::Theme::instance()->space3());
}

void TestLists::renamesANotebookByDoubleClick()
{
    // Nested, chosen, so drawn bold, and with an emoji before its name: the name is typed over
    // where it was all the same.
    QVERIFY(m_vault->setNotebookEmoji(u"Ashfall/Places"_s, u"\U0001F3AD"_s));
    m_vault->notes()->setNotebook(u"Ashfall/Places"_s);
    // Where the name is drawn, to type the new one in the same place.
    const std::function<QQuickItem *(QQuickItem *)> named =
        [&named](QQuickItem *at) -> QQuickItem * {
        for (QQuickItem *child : at->childItems()) {
            if (child->property("emoji").toString() == u"\U0001F3AD"_s &&
                child->property("text").toString() == u"Places"_s && child->isVisible())
                return child;
            if (QQuickItem *found = named(child))
                return found;
        }
        return nullptr;
    };
    // The sidebar is made again for the emoji, and again once its file is seen to change; the
    // double-click waits for that to settle.
    QSignalSpy reloaded(m_vault.get(), &VaultController::notesChanged);
    while (reloaded.wait(1000))
        reloaded.clear();
    QQuickItem *places = nullptr;
    QQuickItem *label = nullptr;
    QTRY_VERIFY((places = entry(u"Places"_s)) && (label = named(places)) &&
                places->property("selected").toBool());
    const qreal nameX = label->mapToScene({label->property("nameX").toReal(), 0}).x();
    const auto renaming = [this] {
        return m_sidebar->property("renamingPath").toString() == u"Ashfall/Places"_s;
    };
    QTest::mouseDClick(m_window.get(), Qt::LeftButton, {},
                       places->mapToScene({places->width() / 2, places->height() / 2}).toPoint());
    QTRY_VERIFY(renaming());
    QQuickItem *field =
        findItem([](QQuickItem *item) { return item->objectName() == u"notebookName"_s; });
    QVERIFY(field);
    QVERIFY(qAbs(field->mapToScene({field->property("leftPadding").toReal(), 0}).x() - nameX) <
            0.5);
    QVERIFY(field->height() < places->height());
    type(u"Harbor"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);

    QTRY_VERIFY(QFileInfo(m_root + u"/Ashfall/Harbor"_s).isDir());
    QVERIFY(!QFileInfo::exists(m_root + u"/Ashfall/Places"_s));
    QCOMPARE(m_sidebar->property("renamingPath").toString(), QString());
    QTRY_VERIFY(entry(u"Harbor"_s));
}

void TestLists::escapeKeepsTheOldName()
{
    QQuickItem *places = entry(u"Places"_s);
    const QPoint center = places->mapToScene({places->width() / 2, places->height() / 2}).toPoint();
    QTest::mouseDClick(m_window.get(), Qt::LeftButton, {}, center);
    QTRY_VERIFY(!m_sidebar->property("renamingPath").toString().isEmpty());
    type(u"Nope"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(m_sidebar->property("renamingPath").toString(), QString());
    QVERIFY(QFileInfo(m_root + u"/Ashfall/Places"_s).isDir());
}

void TestLists::renamesANoteInItsRow()
{
    m_vault->notes()->setNotebook(u"Recipes"_s);
    auto *notes = qobject_cast<QQuickItem *>(m_noteList.get());
    QQuickItem *row = nullptr;
    QTRY_VERIFY(row = findItem(
                    [](QQuickItem *item) {
                        return item->property("path").toString() == u"Recipes/Pancakes.md"_s &&
                               item->isVisible();
                    },
                    notes));
    // A double-click types a new title in the row, the old one picked to type over.
    QTest::mouseDClick(m_window.get(), Qt::LeftButton, {},
                       row->mapToScene({row->width() / 2, row->height() / 2}).toPoint());
    QQuickItem *field = nullptr;
    QTRY_VERIFY(field = findItem(
                    [](QQuickItem *item) { return item->objectName() == u"noteName"_s; }, notes));
    QTRY_VERIFY(field->hasActiveFocus());
    QCOMPARE(field->property("selectedText").toString(), u"Pancakes"_s);
    type(u"Crepes"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(QFileInfo::exists(m_root + u"/Recipes/Crepes.md"_s));
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));
    QCOMPARE(m_noteList->property("renamingPath").toString(), QString());

    // As does Rename, from the menu or a key; Escape keeps the title it had.
    QMetaObject::invokeMethod(m_noteList.get(), "rename", Q_ARG(QVariant, u"Recipes/Crepes.md"_s));
    QTRY_VERIFY(
        findItem([](QQuickItem *item) { return item->objectName() == u"noteName"_s; }, notes));
    type(u"Waffles"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_COMPARE(m_noteList->property("renamingPath").toString(), QString());
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Crepes.md"_s));
}

void TestLists::makesANotebookReadyToName()
{
    QQuickItem *add =
        findItem([](QQuickItem *item) { return item->objectName() == u"addNotebook"_s; });
    QVERIFY(add);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      add->mapToScene({add->width() / 2, add->height() / 2}).toPoint());
    QTRY_COMPARE(m_sidebar->property("renamingPath").toString(), u"New notebook"_s);
    type(u"Ideas"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(QFileInfo(m_root + u"/Ideas"_s).isDir());
    QVERIFY(!QFileInfo::exists(m_root + u"/New notebook"_s));
}

void TestLists::drop(QQuickItem *target, const QString &format, const QString &data)
{
    // Rows made again after a move are placed a moment later; every row sits below Tasks.
    QTRY_VERIFY(target->mapToScene({0, 0}).y() > 0);
    QMimeData mime;
    mime.setData(format, data.toUtf8());
    const QPointF at = target->mapToScene({target->width() / 2, target->height() / 2});
    // Qt 6.12 takes a drag's position as a QPointF, and deprecates the QPoint it took before.
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    const QPointF dragAt = at;
#else
    const QPoint dragAt = at.toPoint();
#endif
    QDragEnterEvent enter(dragAt, Qt::MoveAction, &mime, Qt::LeftButton, {});
    QCoreApplication::sendEvent(m_window.get(), &enter);
    QDragMoveEvent move(dragAt, Qt::MoveAction, &mime, Qt::LeftButton, {});
    QCoreApplication::sendEvent(m_window.get(), &move);
    QDropEvent dropped(at, Qt::MoveAction, &mime, Qt::LeftButton, {});
    QCoreApplication::sendEvent(m_window.get(), &dropped);
}

void TestLists::dropsNotesAndNotebooksOnNotebooks()
{
    QTest::failOnWarning(QRegularExpression(u"\\.qml:"_s));
    drop(entry(u"Inbox"_s), u"application/x-jot-note"_s, u"Recipes/Pancakes.md"_s);
    QTRY_VERIFY(QFileInfo::exists(m_root + u"/Inbox/Pancakes.md"_s));

    QTRY_VERIFY(entry(u"Ashfall"_s));
    drop(entry(u"Ashfall"_s), u"application/x-jot-notebook"_s, u"Recipes"_s);
    QTRY_VERIFY(QFileInfo(m_root + u"/Ashfall/Recipes"_s).isDir());

    // All notes is the top of the vault.
    drop(entry(u"All notes"_s), u"application/x-jot-notebook"_s, u"Ashfall/Recipes"_s);
    QTRY_VERIFY(QFileInfo(m_root + u"/Recipes"_s).isDir());
}

void TestLists::noteMenuOffersNoTask()
{
    // Looked up each time, since the list makes its rows again when a note changes.
    const auto pancakes = [this] {
        return findItem(
            [](QQuickItem *item) {
                return item->isVisible() &&
                       item->property("path").toString() == u"Recipes/Pancakes.md"_s;
            },
            qobject_cast<QQuickItem *>(m_noteList.get()));
    };
    QVERIFY(pancakes());
    click(pancakes(), Qt::RightButton);
    // A to-do is a checkbox in a note, so a note is never made a task.
    QTRY_VERIFY(menuEntry(u"Open"_s));
    QVERIFY(!menuEntry(u"Make a task"_s));
}

void TestLists::favoritesFromTheNoteMenuShowInTheSidebar()
{
    const auto pancakes = [this] {
        return findItem(
            [](QQuickItem *item) {
                return item->isVisible() &&
                       item->property("path").toString() == u"Recipes/Pancakes.md"_s;
            },
            qobject_cast<QQuickItem *>(m_noteList.get()));
    };
    QVERIFY(pancakes());
    click(pancakes(), Qt::RightButton);
    QQuickItem *add = nullptr;
    QTRY_VERIFY(add = menuEntry(u"Add to favorites"_s));
    click(add);
    QTRY_VERIFY(m_vault->isFavorite(u"Recipes/Pancakes.md"_s));

    // Favorites in the sidebar lists it, as a notebook lists its notes.
    auto *favorites =
        qobject_cast<QQuickItem *>(m_sidebar.get())->findChild<QQuickItem *>(u"favorites"_s);
    QVERIFY(favorites && favorites->isVisible());
    click(favorites);
    QTRY_VERIFY(m_vault->notes()->favorites());
    QCOMPARE(m_vault->notes()->rowCount(), 1);
    QVERIFY(favorites->property("selected").toBool());

    // From its menu it goes again, and undo brings it back.
    QTRY_VERIFY(pancakes());
    click(pancakes(), Qt::RightButton);
    QQuickItem *remove = nullptr;
    QTRY_VERIFY(remove = menuEntry(u"Remove from favorites"_s));
    click(remove);
    QTRY_COMPARE(m_vault->notes()->rowCount(), 0);
    QVERIFY(m_vault->undo());
    QCOMPARE(m_vault->notes()->rowCount(), 1);
}

void TestLists::inboxShowsInTheSidebarWhileItHasToDos()
{
    auto *sidebar = qobject_cast<QQuickItem *>(m_sidebar.get());
    auto *inbox = sidebar->findChild<QQuickItem *>(u"inbox"_s);
    auto *tasks = findItem(
        [](QQuickItem *item) { return item->property("label").toString() == u"Tasks"_s; }, sidebar);
    QVERIFY(inbox && tasks);
    // Nothing waits in the inbox yet, so it is not listed.
    QCOMPARE(m_vault->tasks()->inboxCount(), 0);
    QVERIFY(!inbox->isVisible());

    // Quick add puts a to-do there, and the inbox is listed with how many wait.
    QVERIFY(m_vault->addQuickTask(u"Call Soren tomorrow"_s));
    QTRY_COMPARE(m_vault->tasks()->inboxCount(), 1);
    QTRY_VERIFY(inbox->isVisible() && inbox->height() > 0);
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    // It shows the inbox's own view, which is its, not Tasks'.
    QTRY_VERIFY(inbox->mapToScene({0, 0}).y() > tasks->mapToScene({0, 0}).y());
    click(inbox);
    QTRY_VERIFY(m_vault->showingTasks());
    QCOMPARE(m_vault->tasks()->view(), u"inbox"_s);
    QCOMPARE(m_vault->tasks()->rowCount(), 1);
    QVERIFY(inbox->property("selected").toBool());
    QVERIFY(!tasks->property("selected").toBool());
    // Tasks goes back to the view shown before.
    click(tasks);
    QTRY_COMPARE(m_vault->tasks()->view(), u"today"_s);
    QVERIFY(tasks->property("selected").toBool());

    // Sorted out of the inbox, it is listed no more.
    QVERIFY(m_vault->setTaskDone(u"Inbox.md"_s, 1, true));
    QTRY_COMPARE(m_vault->tasks()->inboxCount(), 0);
    QTRY_VERIFY(!inbox->isVisible());
}

void TestLists::foldsTheSidebarsSections()
{
    auto *sidebar = qobject_cast<QQuickItem *>(m_sidebar.get());
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    const auto row = [&](const QString &label) {
        return findItem(
            [&label](QQuickItem *item) {
                return item->property("isSidebarRow").toBool() && item->property("label") == label;
            },
            sidebar);
    };
    auto *notebooks = sidebar->findChild<QQuickItem *>(u"notebooksHeading"_s);
    auto *tags = sidebar->findChild<QQuickItem *>(u"tagsHeading"_s);
    QVERIFY(notebooks && tags);
    QTRY_VERIFY(row(u"Recipes"_s) && row(u"Recipes"_s)->isVisible());
    QTRY_VERIFY(row(u"#ashfall"_s) && row(u"#ashfall"_s)->isVisible());

    // A heading folds its rows away and leaves the other section's alone.
    click(notebooks);
    QTRY_VERIFY(!row(u"Recipes"_s)->isVisible());
    QVERIFY(row(u"#ashfall"_s)->isVisible());
    QCOMPARE(m_vault->foldedSidebar(), QStringList{u"notebooks"_s});
    // The vault remembers it on this computer.
    QCOMPARE(m_settings->foldedSidebar(m_root), QStringList{u"notebooks"_s});
    click(notebooks);
    QTRY_VERIFY(row(u"Recipes"_s)->isVisible());
    QVERIFY(m_settings->foldedSidebar(m_root).isEmpty());
}

void TestLists::escapeLetsChosenNotebooksGo()
{
    QQuickItem *ashfall = nullptr;
    QTRY_VERIFY((ashfall = entry(u"Ashfall"_s)));
    // Not so soon after the last test's click that the two make a double click.
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    click(ashfall, Qt::LeftButton, {});
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    click(entry(u"Recipes"_s), Qt::LeftButton, Qt::ControlModifier);
    QCOMPARE(m_sidebar->property("chosenNotebooks").toStringList().size(), 2);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QVERIFY(m_sidebar->property("chosenNotebooks").toStringList().isEmpty());
}

void TestLists::choosesSeveralNotes()
{
    const auto rowOf = [this](const QString &path) {
        return findItem(
            [&path](QQuickItem *item) {
                return item->isVisible() && item->property("path").toString() == path;
            },
            qobject_cast<QQuickItem *>(m_noteList.get()));
    };
    const auto clickWith = [this](QQuickItem *item, Qt::KeyboardModifiers modifiers) {
        click(item, Qt::LeftButton, modifiers);
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    };
    const auto chosen = [this] { return m_noteList->property("chosen").toStringList(); };
    QTRY_VERIFY(rowOf(u"Recipes/Pancakes.md"_s));
    // Not so soon after the last test's click that the two make a double click.
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    clickWith(rowOf(u"Recipes/Pancakes.md"_s), {});
    QTRY_COMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);

    // Ctrl+click chooses another, with the one shown, and opens nothing.
    clickWith(rowOf(u"Recipes/Sourdough.md"_s), Qt::ControlModifier);
    QCOMPARE(chosen(), (QStringList{u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s}));
    QCOMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);
    QCOMPARE(m_vault->tabs().size(), 1);
    auto *bar = m_noteList->findChild<QObject *>(u"choiceToast"_s);
    QTRY_VERIFY(bar->property("visible").toBool());
    QCOMPARE(bar->property("what").toString(), u"2 notes chosen"_s);
    // Its X's highlight is round, as the pill around it is.
    auto *clear = bar->findChild<QQuickItem *>(u"choiceClear"_s);
    QVERIFY(clear);
    auto *highlight = clear->property("background").value<QQuickItem *>();
    QCOMPARE(highlight->property("radius").toReal(), highlight->height() / 2);
    QVERIFY(rowOf(u"Recipes/Sourdough.md"_s)->property("chosen").toBool());
    // Ctrl+click again lets it go.
    clickWith(rowOf(u"Recipes/Sourdough.md"_s), Qt::ControlModifier);
    QCOMPARE(chosen(), QStringList{u"Recipes/Pancakes.md"_s});
    QTRY_VERIFY(!bar->property("visible").toBool());

    // Ctrl+A chooses them all, and Escape lets them go.
    auto *list = findItem([](QQuickItem *item) { return item->inherits("QQuickListView"); },
                          qobject_cast<QQuickItem *>(m_noteList.get()));
    list->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(chosen().size(), m_vault->notes()->rowCount());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QVERIFY(chosen().isEmpty());

    // The menu on one of them offers what can be done to them all.
    clickWith(rowOf(u"Recipes/Sourdough.md"_s), Qt::ControlModifier);
    QVERIFY(QMetaObject::invokeMethod(
        m_noteList.get(), "showMenu", Q_ARG(QVariant, u"Recipes/Sourdough.md"_s),
        Q_ARG(QVariant, QVariant::fromValue(list)), Q_ARG(QVariant, 10), Q_ARG(QVariant, 10)));
    auto *menu = m_noteList->findChild<QObject *>(u"bulkMenu"_s);
    QTRY_VERIFY(menu->property("opened").toBool());
    // With none of them a favorite, there is nothing to take out of the favorites.
    QVERIFY(
        !m_noteList->findChild<QObject *>(u"bulkRemoveFavorites"_s)->property("enabled").toBool());
    QVERIFY(m_noteList->findChild<QObject *>(u"bulkAddFavorites"_s)->property("enabled").toBool());
    QMetaObject::invokeMethod(menu, "close");
    // A plain click lets them go and opens the note.
    clickWith(rowOf(u"Welcome.md"_s), {});
    QVERIFY(chosen().isEmpty());
    QTRY_COMPARE(m_vault->current(), u"Welcome.md"_s);
}

void TestLists::opensNotesInTabsFromTheList()
{
    const auto rowOf = [this](const QString &path) {
        return findItem(
            [&path](QQuickItem *item) {
                return item->isVisible() && item->property("path").toString() == path;
            },
            qobject_cast<QQuickItem *>(m_noteList.get()));
    };
    const auto clickWith = [this](QQuickItem *item, Qt::MouseButton button,
                                  Qt::KeyboardModifiers modifiers) {
        click(item, button, modifiers);
    };
    QTRY_VERIFY(rowOf(u"Recipes/Pancakes.md"_s));
    click(rowOf(u"Recipes/Pancakes.md"_s));
    QTRY_COMPARE(m_vault->current(), u"Recipes/Pancakes.md"_s);

    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    clickWith(rowOf(u"Recipes/Sourdough.md"_s), Qt::LeftButton, Qt::AltModifier);
    QTRY_COMPARE(m_vault->tabs(),
                 (QStringList{u"Recipes/Pancakes.md"_s, u"Recipes/Sourdough.md"_s}));
    QCOMPARE(m_vault->current(), u"Recipes/Sourdough.md"_s);

    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    QTRY_VERIFY(rowOf(u"Welcome.md"_s));
    clickWith(rowOf(u"Welcome.md"_s), Qt::MiddleButton, {});
    QTRY_COMPARE(m_vault->tabs().size(), 3);
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
}

void TestLists::showsANoteOpenedFromElsewhere()
{
    // Looking at Recipes, with Ashfall folded, a note in Ashfall/Places opens as a link would.
    m_vault->notes()->setNotebook(u"Recipes"_s);
    m_settings->setCollapsedNotebooks({u"Ashfall"_s});
    m_vault->notebooks()->rebuild();
    QTRY_VERIFY(!entry(u"Places"_s));
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    // Its notebook is shown and unfolded, and its row is in the list.
    QTRY_COMPARE(m_vault->notes()->notebook(), u"Ashfall/Places"_s);
    QVERIFY(!m_settings->collapsedNotebooks().contains(u"Ashfall"_s));
    QTRY_VERIFY(entry(u"Places"_s));
    QVERIFY(m_vault->notes()->rowOf(u"Ashfall/Places/The Ferry.md"_s) >= 0);
    // Looking around afterwards leaves the note open, even as it is edited.
    m_vault->notes()->setNotebook(u"Recipes"_s);
    QCOMPARE(m_vault->current(), u"Ashfall/Places/The Ferry.md"_s);
    QCOMPARE(m_vault->notes()->notebook(), u"Recipes"_s);
    QString error;
    const QString ferry = m_root + u"/Ashfall/Places/The Ferry.md"_s;
    const QString was = *notefile::read(ferry, &error);
    QVERIFY(notefile::write(ferry, was + u"\nOne more line.\n"_s, &error));
    QTRY_VERIFY(m_vault->currentText().contains(u"One more line."_s));
    QTest::qWait(200);
    QCOMPARE(m_vault->notes()->notebook(), u"Recipes"_s);
    // A file the list never holds, as a note type's, leaves the list and its folds alone.
    m_settings->setCollapsedNotebooks({u"Ashfall"_s});
    m_vault->notebooks()->rebuild();
    m_vault->setCurrent(u".jot/types/character.yaml"_s);
    QTest::qWait(200);
    QCOMPARE(m_vault->notes()->notebook(), u"Recipes"_s);
    // A note in the tag's view, opened from it, leaves the tag's view up.
    m_vault->setShownTag(u"cast"_s);
    QTRY_VERIFY(m_vault->tagNotes()->rowOf(u"Ashfall/Characters/Soren.md"_s) >= 0);
    m_vault->setCurrent(u"Ashfall/Characters/Soren.md"_s);
    QTest::qWait(200);
    QCOMPARE(m_vault->shownTag(), u"cast"_s);
    m_vault->setShownTag(QString());
    // A note the list holds already opens without unfolding anything.
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QTest::qWait(200);
    QVERIFY(m_settings->collapsedNotebooks().contains(u"Ashfall"_s));
}

void TestLists::notebookMenuMakesANotebookInside()
{
    click(entry(u"Recipes"_s), Qt::RightButton);
    QTRY_VERIFY(menuEntry(u"New notebook inside"_s));
    click(menuEntry(u"New notebook inside"_s));
    QTRY_COMPARE(m_sidebar->property("renamingPath").toString(), u"Recipes/New notebook"_s);
    type(u"Breads"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(QFileInfo(m_root + u"/Recipes/Breads"_s).isDir());
}

void TestLists::aNotebookNameKeepsWhenClickedAway()
{
    click(entry(u"Recipes"_s), Qt::RightButton);
    QTRY_VERIFY(menuEntry(u"New notebook inside"_s));
    click(menuEntry(u"New notebook inside"_s));
    QTRY_COMPARE(m_sidebar->property("renamingPath").toString(), u"Recipes/New notebook"_s);
    type(u"Cakes"_s);
    // A click on the sidebar's empty space, which takes no focus from the field, keeps the name.
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    auto *sidebar = qobject_cast<QQuickItem *>(m_sidebar.get());
    QTest::mouseClick(
        m_window.get(), Qt::LeftButton, {},
        sidebar->mapToScene({sidebar->width() / 2, sidebar->height() - 90}).toPoint());
    QTRY_VERIFY(QFileInfo(m_root + u"/Recipes/Cakes"_s).isDir());
    QCOMPARE(m_sidebar->property("renamingPath").toString(), QString());
}

void TestLists::notebookMenuMakesADataFile()
{
    click(entry(u"Recipes"_s), Qt::RightButton);
    QTRY_VERIFY(menuEntry(u"New file"_s));
    click(menuEntry(u"New file"_s));
    QTRY_VERIFY(menuEntry(u"CSV file"_s));
    click(menuEntry(u"CSV file"_s));
    QTRY_COMPARE(m_vault->current(), u"Recipes/Untitled.csv"_s);
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Untitled.csv"_s));
}

void TestLists::trashAsksFirst()
{
    const auto sourdough = [this] {
        return findItem(
            [](QQuickItem *item) {
                return item->isVisible() &&
                       item->property("path").toString() == u"Recipes/Sourdough.md"_s;
            },
            qobject_cast<QQuickItem *>(m_noteList.get()));
    };
    click(sourdough(), Qt::RightButton);
    QTRY_VERIFY(menuEntry(u"Move to trash..."_s));
    click(menuEntry(u"Move to trash..."_s));
    // Nothing goes until the question is answered.
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Sourdough.md"_s));
    QQuickItem *confirm = nullptr;
    QTRY_VERIFY((confirm = findItem(
                     [](QQuickItem *item) {
                         return item->isVisible() && item->objectName() == u"confirmTrash"_s;
                     },
                     m_window->contentItem())));
    click(confirm);
    QTRY_VERIFY(!QFileInfo::exists(m_root + u"/Recipes/Sourdough.md"_s));
}

void TestLists::trashShowsWhatWasDeletedAndBringsItBack()
{
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    QTest::failOnWarning(QRegularExpression(u"qml|Error|Unable"_s));
    QQmlComponent listComponent(m_engine.get());
    listComponent.loadFromModule("Jot.Ui", "TrashList");
    std::unique_ptr<QObject> listObject(listComponent.create());
    QVERIFY2(listObject, qPrintable(listComponent.errorString()));
    QQmlComponent previewComponent(m_engine.get());
    previewComponent.loadFromModule("Jot.Ui", "TrashPreview");
    std::unique_ptr<QObject> previewObject(previewComponent.create());
    QVERIFY2(previewObject, qPrintable(previewComponent.errorString()));
    m_window->resize(1100, 700);
    auto *list = qobject_cast<QQuickItem *>(listObject.get());
    list->setParentItem(m_window->contentItem());
    list->setPosition({320, 0});
    list->setSize({320, 700});
    auto *preview = qobject_cast<QQuickItem *>(previewObject.get());
    preview->setParentItem(m_window->contentItem());
    preview->setPosition({640, 0});
    preview->setSize({460, 700});
    qobject_cast<QQuickItem *>(m_noteList.get())->setVisible(false);

    click(entry(u"Trash"_s));
    QTRY_VERIFY(m_vault->showingTrash());
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = findItem(
                     [](QQuickItem *item) {
                         return item->isVisible() &&
                                item->property("title").toString() == u"Sourdough"_s;
                     },
                     list)));
    click(row);
    QTRY_VERIFY(!list->property("chosen").toString().isEmpty());
    preview->setProperty("location", list->property("chosen"));
    QQuickItem *text =
        findItem([](QQuickItem *item) { return item->objectName() == u"trashedText"_s; }, preview);
    QVERIFY(text);
    QVERIFY(!text->property("text").toString().isEmpty());
    QVERIFY(!QFileInfo::exists(m_root + u"/Recipes/Sourdough.md"_s));
    click(findItem([](QQuickItem *item) { return item->objectName() == u"restoreTrashed"_s; },
                   preview));
    QTRY_VERIFY(QFileInfo::exists(m_root + u"/Recipes/Sourdough.md"_s));
    QVERIFY(!m_vault->showingTrash());
    QCOMPARE(m_vault->current(), u"Recipes/Sourdough.md"_s);
    // What it showed is gone, so the list chooses nothing.
    QTRY_COMPARE(list->property("chosen").toString(), QString());
}

void TestLists::rowsShowAPointer()
{
    // What opens on a click shows the hand, as links do.
    const auto pointing = [](QQuickItem *row) {
        const QList<QObject *> handlers = row->findChildren<QObject *>(Qt::FindDirectChildrenOnly);
        return std::ranges::any_of(handlers, [](QObject *handler) {
            return handler->inherits("QQuickHoverHandler") &&
                   handler->property("cursorShape").toInt() == Qt::PointingHandCursor;
        });
    };
    for (const QString &label : {u"Tasks"_s, u"Places"_s, u"Trash"_s}) {
        QQuickItem *row = entry(label);
        QVERIFY2(row && pointing(row), qPrintable(label));
    }
    QQuickItem *note = nullptr;
    QTRY_VERIFY((note = findItem(
                     [](QQuickItem *item) {
                         return item->inherits("QQuickAbstractButton") &&
                                !item->property("title").toString().isEmpty();
                     },
                     qobject_cast<QQuickItem *>(m_noteList.get()))));
    QVERIFY(pointing(note));
}

void TestLists::trashSitsAtTheFootWithItsOwnHighlight()
{
    QQuickItem *trash = entry(u"Trash"_s);
    QQuickItem *places = entry(u"Places"_s);
    QVERIFY(trash && places);
    const auto *sidebar = qobject_cast<QQuickItem *>(m_sidebar.get());
    QVERIFY(trash->mapToItem(sidebar, {0, trash->height()}).y() > sidebar->height() - 40);

    click(places);
    QTRY_VERIFY(places->property("selected").toBool());
    click(trash);
    QTRY_VERIFY(m_vault->showingTrash());
    QVERIFY(trash->property("selected").toBool());
    QVERIFY(!places->property("selected").toBool());

    // Its emoji changes and goes as a notebook's does.
    const auto shown = [&] {
        QQuickItem *label = findItem(
            [](QQuickItem *item) { return item->property("text").toString() == u"Trash"_s; },
            trash);
        return label ? label->property("emoji").toString() : u"none"_s;
    };
    QCOMPARE(shown(), Layout::defaultEmoji(u"trash"_s));
    QVERIFY(m_vault->setViewEmoji(u"trash"_s, u"\U0001F9FA"_s));
    QTRY_COMPARE(shown(), u"\U0001F9FA"_s);
    QVERIFY(m_vault->setViewEmoji(u"trash"_s, {}));
    QTRY_COMPARE(shown(), QString());

    // A trashed note's two lines sit in the middle of its row.
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    QQmlComponent listComponent(m_engine.get());
    listComponent.loadFromModule("Jot.Ui", "TrashList");
    std::unique_ptr<QObject> listObject(listComponent.create());
    QVERIFY2(listObject, qPrintable(listComponent.errorString()));
    auto *list = qobject_cast<QQuickItem *>(listObject.get());
    list->setParentItem(m_window->contentItem());
    list->setSize({320, 700});
    m_vault->setShowingTrash(true);
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = findItem(
                     [](QQuickItem *item) {
                         return item->isVisible() &&
                                item->property("title").toString() == u"Sourdough"_s;
                     },
                     list)));
    QQuickItem *title = findItem(
        [](QQuickItem *item) { return item->property("text").toString() == u"Sourdough"_s; }, row);
    QVERIFY(title);
    QQuickItem *lines = title->parentItem();
    const qreal above = lines->mapToItem(row, {0, 0}).y();
    const qreal below = row->height() - above - lines->height();
    QVERIFY2(qAbs(above - below) <= 1, qPrintable(u"%1 above, %2 below"_s.arg(above).arg(below)));
}

void TestLists::backlinkListsFoldUnderTheirHeadings()
{
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "Backlinks");
    std::unique_ptr<QObject> object(component.create());
    QVERIFY2(object, qPrintable(component.errorString()));
    auto *backlinks = qobject_cast<QQuickItem *>(object.get());
    backlinks->setParentItem(m_window->contentItem());
    backlinks->setWidth(320);
    const auto shown = [&](bool mention) {
        int count = 0;
        for (QQuickItem *item : backlinks->childItems()) {
            if (item->isVisible() && item->property("mention").isValid() &&
                item->property("mention").toBool() == mention)
                ++count;
        }
        return count;
    };
    const auto heading = [&](const char *name) {
        return findItem(
            [name](QQuickItem *item) { return item->objectName() == QLatin1String(name); },
            backlinks);
    };
    // Laid out: what shows stacks downwards, as the Column places it once the window draws.
    const auto laidOut = [backlinks] {
        qreal next = 0;
        for (QQuickItem *item : backlinks->childItems()) {
            if (!item->isVisible() || item->height() <= 0)
                continue;
            if (item->y() < next)
                return false;
            next = item->y() + item->height();
        }
        return true;
    };
    // Both open to begin with.
    QTRY_COMPARE(shown(false), 4);
    QCOMPARE(shown(true), 3);
    QTRY_VERIFY(laidOut());

    // Clicked on a heading with a size of its own, not a link under it.
    QVERIFY(heading("linkedHeading")->height() > 0);
    click(heading("linkedHeading"));
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Mara Vey.md"_s);
    QTRY_COMPARE(shown(false), 0);
    QCOMPARE(shown(true), 3);
    QTRY_VERIFY(laidOut());
    click(heading("mentionedHeading"));
    QTRY_COMPARE(shown(true), 0);
    QTRY_VERIFY(laidOut());
    click(heading("linkedHeading"));
    QTRY_COMPARE(shown(false), 4);
    QCOMPARE(shown(true), 0);
}

void TestLists::trashDeletesForGoodOnlyOnceAsked()
{
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    QVERIFY(m_vault->trashNote(u"Recipes/Pancakes.md"_s, false));
    m_vault->setShowingTrash(true);
    const auto load = [this](const char *type) {
        QQmlComponent component(m_engine.get());
        component.loadFromModule("Jot.Ui", type);
        std::unique_ptr<QObject> object(component.create());
        auto *item = qobject_cast<QQuickItem *>(object.get());
        item->setParentItem(m_window->contentItem());
        item->setSize({640, 700});
        return object;
    };
    const auto named = [this](const QString &name) {
        return findItem(
            [&name](QQuickItem *item) { return item->isVisible() && item->objectName() == name; },
            m_window->contentItem());
    };
    TrashModel *trash = m_vault->trash();
    QCOMPARE(trash->rowCount(), 2);

    std::unique_ptr<QObject> preview = load("TrashPreview");
    const QString location = trash->index(0).data(TrashModel::LocationRole).toString();
    preview->setProperty("location", location);
    click(named(u"deleteTrashed"_s));
    // Cancelling keeps it; confirming deletes it.
    QQuickItem *cancel = nullptr;
    QTRY_VERIFY((cancel = named(u"cancelButton"_s)));
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    click(cancel);
    QTRY_VERIFY(!named(u"cancelButton"_s));
    QVERIFY(QFileInfo::exists(location));
    click(named(u"deleteTrashed"_s));
    QQuickItem *confirm = nullptr;
    QTRY_VERIFY((confirm = named(u"confirmButton"_s)));
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    click(confirm);
    QTRY_VERIFY(!QFileInfo::exists(location));
    QCOMPARE(trash->rowCount(), 1);
    preview.reset();

    std::unique_ptr<QObject> list = load("TrashList");
    QTRY_VERIFY(!named(u"confirmButton"_s));
    click(named(u"emptyTrash"_s));
    QTRY_VERIFY((confirm = named(u"confirmButton"_s)));
    // Apart from the click before, so the two are not taken for a double click.
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    click(confirm);
    QTRY_COMPARE(trash->rowCount(), 0);
}

void TestLists::confirmDialogOffersAThirdChoice()
{
    QQmlComponent component(m_engine.get());
    component.setData(R"(import QtQuick
import Jot.Ui
Item {
    property string picked
    function ask() {
        dialog.destructive = false
        dialog.otherText = "Don't save"
        dialog.onOther = () => picked = "other"
        dialog.onDismiss = () => picked = "stay"
        dialog.ask("Save changes?", "", "Save", () => picked = "save")
    }
    function askPlain() {
        dialog.ask("Delete?", "", "Delete", null)
    }
    ConfirmDialog { id: dialog }
})",
                      QUrl());
    std::unique_ptr<QObject> object(component.create());
    QVERIFY2(object, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(object.get());
    item->setParentItem(m_window->contentItem());
    const auto named = [this](const QString &name) {
        return findItem(
            [&name](QQuickItem *item) { return item->isVisible() && item->objectName() == name; },
            m_window->contentItem());
    };
    const auto choose = [&](const QString &button) {
        QVERIFY(QMetaObject::invokeMethod(object.get(), "ask"));
        QQuickItem *found = nullptr;
        QTRY_VERIFY((found = named(button)));
        QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
        click(found);
        QTRY_VERIFY(!named(button));
    };

    choose(u"otherButton"_s);
    QCOMPARE(object->property("picked").toString(), u"other"_s);
    choose(u"confirmButton"_s);
    QCOMPARE(object->property("picked").toString(), u"save"_s);
    choose(u"cancelButton"_s);
    QCOMPARE(object->property("picked").toString(), u"stay"_s);

    // A plain question afterward has no third button left over.
    QVERIFY(QMetaObject::invokeMethod(object.get(), "askPlain"));
    QTRY_VERIFY(named(u"confirmButton"_s));
    QVERIFY(!named(u"otherButton"_s));
}

void TestLists::searchLeadsIntoTheTrash()
{
    QVERIFY(m_vault->trashNote(u"Recipes/Sourdough.md"_s, false));
    QVERIFY(m_vault->trashNote(u"Recipes/Pancakes.md"_s, false));
    m_vault->notes()->setQuery(u"sourdough"_s);
    QQuickItem *hit = nullptr;
    QTRY_VERIFY((hit = findItem(
                     [](QQuickItem *item) {
                         return item->isVisible() && item->objectName() == u"trashHit"_s;
                     },
                     qobject_cast<QQuickItem *>(m_noteList.get()))));
    QCOMPARE(hit->property("title").toString(), u"Sourdough"_s);
    // Read first: the row is made again once Trash reads the trash.
    const QString location = hit->property("location").toString();
    click(hit);
    QTRY_VERIFY(m_vault->showingTrash());
    QCOMPARE(m_vault->chosenTrashed(), location);

    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "TrashList");
    std::unique_ptr<QObject> object(component.create());
    auto *list = qobject_cast<QQuickItem *>(object.get());
    list->setParentItem(m_window->contentItem());
    list->setSize({640, 700});
    const auto row = [list](const QString &title) {
        return [list, title] {
            std::function<QQuickItem *(QQuickItem *)> walk = [&](QQuickItem *at) -> QQuickItem * {
                for (QQuickItem *child : at->childItems()) {
                    if (child->isVisible() && child->property("title").toString() == title &&
                        child->property("location").isValid())
                        return child;
                    if (QQuickItem *found = walk(child))
                        return found;
                }
                return nullptr;
            };
            return walk(list);
        };
    };
    QCOMPARE(list->property("chosen").toString(), m_vault->chosenTrashed());

    // Its own search narrows it.
    QTRY_VERIFY(row(u"Pancakes"_s)());
    m_vault->trash()->setQuery(u"sourdough"_s);
    QTRY_VERIFY(!row(u"Pancakes"_s)());
    m_vault->trash()->setQuery({});
    QTRY_VERIFY(row(u"Pancakes"_s)());

    // Right-clicking one offers to bring it back.
    click(row(u"Pancakes"_s)(), Qt::RightButton);
    QQuickItem *restore = nullptr;
    QTRY_VERIFY((restore = menuEntry(u"Restore"_s)));
    QVERIFY(menuEntry(u"Permanently delete..."_s));
    click(restore);
    QTRY_VERIFY(QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));
}

void TestLists::columnBordersDragToResize()
{
    QQmlComponent component(m_engine.get());
    // A row under the border that drags too, as the note list's rows do.
    component.setData("import Jot.Ui\nimport QtQuick\n"
                      "Item { property int asked: -1; property bool reset: false\n"
                      "  property bool rowDragged: false\n"
                      "  Item { width: 400; height: 200\n"
                      "    DragHandler { target: null\n"
                      "      onActiveChanged: if (active) parent.parent.rowDragged = true } }\n"
                      "  ColumnSplitter { objectName: 'splitter'; x: 100; height: 200\n"
                      "    columnWidth: 100; onResized: width => parent.asked = width\n"
                      "    onReset: parent.reset = true } }\n",
                      QUrl(u"qrc:/splitter.qml"_s));
    std::unique_ptr<QObject> holder(component.create());
    QVERIFY2(holder, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(holder.get());
    item->setParentItem(m_window->contentItem());
    item->setZ(100);
    item->setSize(m_window->size());
    QTest::qWait(50);

    const QPoint from(104, 100);
    QTest::mousePress(m_window.get(), Qt::LeftButton, {}, from);
    // Over the rows of the list beneath, whose own drags must not take over.
    for (int step = 1; step <= 6; ++step)
        QTest::mouseMove(m_window.get(), from + QPoint(10 * step, 0), 20);
    QTest::mouseRelease(m_window.get(), Qt::LeftButton, {}, from + QPoint(60, 0));
    QCOMPARE(holder->property("asked").toInt(), 160);
    QVERIFY(!holder->property("rowDragged").toBool());

    // A double click asks for the theme's width again.
    QTest::mouseDClick(m_window.get(), Qt::LeftButton, {}, from);
    QVERIFY(holder->property("reset").toBool());
}

void TestLists::deleteAsksFirstForNotesAndNotebooks()
{
    const auto confirm = [this] {
        return findItem(
            [](QQuickItem *item) {
                return item->isVisible() && item->objectName() == u"confirmTrash"_s;
            },
            m_window->contentItem());
    };
    // A note: chosen in the list, then Delete.
    QQuickItem *pancakes = findItem(
        [](QQuickItem *item) {
            return item->isVisible() &&
                   item->property("path").toString() == u"Recipes/Pancakes.md"_s;
        },
        qobject_cast<QQuickItem *>(m_noteList.get()));
    click(pancakes);
    QTest::keyClick(m_window.get(), Qt::Key_Delete);
    QTRY_VERIFY(confirm());
    QVERIFY(QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));
    click(confirm());
    QTRY_VERIFY(!QFileInfo::exists(m_root + u"/Recipes/Pancakes.md"_s));

    // A notebook: chosen in the sidebar, then Delete.
    QTRY_VERIFY(!confirm());
    click(entry(u"Places"_s));
    QTest::keyClick(m_window.get(), Qt::Key_Delete);
    QTRY_VERIFY(confirm());
    QVERIFY(QFileInfo(m_root + u"/Ashfall/Places"_s).isDir());
    click(confirm());
    QTRY_VERIFY(!QFileInfo::exists(m_root + u"/Ashfall/Places"_s));
}

void TestLists::searchHandsTheKeysBackToTheList()
{
    QQuickItem *list = findItem([](QQuickItem *item) { return item->inherits("QQuickListView"); },
                                qobject_cast<QQuickItem *>(m_noteList.get()));
    QVERIFY(list);
    const auto search = [this] {
        QMetaObject::invokeMethod(m_noteList.get(), "focusSearch");
        type(u"pan"_s);
        QCOMPARE(m_vault->notes()->property("query").toString(), u"pan"_s);
    };

    // Return keeps what was found and goes to the list.
    search();
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QVERIFY(list->hasActiveFocus());
    QCOMPARE(m_vault->notes()->property("query").toString(), u"pan"_s);

    // Escape clears it; in vi mode it leaves the box too, so j and k work at once.
    search();
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(m_vault->notes()->property("query").toString(), QString());
    QVERIFY(!list->hasActiveFocus());
    m_settings->setViMode(true);
    search();
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(m_vault->notes()->property("query").toString(), QString());
    QVERIFY(list->hasActiveFocus());
}

void TestLists::searchFindsToDosToTick()
{
    auto *list = qobject_cast<QQuickItem *>(m_noteList.get());
    // The words are in the Groceries note and in its to-dos, so both are found.
    m_vault->notes()->setProperty("query", u"oat"_s);
    const auto named = [&](const QString &name) {
        return findItem(
            [&name](QQuickItem *item) { return item->isVisible() && item->objectName() == name; },
            list);
    };
    QTRY_VERIFY(named(u"searchToDos"_s));
    QCOMPARE(m_vault->searchTasks()->rowCount(), 1);
    QQuickItem *box = nullptr;
    QTRY_VERIFY((box = named(u"searchToDoBox"_s)));
    // Ticked here, the note changes, and a search that is not for done ones lets it go.
    click(box);
    const auto groceries = [this] {
        QFile file(m_root + u"/Inbox/Groceries.md"_s);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    };
    QTRY_VERIFY(groceries().contains(u"- [x] oat milk"_s));
    QTRY_COMPARE(m_vault->searchTasks()->rowCount(), 0);
    m_vault->notes()->setProperty("query", u"oat is:done"_s);
    QTRY_COMPARE(m_vault->searchTasks()->rowCount(), 1);

    // What it cannot read is said under the box.
    m_vault->notes()->setProperty("query", u"oat mood:happy"_s);
    QQuickItem *problems = nullptr;
    QTRY_VERIFY((problems = named(u"searchProblems"_s)));
    QVERIFY(problems->property("text").toString().startsWith(u"mood:happy: "_s));
    m_vault->notes()->setProperty("query", QString());
    QTRY_VERIFY(!problems->isVisible());
    QVERIFY(!named(u"searchToDos"_s));
}

void TestLists::searchSuggestsKeysAndValues()
{
    QMetaObject::invokeMethod(m_noteList.get(), "focusSearch");
    type(u"ty"_s);
    QObject *popup = m_noteList->findChild<QObject *>(u"searchCompletions"_s);
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("visible").toBool());
    QCOMPARE(popup->property("items").toList().first().toMap().value(u"text"_s).toString(),
             u"type:"_s);
    // Tab takes it, and goes on to its values.
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(m_vault->notes()->property("query").toString(), u"type:"_s);
    QTRY_VERIFY(popup->property("visible").toBool());
    type(u"char"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(m_vault->notes()->property("query").toString(), u"type:Character"_s);
    // Return with none chosen goes to the notes, as it does without suggestions; chosen, it
    // takes one.
    type(u" i"_s);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(m_vault->notes()->property("query").toString(), u"type:Character in:"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    m_vault->notes()->setQuery(u"type:Character"_s);
    QMetaObject::invokeMethod(m_noteList.get(), "focusSearch");
    QTest::keyClick(m_window.get(), Qt::Key_End);
    // Escape lets the suggestions go, then the search.
    type(u" s"_s);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QVERIFY(!popup->property("visible").toBool());
    QCOMPARE(m_vault->notes()->property("query").toString(), u"type:Character s"_s);
}

void TestLists::badgesShowADotOrHowMany()
{
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "Badge");
    std::unique_ptr<QObject> badge(component.create());
    QVERIFY2(badge, qPrintable(component.errorString()));
    auto *item = qobject_cast<QQuickItem *>(badge.get());
    const auto shown = [&] {
        for (QQuickItem *child : item->childItems()) {
            if (child->isVisible())
                return child->property("text").toString();
        }
        return QString();
    };
    // With no count, a round dot.
    QCOMPARE(item->width(), item->height());
    QCOMPARE(shown(), QString());
    // A count, wider for more digits, and 99+ past that.
    badge->setProperty("count", 3);
    QCOMPARE(shown(), u"3"_s);
    const qreal one = item->width();
    badge->setProperty("count", 42);
    QVERIFY(item->width() >= one);
    badge->setProperty("count", 120);
    QCOMPARE(shown(), u"99+"_s);
    // Down with the button's face as it is pressed.
    const qreal y = item->y();
    badge->setProperty("sink", 2);
    QCOMPARE(item->y(), y + 2);
}

QTEST_MAIN(TestLists)
#include "tst_lists.moc"
