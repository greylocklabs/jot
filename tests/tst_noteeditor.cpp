#include "AppTheme.h"
#include "DataStyler.h"
#include "DataTableModel.h"
#include "KeyRouter.h"
#include "MarkdownStyler.h"
#include "SettingsForeign.h"
#include "VaultController.h"
#include "greylock/ui/Theme.h"

#include "jot/Settings.h"
#include "jot/Vault.h"

#include <QDataStream>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFontMetricsF>
#include <QImage>
#include <QInputMethodEvent>
#include <QLocale>
#include <QMimeData>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStyleHints>

#include <QClipboard>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QTest>

#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QtQml/qqmlextensionplugin.h>
#include <Sonnet/Speller>
#include <functional>

#include <algorithm>

Q_IMPORT_QML_PLUGIN(Jot_UiPlugin)
Q_IMPORT_QML_PLUGIN(Greylock_UiPlugin)

using namespace jot;
using namespace Qt::StringLiterals;

/// Drives the real editor in a window, since what matters is the text being drawn and
/// saved, which the models alone cannot show.
class TestNoteEditor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QQuickStyle::setStyle(u"Basic"_s);
        // Drawn math is cached, never in the user's own cache; the folder lasts the whole run,
        // as the fonts unpacked there are read as they are needed.
        qputenv("XDG_CACHE_HOME", m_cache.path().toUtf8());
    }
    void init();
    void cleanup();

    void drawsTheNoteAndKeepsDrawingItAcrossSwitches();
    void numbersANotesLinesWhenAsked();
    void warnsOfFrontMatterProblems();
    void showsPropertiesInPlaceOfFrontMatter();
    void offersATypeOnANoteWithoutFrontMatter();
    void attachesPickedFilesAtTheCursor();
    void showsAttachmentsAsSettingsSay();
    void viLeavesHiddenFrontMatterAlone();
    void opensALongNoteAtTheTop();
    void theTitleFollowsAnEditedTitleKey();
    void aTickFromTheTaskViewKeepsTheEditorsUndo();
    void undoesATickOnTheShownNote();
    void showsAndResolvesAConflictCopy();
    void goesBackToWhereTheCursorWas();
    void typingIsDrawnAndSaved();
    void findsAndReplacesInTheNote();
    void findScrollsToEachMatch();
    void viGlidesAndKeepsLinesAroundTheCursor();
    void viFindsWithSlash();
    void typingAfterAMoveIsSaved();
    void typingKeepsWindowsLineEndings();
    void anOutsideEditKeepsTheCursorWhereItWas();
    void showsImagesInPlaceOfTheirLinks();
    void sizesPicturesFromTheirAltText();
    void drawsCallouts();
    void foldsCallouts();
    void drawsFootnotes();
    void movesBlocksWithAltArrows();
    void pastesWebPagesAsMarkdown();
    void movesASectionToAnotherNote();
    void focusingPutsAwayWhatIsOutside();
    void focusesOnASection();
    void asksWhichNoteAnAmbiguousLinkMeans();
    void runsSlashCommands();
    void cancelsToDos();
    void drawsDiagramsInPlaceOfTheirText();
    void listsHeadingsInPlaceOfAContentsMarker();
    void readingFindsTheHeadingAContentsEntryNames();
    void readingShowsTheArrowAndAHandForClicks();
    void readingIndentsQuotesAStepWithABar();
    void readingFindsSelectsAndCopies();
    void readingTakesViKeys();
    void foldsHeadingsAway();
    void aNoteWithNothingToFoldHasNoArrows();
    void keepsFoldArrowsInView();
    void foldingKeepsItsLineInPlace();
    void foldingAllKeepsItsLineInPlace();
    void readsArrowKeepsItsLineInPlace();
    void foldsWhatIsUnderAListItem();
    void readFindsAListItemBelowEmbeds();
    void outlinesTheNoteBesideIt();
    void aTagLinkOpensTheTagsView();
    void showsTabsOverTheNote();
    void countsTheNotesWords();
    void recordsUnderAMicrophone();
    void keepsDeleteAwayFromTheTitle();
    void foldsFormattingThatDoesNotFitIntoAMenu();
    void fadesAllButTheParagraphInFocusMode();
    void keepsTheLineInTheMiddleForTypewriterScrolling();
    void showsOnlyTheNoteWhenDistractionFree();
    void showsCriticCommentsInTheMargin();
    void underlinesMisspelledWords();
    void playsSoundsWhereTheyAreEmbedded();
    void playsVideosWhereTheyAreEmbedded();
    void showsWebVideosAsCardsToPlay();
    void drawsMath();
    void readsMathAtHalfItsDrawnSize();
    void readsEachMathOnce();
    void keepsTheTopLineAcrossModes();
    void switchingAwayFromAPictureLeavesNoStalePlace();
    void formatsAndUndoesInOneStep();
    void formatsFromTheKeyboard();
    void setsAToDosDayAndRepeat();
    void continuesAndNestsLists();
    void indentsAndUnindentsLines();
    void indentsWithTheChosenUnit();
    void zoomsTheNote();
    void fillsInTablesWithTheKeys();
    void completesLinkTargetsFromTheKeyboard();
    void putsInEmojiTypedAfterAColon();
    void togglesSourceMode();
    void writesInTheChosenFont();
    void editsDataFilesAsPlainText();
    void colorsNumbersAndChecksDataFiles();
    void editsAListOfRecordsAsATable();
    void showsEachListOfAFileAsATab();
    void headsAOneListFileWithItsKey();
    void startsASchemaFromTheTable();
    void cardsSideBySideStayPut();
    void picksADayInADateColumn();
    void opensANoteLinkedFromATable();
    void checksATableAgainstItsSchema();
    void scrollsAWideTableAcross();
    void wrapsTheTableToolsWhenNarrow();
    void removingARowOrColumnAsksWithATrashCan();
    void readsTheNoteWithLinksAndBoxesToTick();
    void readsDiagramsAsPictures();
    void aClickMovesAToDoOn();
    void tickingARepeatingToDoWritesTheNext();
    void editsInViModes();
    void viClearsTheLineWhileInserting();
    void viActsOnWhatTheMouseSelects();
    void viActsOnTextObjects();
    void viKeepsTheCursorInViewOnScroll();
    void viScrollLeavesPicturesDrawn();
    void viKeysAndClicksKeepUpWithTheGlide();
    void readingStaysPutOnAClick();
    void opensAToDoInTheMiddleOfTheView();
    void runsViCommands();
    void viStatusLineGivesWayAsItNarrows();
    void completesFrontMatter();
    void hidesCountsButNotTargets();
    void rightClickOffersEditing();
    void savesByHandFromTheBar();
    void showsTheClosingFenceWithRoomBelow();
    void hidesTheBlankLineAfterFrontMatter();
    void fitsTheLineWidthInEachMode();
    void suggestsOnlyWhileTypingInVi();
    void undoesTitleEdits();
    void showsWhereViIsAlongTheFoot();
    void keepsOneCursorAcrossViModes();
    void formatsWithTheShortcutsChosen();
    void jumpsToACharacterInVi();
    void jumpsToEitherCaseInVi();
    void flashesWhatViYanks();
    void takesTextInputOnlyInInsertMode();
    void staysQuickAndStillInALongNote();
    void composesWithAnInputMethod();

private:
    /// Pixels in the body's area that are not the background, as a measure of text drawn.
    int inkBelowTitle();
    /// Pixels of the sample picture's lower half, a blue nothing else in the editor has.
    int blueInk();
    QQuickItem *find(const QString &name, QQuickItem *from = nullptr) const;

    QTemporaryDir m_cache;
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Settings> m_settings;
    std::unique_ptr<VaultController> m_vault;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QObject> m_editor;
    QString m_root;
};

void TestNoteEditor::init()
{
    // A binding that breaks in the editor or its bars prints a warning naming the QML file.
    QTest::failOnWarning(QRegularExpression(u"\\.qml:"_s));
    // A position past the end of the note, from one shown before or before an edit.
    QTest::failOnWarning(
        QRegularExpression(u"QTextCursor::setPosition: Position .* out of range"_s));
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
    // Where the view goes is checked at once; gliding there has a test of its own.
    m_settings->setSmoothScroll(false);
    // The editor reads the Settings singleton, which would otherwise be the user's own file.
    SettingsForeign::s_instance = m_settings.get();
    m_vault = std::make_unique<VaultController>(*m_settings);
    m_vault->setIndexPath(m_dir->filePath(u"index.sqlite"_s));
    m_vault->setSaveDelay(50);
    VaultController::setInstance(m_vault.get());
    QVERIFY(m_vault->openPath(m_root));
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);

    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.loadFromModule("Jot.Ui", "NoteEditor");
    m_editor.reset(component.create());
    QVERIFY2(m_editor, qPrintable(component.errorString()));
    m_window = std::make_unique<QQuickWindow>();
    m_window->setColor(greylock::ui::Theme::instance()->bg());
    m_window->resize(900, 700);
    auto *item = qobject_cast<QQuickItem *>(m_editor.get());
    item->setParentItem(m_window->contentItem());
    item->setSize(m_window->size());
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void TestNoteEditor::cleanup()
{
    m_editor.reset();
    m_window.reset();
    m_engine.reset();
    VaultController::setInstance(nullptr);
    m_vault.reset();
    SettingsForeign::s_instance = nullptr;
}

void TestNoteEditor::warnsOfFrontMatterProblems()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *warning = find(u"frontMatterProblems"_s);
    QVERIFY(!warning->isVisible());
    body->setProperty("text", u"---\ntags: [a]\ntarget: lots\n---\nBody\n"_s);
    QTRY_VERIFY(warning->isVisible());
    QVERIFY(warning->property("tip").toString().contains(u"lots"_s));
    // Hovered, it lists them.
    QTest::mouseMove(m_window.get(),
                     warning->mapToScene({warning->width() / 2, warning->height() / 2}).toPoint());
    QTRY_VERIFY(warning->property("hovered").toBool());
    auto *tip = warning->findChild<QObject *>(u"problemsTip"_s);
    QVERIFY(tip);
    QTRY_VERIFY(tip->property("item").value<QObject *>());
    QTRY_VERIFY(tip->property("item").value<QObject *>()->property("opened").toBool());
    QTest::mouseMove(m_window.get(), {5, 5});

    // Pressed, it goes to the line.
    body->setProperty("cursorPosition", 0);
    QMetaObject::invokeMethod(warning, "clicked");
    QCOMPARE(body->property("cursorPosition").toInt(), int(u"---\ntags: [a]\n"_s.size()));
    QVERIFY(body->hasActiveFocus());

    // In Read it leaves Read for the line.
    m_settings->setReadMode(true);
    QTRY_VERIFY(warning->isVisible());
    body->setProperty("cursorPosition", 0);
    QMetaObject::invokeMethod(warning, "clicked");
    QVERIFY(!m_settings->readMode());
    QTRY_VERIFY(body->hasActiveFocus());
    QCOMPARE(body->property("cursorPosition").toInt(), int(u"---\ntags: [a]\n"_s.size()));

    body->setProperty("text", u"---\ntarget: 300\n---\nBody\n"_s);
    QTRY_VERIFY(!warning->isVisible());

    // A value the note's type does not take, and a type the vault does not have. The vault
    // was given the starter types when it opened.
    body->setProperty("text", u"---\ntype: character\nstatus: sleeping\n---\nBody\n"_s);
    QTRY_VERIFY(warning->isVisible());
    QVERIFY(warning->property("tip").toString().contains(u"sleeping"_s));
    // Typing in the body, under the same front matter, keeps what was found.
    body->setProperty("text", u"---\ntype: character\nstatus: sleeping\n---\nMore body\n"_s);
    QTest::qWait(50);
    QVERIFY(warning->isVisible());
    QVERIFY(warning->property("tip").toString().contains(u"sleeping"_s));
    body->setProperty("text", u"---\ntype: Charcter\n---\nBody\n"_s);
    QTRY_VERIFY(warning->property("tip").toString().contains(u"Charcter"_s));
    body->setProperty("text", u"---\ntype: Character\nstatus: alive\n---\nBody\n"_s);
    QTRY_VERIFY(!warning->isVisible());

    // Another note, with no front matter, has none of this one's problems.
    body->setProperty("text", u"---\ntype: character\nstatus: sleeping\n---\nBody\n"_s);
    QTRY_VERIFY(warning->isVisible());
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    QTRY_VERIFY(!warning->isVisible());
    m_vault->setCurrent(u"Welcome.md"_s);

    // A link to a note of the wrong type, until that note changes type on disk.
    QFile court(m_root + u"/Ash Court.md"_s);
    QVERIFY(court.open(QIODevice::WriteOnly));
    court.write("---\ntype: Group\n---\n");
    court.close();
    QTRY_VERIFY(m_vault->index()->note(u"Ash Court.md"_s));
    body->setProperty("text", u"---\ntype: Character\nhome: \"[[Ash Court]]\"\n---\nBody\n"_s);
    QTRY_VERIFY(warning->isVisible());
    QVERIFY(court.open(QIODevice::WriteOnly));
    court.write("---\ntype: Location\n---\n");
    court.close();
    QTRY_VERIFY_WITH_TIMEOUT(!warning->isVisible(), 5000);
}

void TestNoteEditor::attachesPickedFilesAtTheCursor()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Trip.md"_s, u"Before.\nAfter.\n"_s, &error));
    QTRY_VERIFY(m_vault->index()->note(u"Trip.md"_s));
    m_vault->setCurrent(u"Trip.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), u"Before.\nAfter.\n"_s);
    QFile ticket(m_dir->filePath(u"ticket.pdf"_s));
    QVERIFY(ticket.open(QIODevice::WriteOnly));
    ticket.write("%PDF-1.4\n");
    ticket.close();

    // The format row's button, as the command does, asks for files with the cursor after Before.
    body->setProperty("cursorPosition", 7);
    QVariant done;
    QMetaObject::invokeMethod(m_editor.get(), "format", Q_RETURN_ARG(QVariant, done),
                              Q_ARG(QVariant, u"attach"_s), Q_ARG(QVariant, QString()));
    QVERIFY(done.toBool());
    auto *picker = m_editor->findChild<QObject *>(u"attachPicker"_s);
    QVERIFY(picker);
    picker->setProperty("selectedFile", QUrl::fromLocalFile(ticket.fileName()));
    QMetaObject::invokeMethod(picker, "accepted");

    // Copied in beside the note and linked where the cursor was.
    QTRY_VERIFY(QFile::exists(m_root + u"/Trip.assets/ticket.pdf"_s));
    QVERIFY(QFile::exists(ticket.fileName()));
    QTRY_VERIFY2(body->property("text").toString().startsWith(u"Before.\n"_s) &&
                     body->property("text").toString().contains(u"Trip.assets/ticket.pdf)"_s) &&
                     body->property("text").toString().endsWith(u"After.\n"_s),
                 qPrintable(body->property("text").toString()));

    // Files picked for a note left meanwhile go to its end; when that note is gone, it says so.
    QVERIFY(notefile::write(m_root + u"/Other.md"_s, u"Else.\n"_s, &error));
    QTRY_VERIFY(m_vault->index()->note(u"Other.md"_s));
    QMetaObject::invokeMethod(m_editor.get(), "format", Q_RETURN_ARG(QVariant, done),
                              Q_ARG(QVariant, u"attach"_s), Q_ARG(QVariant, QString()));
    m_vault->setCurrent(u"Other.md"_s);
    QTRY_COMPARE(body->property("text").toString(), u"Else.\n"_s);
    QVERIFY(QFile::remove(m_root + u"/Trip.md"_s));
    picker->setProperty("selectedFile", QUrl::fromLocalFile(ticket.fileName()));
    QMetaObject::invokeMethod(picker, "accepted");
    auto *problem = m_editor->findChild<QObject *>(u"attachProblem"_s);
    QVERIFY(problem);
    QTRY_COMPARE(problem->property("text").toString(), u"A file could not be added to Trip."_s);
    problem->setProperty("text", QString());
}

namespace {

/// A tenth of a second of silence, as a WAV file a player can open.
QByteArray silentWav()
{
    const quint32 rate = 8000;
    const QByteArray samples(int(rate / 10) * 2, '\0');
    QByteArray wav;
    QDataStream out(&wav, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + samples.size());
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << rate << quint32(rate * 2) << quint16(2)
        << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(samples.size());
    out.writeRawData(samples.constData(), int(samples.size()));
    return wav;
}

} // namespace

void TestNoteEditor::showsAttachmentsAsSettingsSay()
{
    QVERIFY(QDir().mkpath(m_root + u"/Docs.assets"_s));
    for (const auto &[name, bytes] : {std::pair{u"ticket.pdf"_s, QByteArray("%PDF-1.4\n")},
                                      std::pair{u"report.txt"_s, QByteArray("A report.\n")},
                                      std::pair{u"memo.wav"_s, silentWav()}}) {
        QFile file(m_root + u"/Docs.assets/"_s + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(bytes);
    }
    // A file outside the vault, linked as a path up out of it and as a file: URL.
    const QString outside = QFileInfo(m_root).dir().filePath(u"outside.txt"_s);
    QFile away(outside);
    QVERIFY(away.open(QIODevice::WriteOnly));
    away.write("Not in the vault.\n");
    away.close();
    QString error;
    QVERIFY(notefile::write(m_root + u"/Docs.md"_s,
                            u"The ticket:\n\n![](Docs.assets/ticket.pdf)\n\nThe report:\n\n"
                            u"[report.txt](Docs.assets/report.txt)\n\nInline, the "
                            u"[report](Docs.assets/report.txt) stays a link.\n\n"
                            u"[outside.txt](../outside.txt)\n\n[away]("_s +
                                QUrl::fromLocalFile(outside).toString() +
                                u")\n\n![](Docs.assets/memo.wav)\n"_s,
                            &error));
    QTRY_VERIFY(m_vault->index()->note(u"Docs.md"_s));
    m_vault->setCurrent(u"Docs.md"_s);
    QTRY_VERIFY(find(u"body"_s)->property("text").toString().contains(u"Inline"_s));
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QVERIFY(styler && reading);
    const auto cards = [](QObject *from, const char *list) {
        QStringList names;
        for (const QVariant &each : from->property(list).toList()) {
            if (each.toMap().value(u"card"_s).toBool())
                names.append(each.toMap().value(u"name"_s).toString());
        }
        return names;
    };

    // A PDF and other files show as cards, an embed or a link alone on its line; one in a sentence
    // stays a link.
    QTRY_COMPARE(cards(styler, "images"), (QStringList{u"ticket.pdf"_s, u"report.txt"_s}));
    const QVariantMap card = styler->property("images").toList().first().toMap();
    QVERIFY(card.value(u"type"_s).toString().contains(u"PDF"_s));
    QVERIFY(!card.value(u"size"_s).toString().isEmpty());
    // As links when asked for, the Markdown as it was.
    m_settings->setAttachmentShow(u"pdf"_s, u"link"_s);
    QTRY_COMPARE(cards(styler, "images"), QStringList{u"report.txt"_s});
    m_settings->setAttachmentShow(u"other"_s, u"link"_s);
    QTRY_VERIFY(cards(styler, "images").isEmpty());
    QVERIFY(
        find(u"body"_s)->property("text").toString().contains(u"![](Docs.assets/ticket.pdf)"_s));

    // Read mode draws the same.
    m_settings->setAttachmentShow(u"pdf"_s, u"card"_s);
    m_settings->setAttachmentShow(u"other"_s, u"card"_s);
    m_settings->setReadMode(true);
    const auto off = qScopeGuard([this] { m_settings->setReadMode(false); });
    QTRY_COMPARE(cards(reading, "sounds"), (QStringList{u"ticket.pdf"_s, u"report.txt"_s}));
    m_settings->setAttachmentShow(u"other"_s, u"link"_s);
    QTRY_COMPARE(cards(reading, "sounds"), QStringList{u"ticket.pdf"_s});
    m_settings->setAttachmentShow(u"other"_s, u"card"_s);
    // Only the vault's own files open from a card.
    QVERIFY(!m_vault->openWithDesktop(outside));

    // A sound plays where it is, unless a card or a link is asked for.
    const auto players = [&reading] {
        int count = 0;
        for (const QVariant &each : reading->property("sounds").toList())
            count += each.toMap().contains(u"source"_s);
        return count;
    };
    QTRY_COMPARE(players(), 1);
    m_settings->setAttachmentShow(u"audio"_s, u"card"_s);
    QTRY_COMPARE(cards(reading, "sounds"),
                 (QStringList{u"ticket.pdf"_s, u"report.txt"_s, u"memo.wav"_s}));
    QCOMPARE(players(), 0);
    m_settings->setAttachmentShow(u"audio"_s, u"link"_s);
    QTRY_COMPARE(cards(reading, "sounds"), (QStringList{u"ticket.pdf"_s, u"report.txt"_s}));
    QCOMPARE(players(), 0);
    m_settings->setAttachmentShow(u"audio"_s, u"preview"_s);
    QTRY_COMPARE(players(), 1);
}

void TestNoteEditor::offersATypeOnANoteWithoutFrontMatter()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Loose.md"_s, u"Just words.\n"_s, &error));
    QTRY_VERIFY(m_vault->index()->note(u"Loose.md"_s));
    m_vault->setCurrent(u"Loose.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *panel = find(u"propertiesPanel"_s);
    QTRY_COMPARE(body->property("text").toString(), u"Just words.\n"_s);
    // The card is there with no front matter, its type to be set.
    QTRY_VERIFY(panel->isVisible());
    QTRY_COMPARE(find(u"propertyType"_s, panel)->property("text").toString(), u"No type"_s);
    // Read shows nothing for a note with no properties.
    m_settings->setReadMode(true);
    QTRY_VERIFY(!panel->isVisible());
    m_settings->setReadMode(false);
    QTRY_VERIFY(panel->isVisible());
    // Picking one writes the front matter.
    QMetaObject::invokeMethod(panel, "typePicked", Q_ARG(QString, u"Character"_s));
    QTRY_VERIFY2(body->property("text").toString().startsWith(u"---\ntype: Character\n"_s),
                 qPrintable(body->property("text").toString()));
    QVERIFY(body->property("text").toString().contains(u"Just words.\n"_s));
}

void TestNoteEditor::showsPropertiesInPlaceOfFrontMatter()
{
    QFile file(m_root + u"/Mara Vey.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("---\ntype: Character\nstatus: alive\nmood: dark\n---\nThe lead.\n");
    file.close();
    QTRY_VERIFY(m_vault->index()->note(u"Mara Vey.md"_s));
    // With line numbers on before the note opens, as they stay on from note to note.
    m_settings->setLineNumbers(true);
    m_vault->setCurrent(u"Mara Vey.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *panel = find(u"propertiesPanel"_s);
    QVERIFY(panel);
    QTRY_VERIFY(panel->isVisible());
    const QString frontMatter = u"---\ntype: Character\nstatus: alive\nmood: dark\n---\n"_s;

    // Its rows: the type, the type's properties, then the note's own key.
    const auto rows = [&] {
        QStringList keys;
        for (const QVariant &row : panel->property("rows").toList())
            keys.append(row.toMap().value(u"key"_s).toString());
        return keys;
    };
    QCOMPARE(rows().first(), u"type"_s);
    // Those it leaves empty show too, until hidden.
    QCOMPARE(panel->property("emptyCount").toInt(), rows().size() - 3);
    QVERIFY(panel->property("showEmpty").toBool());
    QQuickItem *emptyLine = find(u"showEmptyProperties"_s, panel);
    QVERIFY(emptyLine && emptyLine->isVisible());
    const auto emptyText = [emptyLine] {
        return emptyLine->property("contentItem")
            .value<QQuickItem *>()
            ->property("text")
            .toString();
    };
    QCOMPARE(emptyText(), u"Hide empty"_s);
    QMetaObject::invokeMethod(emptyLine, "clicked");
    QVERIFY(!panel->property("showEmpty").toBool());
    QVERIFY(emptyText().contains(u"portrait"_s));
    QMetaObject::invokeMethod(emptyLine, "clicked");
    QVERIFY(panel->property("showEmpty").toBool());
    QCOMPARE(rows().last(), u"mood"_s);
    QVERIFY(rows().contains(u"portrait"_s));
    // The type heads the card, its name in line with the keys below it.
    QQuickItem *type = find(u"propertyType"_s, panel);
    QVERIFY(type);
    QCOMPARE(type->property("text").toString(), u"Character"_s);
    QVERIFY(type->property("quiet").toBool());
    const std::function<QQuickItem *(QQuickItem *)> keyIn = [&](QQuickItem *in) -> QQuickItem * {
        for (QQuickItem *each : in->childItems()) {
            if (each->isVisible() && each->property("text").toString() == u"status"_s)
                return each;
            if (QQuickItem *found = keyIn(each))
                return found;
        }
        return nullptr;
    };
    QQuickItem *key = keyIn(panel);
    QVERIFY(key);
    const qreal typeText = type->mapToItem(panel, {type->property("leftPadding").toReal(), 0}).x();
    QCOMPARE(typeText, key->mapToItem(panel, {0, 0}).x());
    // A type the vault does not have still shows, as written.
    m_vault->setNoteProperty(u"type"_s, u"Spaceship"_s);
    QTRY_COMPARE(find(u"propertyType"_s, panel)->property("text").toString(),
                 u"Spaceship (not a type)"_s);
    m_vault->setNoteProperty(u"type"_s, u"Character"_s);
    QTRY_COMPARE(find(u"propertyType"_s, panel)->property("text").toString(), u"Character"_s);
    // A value the type does not take says why on its row.
    const auto problemOf = [&](const QString &key) {
        for (const QVariant &row : panel->property("rows").toList()) {
            if (row.toMap().value(u"key"_s) == key)
                return row.toMap().value(u"problem"_s).toString();
        }
        return QString();
    };
    QVERIFY(problemOf(u"status"_s).isEmpty());
    m_vault->setNoteProperty(u"status"_s, u"asleep"_s);
    QTRY_VERIFY(problemOf(u"status"_s).contains(u"asleep"_s));
    m_vault->setNoteProperty(u"status"_s, u"alive"_s);
    QTRY_VERIFY(problemOf(u"status"_s).isEmpty());

    // The front matter's lines are hidden, and Backspace at the body's start leaves them be.
    auto *document = body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(!document->firstBlock().isVisible());
    QVERIFY(document->findBlock(int(frontMatter.size())).isVisible());
    // With line numbers, the hidden lines have none, so the body's first is its own number.
    const auto shownNumbers = [&] {
        QList<int> numbers;
        for (QQuickItem *child : find(u"gutter"_s)->childItems()) {
            if (child->isVisible() && child->property("modelData").isValid())
                numbers.append(child->property("modelData").toMap().value(u"number"_s).toInt());
        }
        return numbers;
    };
    QTRY_VERIFY(!shownNumbers().isEmpty());
    QCOMPARE(shownNumbers().first(), int(frontMatter.count(u'\n')) + 1);
    m_settings->setLineNumbers(false);
    // Taking no room, so the body starts where the front matter would.
    const auto bodyTop = [&] {
        QRectF at;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, at),
                                  Q_ARG(int, int(frontMatter.size())));
        return at.top();
    };
    QTRY_VERIFY2(bodyTop() < 20, qPrintable(QString::number(bodyTop())));
    QVERIFY(!find(u"frontMatterFence"_s)->isVisible());
    m_window->resize(700, 700);
    QTest::qWait(400);
    QVERIFY2(bodyTop() < 20, qPrintable(u"after resize "_s + QString::number(bodyTop())));
    QVERIFY(!document->firstBlock().isVisible());
    m_window->resize(900, 700);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(frontMatter.size()));
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QCOMPARE(body->property("text").toString(), frontMatter + u"The lead.\n"_s);
    // The cursor and the selection stay in the body, so nothing typed reaches them unseen.
    QTest::keyClick(m_window.get(), Qt::Key_Up);
    QCOMPARE(body->property("cursorPosition").toInt(), int(frontMatter.size()));
    body->setProperty("cursorPosition", 3);
    QCOMPARE(body->property("cursorPosition").toInt(), int(frontMatter.size()));
    QMetaObject::invokeMethod(body, "selectAll");
    QCOMPARE(body->property("selectionStart").toInt(), int(frontMatter.size()));
    QTest::keyClick(m_window.get(), Qt::Key_Delete);
    QCOMPARE(body->property("text").toString(), frontMatter);
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(body->property("text").toString(), frontMatter + u"The lead.\n"_s);
    // A note that is only front matter, with no line after it, gets one to type on, even when
    // the cursor is already at its end as the note is gone into.
    find(u"title"_s)->forceActiveFocus();
    body->setProperty("text", u"---\ntype: Character\n---"_s);
    body->setProperty("cursorPosition", int(body->property("text").toString().size()));
    QCOMPARE(body->property("text").toString(), u"---\ntype: Character\n---"_s);
    body->forceActiveFocus();
    QTRY_COMPARE(body->property("text").toString(), u"---\ntype: Character\n---\n"_s);
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QCOMPARE(body->property("text").toString(), u"---\ntype: Character\n---\nx"_s);
    QTRY_VERIFY(!document->firstBlock().isVisible());
    QVERIFY(document->lastBlock().isVisible());
    body->setProperty("text", frontMatter + u"The lead.\n"_s);
    // A key the note has already is not added over, and a nested one cannot be cleared here.
    body->setProperty("text",
                      u"---\ntype: Location\npopulation: 1.5\nplace:\n  x: 1\n---\nBody\n"_s);
    QTRY_VERIFY(panel->property("rows").toList().size() >= 3);
    const auto named = [&](const QString &name, const QString &key) {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *at) {
            for (QQuickItem *child : at->childItems()) {
                if (child->objectName() == name &&
                    (key.isEmpty() || child->property("Accessible.name").isValid()))
                    found.append(child);
                look(child);
            }
        };
        look(panel);
        return found;
    };
    panel->setProperty("adding", true);
    QQuickItem *newKey = named(u"newPropertyKey"_s, {}).value(0);
    QQuickItem *newValue = named(u"newPropertyValue"_s, {}).value(0);
    newKey->setProperty("text", u"place"_s);
    newValue->setProperty("text", u"here"_s);
    QVERIFY(!named(u"addProperty"_s, {}).value(0)->isEnabled());
    QVERIFY(named(u"propertyTaken"_s, {}).value(0)->isVisible());
    newKey->setProperty("text", u"mood"_s);
    QVERIFY(named(u"addProperty"_s, {}).value(0)->isEnabled());
    panel->setProperty("adding", false);
    for (QQuickItem *row : named(u"propertyRow"_s, {})) {
        if (row->property("key") == u"place"_s) {
            QQuickItem *clear = nullptr;
            for (QQuickItem *child : row->childItems()) {
                if (child->objectName() == u"removeProperty"_s)
                    clear = child;
            }
            QVERIFY(clear && !clear->isEnabled());
        }
    }
    // A number field reads numbers as the file writes them, whatever the desktop's language.
    for (QQuickItem *field : named(u"propertyText"_s, {})) {
        if (field->property("text") == u"1.5"_s) {
            auto *validator = field->property("validator").value<QObject *>();
            QVERIFY(validator);
            QCOMPARE(validator->property("locale").toString(), u"C"_s);
        }
    }
    body->setProperty("text", frontMatter + u"The lead.\n"_s);

    // Edit as text shows them in Source.
    QMetaObject::invokeMethod(find(u"editAsText"_s), "clicked");
    QVERIFY(m_settings->sourceMode());
    QTRY_VERIFY(document->firstBlock().isVisible());
    m_settings->setSourceMode(false);
    QTRY_VERIFY(!document->firstBlock().isVisible());

    // A field writes its key back into the note.
    QQuickItem *mood = nullptr;
    const std::function<void(QQuickItem *)> look = [&](QQuickItem *at) {
        for (QQuickItem *child : at->childItems()) {
            if (child->objectName() == u"propertyText"_s && child->property("text") == u"dark"_s)
                mood = child;
            look(child);
        }
    };
    look(panel);
    QVERIFY(mood);
    mood->setProperty("text", u"bright"_s);
    QMetaObject::invokeMethod(mood, "editingFinished");
    QTRY_VERIFY(m_vault->currentText().contains(u"mood: bright\n"_s));
    QTRY_VERIFY(body->property("text").toString().contains(u"mood: bright\n"_s));
    QTRY_VERIFY(!document->firstBlock().isVisible());

    // Source shows the front matter as text, and Read shows the values without fields.
    m_settings->setSourceMode(true);
    QTRY_VERIFY(!panel->isVisible());
    QTRY_VERIFY(document->firstBlock().isVisible());
    m_settings->setSourceMode(false);
    m_settings->setReadMode(true);
    QTRY_VERIFY(panel->isVisible());
    QVERIFY(panel->property("readOnly").toBool());
    m_settings->setReadMode(false);
    // With none, the dropdown stays at the head to set one from.
    m_vault->setNoteProperty(u"type"_s, QVariant());
    QTRY_VERIFY(!find(u"body"_s)->property("text").toString().contains(u"type:"_s));
    QTRY_COMPARE(find(u"propertyType"_s, panel)->property("text").toString(), u"No type"_s);
    QMetaObject::invokeMethod(panel, "typePicked", Q_ARG(QString, u"Character"_s));
    QTRY_VERIFY(find(u"body"_s)->property("text").toString().contains(u"type: Character"_s));
    QTRY_COMPARE(find(u"propertyType"_s, panel)->property("text").toString(), u"Character"_s);
}

void TestNoteEditor::viLeavesHiddenFrontMatterAlone()
{
    m_settings->setViMode(true);
    QFile file(m_root + u"/Hidden.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("---\ntype: Character\nstatus: alive\n---\nThe lead.");
    file.close();
    QTRY_VERIFY(m_vault->index()->note(u"Hidden.md"_s));
    m_vault->setCurrent(u"Hidden.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    QVERIFY(vi);
    QTRY_VERIFY(find(u"propertiesPanel"_s)->isVisible());
    const QString frontMatter = u"---\ntype: Character\nstatus: alive\n---\n"_s;
    const auto text = [body] { return body->property("text").toString(); };
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(frontMatter.size()) + 4);

    // A find back to a character only the hidden front matter has finds nothing to delete.
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };
    type(u"dF:"_s);
    QCOMPARE(text(), frontMatter + u"The lead."_s);
    // While a find back to a character in the body still deletes up to it.
    type(u"dFT"_s);
    QCOMPARE(text(), frontMatter + u"lead."_s);

    // Substituting everywhere changes only what shows.
    QString said;
    QMetaObject::invokeMethod(vi, "runCommand", Q_RETURN_ARG(QString, said),
                              Q_ARG(QString, u"%s/a/A/g"_s));
    QCOMPARE(text(), frontMatter + u"leAd."_s);

    // A paragraph text object stops where the body starts, and quotes reaching above it do not
    // count.
    type(u"di\""_s);
    QCOMPARE(text(), frontMatter + u"leAd."_s);
    body->setProperty("text", frontMatter + u"first line\nsecond\n\nnext"_s);
    body->setProperty("cursorPosition", int(frontMatter.size()) + 2);
    type(u"dip"_s);
    QCOMPARE(text(), frontMatter + u"\nnext"_s);

    // Deleting the last line keeps the line break that ends the front matter.
    QTest::keyClick(m_window.get(), Qt::Key_D);
    QTest::keyClick(m_window.get(), Qt::Key_D);
    QTRY_VERIFY(text().startsWith(frontMatter));
    m_settings->setViMode(false);
}

void TestNoteEditor::numbersANotesLinesWhenAsked()
{
    // The gutter's width follows the lines' numbers, not their wrapping, which it can change.
    QTest::failOnWarning(QRegularExpression(u"Binding loop"_s));
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *gutter = find(u"gutter"_s);
    QVERIFY(!gutter->isVisible());
    QCOMPARE(body->property("leftPadding").toReal(), 0.0);

    // Settings, or the palette's command, turns them on, one number for each line however it
    // wraps; the bar has no toggle for them.
    QVERIFY(!find(u"linesToggle"_s));
    m_settings->setLineNumbers(true);
    QTRY_VERIFY(gutter->isVisible());
    // In the margin, leaving the text where it was, and never cut off on the left.
    QCOMPARE(body->property("leftPadding").toReal(), 0.0);
    QVERIFY(gutter->x() + gutter->width() < 0);
    QVERIFY(gutter->mapToScene(QPointF()).x() >= 0);
    // A wider margin for many lines keeps the text inside the page on the right too.
    const QString welcome = body->property("text").toString();
    body->setProperty("text", QString(u"line\n"_s).repeated(12000));
    QTRY_VERIFY(gutter->width() > 30);
    QQuickItem *scroll = find(u"scroll"_s);
    QTRY_VERIFY(body->mapToItem(scroll, QPointF(body->width(), 0)).x() <= scroll->width());
    body->setProperty("text", welcome);
    auto *document = body->property("textDocument").value<QQuickTextDocument *>();
    const QVariantList lines = DataStyler::lineTops(document, 0, 100000);
    QCOMPARE(lines.size(), document->textDocument()->blockCount());
    QTRY_VERIFY(!gutter->childItems().isEmpty());
    // The cursor's line stands out from the rest, in a smaller monospace font than the note's.
    body->setProperty("cursorPosition", 0);
    QTRY_COMPARE(gutter->property("cursorLine").toInt(), 1);
    const auto number = [gutter](const QString &text) -> QQuickItem * {
        for (QQuickItem *each : gutter->childItems()) {
            if (each->property("text").toString() == text)
                return each;
        }
        return nullptr;
    };
    QTRY_VERIFY(number(u"1"_s) && number(u"2"_s));
    QVERIFY(number(u"1"_s)->property("color") != number(u"2"_s)->property("color"));
    const QFont small = number(u"2"_s)->property("font").value<QFont>();
    QVERIFY(small.pixelSize() < body->property("font").value<QFont>().pixelSize());
    QVERIFY(small.family() != body->property("font").value<QFont>().family());

    // Beside drawn diagrams, the lines folded away under them have no numbers to pile up.
    m_vault->setCurrent(u"Ashfall/Route.md"_s);
    QTRY_VERIFY(!gutter->childItems().isEmpty());
    QList<QQuickItem *> shown;
    for (QQuickItem *number : gutter->childItems()) {
        if (number->isVisible() && !number->property("text").toString().isEmpty())
            shown.append(number);
    }
    std::ranges::sort(shown, {}, &QQuickItem::y);
    for (qsizetype i = 1; i < shown.size(); ++i)
        QVERIFY(shown.at(i)->y() >= shown.at(i - 1)->y() + shown.at(i - 1)->height() - 1);

    // Read shows the note without them.
    m_settings->setReadMode(true);
    QTRY_VERIFY(!gutter->isVisible() || !body->isVisible());
    m_settings->setReadMode(false);
    m_settings->setLineNumbers(false);
    QTRY_VERIFY(!gutter->isVisible());
}

int TestNoteEditor::inkBelowTitle()
{
    const QImage image = m_window->grabWindow();
    const QColor background = greylock::ui::Theme::instance()->bg();
    int ink = 0;
    for (int y = 140; y < image.height(); y += 2) {
        for (int x = 0; x < image.width(); x += 2) {
            const QColor pixel = image.pixelColor(x, y);
            if (std::abs(pixel.red() - background.red()) +
                    std::abs(pixel.green() - background.green()) +
                    std::abs(pixel.blue() - background.blue()) >
                90)
                ++ink;
        }
    }
    return ink;
}

QQuickItem *TestNoteEditor::find(const QString &name, QQuickItem *from) const
{
    if (!from)
        from = qobject_cast<QQuickItem *>(m_editor.get());
    for (QQuickItem *child : from->childItems()) {
        if (child->property("objectName").toString() == name)
            return child;
        if (QQuickItem *found = find(name, child))
            return found;
    }
    return nullptr;
}

void TestNoteEditor::drawsTheNoteAndKeepsDrawingItAcrossSwitches()
{
    // The styler has the TextEdit start its drawing over after a switch, through this slot.
    QQuickItem *body = find(u"body"_s);
    QVERIFY(body);
    QVERIFY(body->metaObject()->indexOfMethod("q_invalidate()") >= 0);
    QTRY_VERIFY_WITH_TIMEOUT(inkBelowTitle() > 500, 3000);
    m_vault->setCurrent(u"Ashfall/Pitch.md"_s);
    QTRY_VERIFY_WITH_TIMEOUT(inkBelowTitle() > 200, 3000);
    m_vault->setCurrent(u"Recipes/Pancakes.md"_s);
    QTRY_VERIFY_WITH_TIMEOUT(inkBelowTitle() > 100, 3000);
}

void TestNoteEditor::opensALongNoteAtTheTop()
{
    // Mara Vey, with her backlinks and mentions, runs past this window, and the editor is
    // laid out with no height before the window gives it one.
    QQuickItem *scroll = find(u"scroll"_s);
    QVERIFY(scroll);
    QTest::qWait(200);
    QVERIFY(scroll->property("contentHeight").toReal() > scroll->height());
    QCOMPARE(scroll->property("contentY").toReal(), 0.0);

    // Another long note, opened from part way down this one, starts at its top.
    QFile file(m_root + u"/Long.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray("A line.\n\n").repeated(80));
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Long.md"_s), 3000);
    scroll->setProperty("contentY", 150.0);
    m_vault->setCurrent(u"Long.md"_s);
    QTest::qWait(200);
    QCOMPARE(scroll->property("contentY").toReal(), 0.0);

    // The same note changed on disk keeps its place.
    scroll->setProperty("contentY", 300.0);
    QVERIFY(file.open(QIODevice::Append));
    file.write("One more.\n");
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->currentText().endsWith(u"One more.\n"_s), 3000);
    QTest::qWait(200);
    QCOMPARE(scroll->property("contentY").toReal(), 300.0);
}

void TestNoteEditor::typingIsDrawnAndSaved()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QVERIFY(body);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    for (const QChar c : u"\n# A heading typed here\nAnd **bold** words."_s) {
        if (c == u'\n')
            QTest::keyClick(m_window.get(), Qt::Key_Return);
        else
            QTest::keyClick(m_window.get(), c.toLatin1());
    }
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->currentText().contains(u"**bold** words."_s), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(inkBelowTitle() > 400, 3000);

    QString error;
    QVERIFY(notefile::read(m_root + u"/Welcome.md"_s, &error)->endsWith(u"And **bold** words."_s));
}

void TestNoteEditor::findsAndReplacesInTheNote()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Ferry.md"_s,
                            u"The ferry at dawn.\nA ferryman and his ferry.\n"_s, &error));
    m_vault->setCurrent(u"Ferry.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"ferryman"_s));
    QMetaObject::invokeMethod(m_editor.get(), "find", Q_ARG(QVariant, true));
    QQuickItem *bar = find(u"findBar"_s);
    QTRY_VERIFY(bar->isVisible());
    QQuickItem *field = find(u"findField"_s);
    QTRY_VERIFY(field->hasActiveFocus());
    for (const char c : "ferry")
        if (c != 0)
            QTest::keyClick(m_window.get(), c);
    QTRY_COMPARE(bar->property("starts").toList().size(), 3);
    QCOMPARE(find(u"findCount"_s)->property("text").toString(), u"1 of 3"_s);
    QCOMPARE(body->property("selectionStart").toInt(), 4);
    // The whole match, though the bar searched as the last letter was typed.
    QCOMPARE(body->property("selectedText").toString(), u"ferry"_s);

    // Return and Shift+Return go round the matches.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(bar->property("current").toInt(), 1);
    QTest::keyClick(m_window.get(), Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClick(m_window.get(), Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(bar->property("current").toInt(), 2);

    // Whole words leave out the ferryman.
    QMetaObject::invokeMethod(find(u"findWholeWords"_s), "clicked");
    QTRY_COMPARE(bar->property("starts").toList().size(), 2);

    // Replace all is one step to undo.
    find(u"replaceField"_s)->setProperty("text", u"raft"_s);
    QMetaObject::invokeMethod(find(u"replaceAll"_s), "clicked");
    QTRY_COMPARE(body->property("text").toString(),
                 u"The raft at dawn.\nA ferryman and his raft.\n"_s);
    QCOMPARE(bar->property("starts").toList().size(), 0);
    QMetaObject::invokeMethod(body, "undo");
    QTRY_COMPARE(body->property("text").toString(),
                 u"The ferry at dawn.\nA ferryman and his ferry.\n"_s);

    // Escape closes the bar and goes back to the note.
    field->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!bar->isVisible());
    QVERIFY(body->hasActiveFocus());
}

void TestNoteEditor::typingAfterAMoveIsSaved()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->moveNoteTo(u"Welcome.md"_s, u"Inbox"_s));
    QCOMPARE(m_vault->current(), u"Inbox/Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    QTest::keyClick(m_window.get(), 'Z');
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->currentText().endsWith(u'Z'), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QString error;
    QVERIFY(notefile::read(m_root + u"/Inbox/Welcome.md"_s, &error)->endsWith(u'Z'));
}

void TestNoteEditor::typingKeepsWindowsLineEndings()
{
    QFile file(m_root + u"/Windows.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("one\r\ntwo\r\n");
    file.close();
    // Written before the window opened, so the watcher may not have told the index yet.
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Windows.md"_s), 3000);
    m_vault->setCurrent(u"Windows.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 3);
    QTest::keyClick(m_window.get(), '!');
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("one!\r\ntwo\r\n"));
}

void TestNoteEditor::aTickFromTheTaskViewKeepsTheEditorsUndo()
{
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("text").toString().size());
    for (const char c : QByteArrayView("- [ ] eggs"))
        QTest::keyClick(m_window.get(), c);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    const QString typed = body->property("text").toString();

    // Ticked from the task view, the editor makes the same change as an edit of its own.
    // Lines count from 1.
    const int line = int(typed.left(typed.indexOf(u"- [ ] oat milk"_s)).count(u'\n')) + 1;
    QVERIFY(m_vault->setTaskDone(u"Inbox/Groceries.md"_s, line, true));
    QVERIFY(body->property("text").toString().contains(u"- [x] oat milk"_s));
    QVERIFY(body->property("text").toString().contains(u"- [ ] eggs"_s));

    // Its undo takes back the tick, then what was typed before it.
    QMetaObject::invokeMethod(body, "undo");
    QCOMPARE(body->property("text").toString(), typed);
    QMetaObject::invokeMethod(body, "undo");
    QVERIFY(!body->property("text").toString().contains(u"eggs"_s));
}

void TestNoteEditor::undoesATickOnTheShownNote()
{
    // Windows line endings, which the editor shows as plain lines, and a byte order mark.
    QFile file(m_root + u"/Windows.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray untouched = "\xef\xbb\xbfone\r\n- [ ] two\r\nthree\r\n";
    file.write(untouched);
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Windows.md"_s), 3000);
    m_vault->setCurrent(u"Windows.md"_s);
    QQuickItem *body = find(u"body"_s);
    const auto text = [body] { return body->property("text").toString(); };
    const auto saved = [&file] {
        file.open(QIODevice::ReadOnly);
        const QByteArray bytes = file.readAll();
        file.close();
        return bytes;
    };
    QCOMPARE(text(), u"\ufeffone\n- [ ] two\nthree\n"_s);
    QVERIFY(!body->property("canUndo").toBool());
    const QString ticked =
        u"\ufeffone\n- [x] two @done %1\nthree\n"_s.arg(QDate::currentDate().toString(Qt::ISODate));

    // Each step is an edit in the editor, not a reload, so the editor's own undo keeps it.
    QVERIFY(m_vault->setTaskDone(u"Windows.md"_s, 2, true));
    QCOMPARE(text(), ticked);
    QVERIFY(body->property("canUndo").toBool());
    QVERIFY(m_vault->undo());
    QCOMPARE(text(), u"\ufeffone\n- [ ] two\nthree\n"_s);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QCOMPARE(saved(), untouched);
    QVERIFY(m_vault->redo());
    QCOMPARE(text(), ticked);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QCOMPARE(saved(), QString(ticked).replace(u"\n"_s, u"\r\n"_s).toUtf8());
}

void TestNoteEditor::goesBackToWhereTheCursorWas()
{
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    // In the body, as the front matter above it is hidden.
    const int at = int(body->property("text").toString().indexOf(u"Mara runs"_s)) + 4;
    QVERIFY(at > 4);
    body->setProperty("cursorPosition", at);
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(body->property("cursorPosition").toInt(), 0);
    body->setProperty("cursorPosition", 12);

    QVERIFY(m_vault->goBack());
    QCOMPARE(body->property("cursorPosition").toInt(), at);
    QVERIFY(m_vault->goForward());
    QCOMPARE(body->property("cursorPosition").toInt(), 12);
    // Left untouched since going back to it, it is still where it was.
    QVERIFY(m_vault->goBack());
    QCOMPARE(body->property("cursorPosition").toInt(), at);
}

void TestNoteEditor::showsAndResolvesAConflictCopy()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Welcome.md"_s, u"# Hello\n\nkept line\nmine\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/Welcome (conflict desk 2026-11-03 0930).md"_s,
                            u"# Hello\n\nkept line\ntheirs\nand more\n"_s, &error));
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *banner = find(u"conflictBanner"_s);
    QTRY_VERIFY(banner->isVisible());

    QQuickItem *compare = find(u"compareConflict"_s);
    QMetaObject::invokeMethod(compare, "clicked");
    auto *lines = m_editor->findChild<QQuickItem *>(u"conflictLines"_s);
    QVERIFY(lines);
    QTRY_VERIFY(lines->isVisible());
    QTRY_COMPARE(lines->property("count").toInt(), 5);
    auto *keep = m_editor->findChild<QQuickItem *>(u"keepThisVersion"_s);
    QMetaObject::invokeMethod(keep, "clicked");
    QTRY_VERIFY(!lines->isVisible());
    QTRY_VERIFY(!banner->isVisible());
    QVERIFY(!QFileInfo::exists(m_root + u"/Welcome (conflict desk 2026-11-03 0930).md"_s));
}

void TestNoteEditor::theTitleFollowsAnEditedTitleKey()
{
    // Front matter is typed as text in Source; Styled shows it as properties.
    m_settings->setSourceMode(true);
    QQuickItem *title = find(u"title"_s);
    QQuickItem *body = find(u"body"_s);
    QCOMPARE(title->property("text").toString(), u"Mara Vey"_s);
    // Typed into the body's front matter, as a person would.
    body->forceActiveFocus();
    const QString text = body->property("text").toString();
    body->setProperty("cursorPosition", text.indexOf(u"type: character"_s));
    for (const QChar c : u"title: The Ferrywoman"_s)
        QTest::keyClick(m_window.get(), c.toLatin1());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QTRY_COMPARE(title->property("text").toString(), u"The Ferrywoman"_s);

    // Clicking into the title and away leaves the new title, not the old one, in the file.
    title->forceActiveFocus();
    body->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QCOMPARE(m_vault->currentTitle(), u"The Ferrywoman"_s);
    QVERIFY(m_vault->currentText().contains(u"title: The Ferrywoman"_s));

    // Changed on disk, as by a sync or another editor, it follows too, even while the title is
    // clicked into, and leaving it then keeps the new title.
    title->forceActiveFocus();
    QFile file(m_root + u"/Ashfall/Characters/Mara Vey.md"_s);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray saved = file.readAll();
    file.close();
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QByteArray(saved).replace("title: The Ferrywoman", "title: Mara of the Ferry"));
    file.close();
    QTRY_COMPARE_WITH_TIMEOUT(title->property("text").toString(), u"Mara of the Ferry"_s, 3000);
    body->forceActiveFocus();
    QCOMPARE(m_vault->currentTitle(), u"Mara of the Ferry"_s);
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Mara Vey.md"_s);
}

void TestNoteEditor::anOutsideEditKeepsTheCursorWhereItWas()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Draft.md"_s, u"one\ntwo\nthree\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Draft.md"_s), 3000);
    m_vault->setSaveDelay(60000);
    m_vault->setCurrent(u"Draft.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    // Typing at the end of "three", unsaved, while a line goes in at the top elsewhere.
    body->setProperty("cursorPosition", 13);
    QTest::keyClick(m_window.get(), '!');
    QVERIFY(notefile::write(m_root + u"/Draft.md"_s, u"zero\none\ntwo\nthree\n"_s, &error));
    QTRY_COMPARE_WITH_TIMEOUT(body->property("text").toString(), u"zero\none\ntwo\nthree!\n"_s,
                              3000);
    QCOMPARE(body->property("cursorPosition").toInt(), 19);

    // The same in a note with Windows line breaks, which the editor shows as plain ones.
    QVERIFY(notefile::write(m_root + u"/Windows.md"_s, u"one\r\ntwo\r\nthree\r\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Windows.md"_s), 3000);
    m_vault->setCurrent(u"Windows.md"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 13);
    QTest::keyClick(m_window.get(), '!');
    QVERIFY(
        notefile::write(m_root + u"/Windows.md"_s, u"zero\r\none\r\ntwo\r\nthree\r\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(body->property("text").toString().contains(u"zero"_s), 3000);
    QCOMPARE(body->property("cursorPosition").toInt(), 19);
}

void TestNoteEditor::showsImagesInPlaceOfTheirLinks()
{
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    QTRY_VERIFY_WITH_TIMEOUT(blueInk() > 1000, 3000);
}

void TestNoteEditor::sizesPicturesFromTheirAltText()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    QVERIFY(styler);
    const auto width = [styler] {
        const QVariantList images = styler->property("images").toList();
        return images.isEmpty() ? 0 : images.first().toMap().value(u"width"_s).toInt();
    };
    const QString link = u"Ashfall/Places/The%20Ferry.assets/ferry.png"_s;
    body->setProperty("text", u"A picture:\n\n![ferry|120](%1)\n\nend\n"_s.arg(link));
    body->setProperty("cursorPosition", 0);
    QTRY_COMPARE(width(), 120);
    QVERIFY(styler->property("images").toList().first().toMap().value(u"resizable"_s).toBool());

    // Its corner sets the width in the alt text, as one step to undo.
    const int at = int(body->property("text").toString().indexOf(u"!["_s));
    bool resized = false;
    QVERIFY(QMetaObject::invokeMethod(styler, "resizeImage", Q_RETURN_ARG(bool, resized),
                                      Q_ARG(int, at), Q_ARG(int, 200)));
    QVERIFY(resized);
    QVERIFY(body->property("text").toString().contains(u"![ferry|200]("_s));
    QTRY_COMPARE(width(), 200);
    QVERIFY(QMetaObject::invokeMethod(body, "undo"));
    QVERIFY(body->property("text").toString().contains(u"![ferry|120]("_s));

    // Read mode takes the size too.
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    const auto readWidth = [reader] {
        QTextDocument *doc =
            reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next())
            for (auto it = block.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().isImageFormat())
                    return qRound(it.fragment().charFormat().toImageFormat().width());
        return 0;
    };
    QTRY_COMPARE(readWidth(), 120);
    m_settings->setReadMode(false);
}

void TestNoteEditor::drawsCallouts()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    QVERIFY(styler);
    const QString text = u"Top\n\n> [!TIP] Packing\n> Bring rope.\n\n> [!caution]\n> Hot.\n\n"
                         u"> Plain.\n"_s;
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 0);
    const auto kinds = [styler] {
        QStringList kinds;
        for (const QVariant &each : styler->property("callouts").toList())
            kinds.append(each.toMap().value(u"kind"_s).toString());
        return kinds;
    };
    QTRY_COMPARE(kinds(), (QStringList{u"tip"_s, u"caution"_s}));
    QCOMPARE(styler->property("callouts").toList().first().toMap().value(u"position"_s).toInt(),
             int(text.indexOf(u"[!TIP]"_s)));

    // Each has its icon, which gives way to the marker on the cursor's line.
    const auto icons = [&] {
        int shown = 0;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == u"calloutIcon"_s && item->isVisible())
                ++shown;
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(body);
        return shown;
    };
    QTRY_COMPARE(icons(), 2);
    body->setProperty("cursorPosition", int(text.indexOf(u"Packing"_s)));
    QTRY_COMPARE(icons(), 1);

    // The format row's button makes one.
    body->setProperty("text", u"Pack the rope"_s);
    body->setProperty("cursorPosition", 3);
    QVariantMap selection;
    QVERIFY(QMetaObject::invokeMethod(styler, "format", Q_RETURN_ARG(QVariantMap, selection),
                                      Q_ARG(QString, u"callout"_s), Q_ARG(int, 3), Q_ARG(int, 3),
                                      Q_ARG(QString, QString())));
    QCOMPARE(body->property("text").toString(), u"> [!NOTE]\n> Pack the rope"_s);

    // Read mode draws the title in place of the marker, with the bar in the callout's color.
    body->setProperty("text", text);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTRY_COMPARE(reading->property("callouts").toList().size(), 2);
    QTextDocument *doc =
        reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QVERIFY(!doc->toPlainText().contains(u"[!"_s));
    const QStringList titles = [&] {
        QStringList found;
        for (const QVariant &each : reading->property("callouts").toList())
            found.append(doc->findBlock(each.toMap().value(u"position"_s).toInt()).text());
        return found;
    }();
    QCOMPARE(titles, (QStringList{u"Packing"_s, u"Caution"_s}));
    int colored = 0;
    for (const QVariant &run : reading->property("quoteRuns").toList())
        colored += run.toMap().contains(u"color"_s);
    QCOMPARE(colored, 2);
    m_settings->setReadMode(false);
}

void TestNoteEditor::foldsCallouts()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const QString text =
        u"Top\n\n> [!tip]- Later\n> Hidden at first.\n\n> [!note]+ Open\n> Shown.\n\nEnd\n"_s;
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.size()));
    const auto fold = [](QObject *from, const QString &key) {
        for (const QVariant &each : from->property("folds").toList())
            if (each.toMap().value(u"key"_s) == key)
                return each.toMap();
        return QVariantMap();
    };
    const auto hidden = [body](const QString &words) {
        QTextDocument *doc =
            body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        return !doc->find(words).block().isVisible();
    };
    // `-` folds it until opened, `+` lets it fold.
    QTRY_VERIFY(fold(styler, u"> Later"_s).value(u"folded"_s).toBool());
    QVERIFY(fold(styler, u"> Later"_s).value(u"closed"_s).toBool());
    QVERIFY(hidden(u"Hidden at first"_s));
    QVERIFY(!fold(styler, u"> Open"_s).value(u"folded"_s).toBool());
    QVERIFY(!hidden(u"Shown"_s));

    // Opened, it is remembered open; folded again, nothing is kept.
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"> Later"_s),
                                      Q_ARG(QVariant, false)));
    QTRY_VERIFY(!hidden(u"Hidden at first"_s));
    QCOMPARE(m_editor->property("folded").toStringList(), QStringList{u"> Later"_s});
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"> Open"_s),
                                      Q_ARG(QVariant, true)));
    QTRY_VERIFY(hidden(u"Shown"_s));

    // Vi's za finds a callout only on it or the lines under it.
    const auto foldHere = [&](const QString &words) {
        body->setProperty("cursorPosition", int(text.indexOf(words)));
        QVariant found;
        QMetaObject::invokeMethod(m_editor.get(), "foldAtCursor", Q_RETURN_ARG(QVariant, found));
        return found.toMap().value(u"key"_s).toString();
    };
    QCOMPARE(foldHere(u"Hidden at first"_s), u"> Later"_s);
    QCOMPARE(foldHere(u"End"_s), QString());

    // Read mode leaves out what is folded, and draws an arrow for each.
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"> Later"_s),
                                      Q_ARG(QVariant, true)));
    QCOMPARE(m_editor->property("folded").toStringList(), QStringList{u"> Open"_s});
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTextDocument *doc =
        reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(fold(reading, u"> Later"_s).value(u"folded"_s).toBool());
    QVERIFY(fold(reading, u"> Later"_s).value(u"position"_s).toInt() >= 0);
    QVERIFY(!doc->toPlainText().contains(u"Hidden at first"_s));
    QVERIFY(!doc->toPlainText().contains(u"Shown"_s));
    QCOMPARE(doc->findBlock(fold(reading, u"> Open"_s).value(u"position"_s).toInt()).text(),
             u"Open"_s);
    m_settings->setReadMode(false);
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "foldAll", Q_ARG(QVariant, false)));
    QTRY_VERIFY(!hidden(u"Shown"_s));
    QVERIFY(!hidden(u"Hidden at first"_s));

    // Unfolding all opens one inside a folded heading too.
    const QString nested = u"# Section\n\n> [!tip]- Inner\n> Deep inside.\n\nEnd\n"_s;
    body->setProperty("text", nested);
    body->setProperty("cursorPosition", int(nested.size()));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"Section"_s),
                                      Q_ARG(QVariant, true)));
    QTRY_VERIFY(hidden(u"Deep inside"_s));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "foldAll", Q_ARG(QVariant, false)));
    QTRY_VERIFY(!hidden(u"Deep inside"_s));
}

void TestNoteEditor::drawsFootnotes()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const QString text = u"A rope[^rope] and a lamp^[Oil.] and[^none].\n\n"
                         u"[^rope]: Hemp, mostly.\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.size()));
    const auto hit = [styler](int at) {
        QVariantMap found;
        QMetaObject::invokeMethod(styler, "hitAt", Q_RETURN_ARG(QVariantMap, found),
                                  Q_ARG(int, at));
        return found;
    };
    // A mark knows its text and where it is defined; one inline holds its own.
    const QVariantMap rope = hit(int(text.indexOf(u"rope]"_s)));
    QCOMPARE(rope.value(u"kind"_s).toString(), u"footnote"_s);
    QCOMPARE(rope.value(u"target"_s).toString(), u"Hemp, mostly."_s);
    QCOMPARE(rope.value(u"position"_s).toInt(), int(text.indexOf(u"Hemp"_s)));
    QCOMPARE(hit(int(text.indexOf(u"Oil"_s))).value(u"target"_s).toString(), u"Oil."_s);
    QCOMPARE(hit(int(text.indexOf(u"none"_s))).value(u"position"_s).toInt(), -1);
    // A definition carried onto the next line is read whole.
    body->setProperty("text", u"A mark[^m].\n\n[^m]:\n    Said below.\n"_s);
    QCOMPARE(hit(7).value(u"target"_s).toString(), u"Said below."_s);
    body->setProperty("text", text);

    // Clicking a mark goes to its definition.
    body->setProperty("cursorPosition", int(text.size()));
    QTest::qWait(50);
    QRectF mark;
    QVERIFY(QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, mark),
                                      Q_ARG(int, int(text.indexOf(u"rope]"_s)) + 1)));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      body->mapToScene(mark.center()).toPoint());
    QTRY_COMPARE(body->property("cursorPosition").toInt(), int(text.indexOf(u"Hemp"_s)));

    // `[^` offers the note's labels, and picking one closes the mark.
    body->setProperty("cursorPosition", int(text.indexOf(u"\n")));
    for (const QChar c : u" More[^r"_s)
        QTest::keyClick(m_window.get(), c.toLatin1());
    auto *popup = m_editor->findChild<QObject *>(u"footnotePopup"_s);
    QVERIFY(popup);
    QTRY_COMPARE(popup->property("items").toList().size(), 1);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(body->property("text").toString().contains(u". More[^rope]\n"_s));

    // Read mode numbers them in order and lists them at the end.
    body->setProperty("text", text);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTextDocument *doc =
        reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"A rope1 and a lamp2 and[^none]."_s));
    int at = -1;
    QVERIFY(QMetaObject::invokeMethod(reading, "footnotePosition", Q_RETURN_ARG(int, at),
                                      Q_ARG(int, 2)));
    QCOMPARE(doc->findBlock(at).text(), u"Oil."_s);
    QVERIFY(!doc->toPlainText().contains(u"[^rope]:"_s));
    // Marks and notes alike are smaller than the text, and muted.
    const QColor muted = greylock::ui::Theme::instance()->textMuted();
    QTextCursor note(doc->findBlock(at));
    note.movePosition(QTextCursor::NextCharacter);
    QCOMPARE(note.charFormat().foreground().color(), muted);
    const int textSize = reader->property("font").value<QFont>().pixelSize();
    QVERIFY(note.charFormat().intProperty(QTextFormat::FontPixelSize) < textSize);
    QTextCursor raised(doc);
    raised.setPosition(int(doc->toPlainText().indexOf(u"rope1"_s)) + 5);
    QCOMPARE(raised.charFormat().foreground().color(), muted);
    // Raised, it is drawn smaller by Qt alone, not made smaller again on top.
    QCOMPARE(raised.charFormat().verticalAlignment(), QTextCharFormat::AlignSuperScript);
    QVERIFY(!raised.charFormat().hasProperty(QTextFormat::FontPixelSize));
    m_settings->setReadMode(false);
}

void TestNoteEditor::movesBlocksWithAltArrows()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"## Plan\n\n- milk\n- eggs\n  - six\n"_s);
    body->setProperty("cursorPosition", int(body->property("text").toString().indexOf(u"eggs")));
    QTest::keyClick(m_window.get(), Qt::Key_Up, Qt::AltModifier);
    QTRY_COMPARE(body->property("text").toString(), u"## Plan\n\n- eggs\n  - six\n- milk\n"_s);
    QCOMPARE(body->property("cursorPosition").toInt(),
             int(body->property("text").toString().indexOf(u"eggs")));
    // One step to undo.
    QVERIFY(QMetaObject::invokeMethod(body, "undo"));
    QCOMPARE(body->property("text").toString(), u"## Plan\n\n- milk\n- eggs\n  - six\n"_s);
    body->setProperty("cursorPosition", 3);
    QTest::keyClick(m_window.get(), Qt::Key_Right, Qt::AltModifier | Qt::ShiftModifier);
    QTRY_VERIFY(body->property("text").toString().startsWith(u"### Plan"_s));
}

void TestNoteEditor::pastesWebPagesAsMarkdown()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", QString());
    const auto copy = [](const QString &html, const QString &plain) {
        auto *data = new QMimeData;
        data->setHtml(html);
        data->setText(plain);
        QGuiApplication::clipboard()->setMimeData(data);
    };
    copy(u"<p>Bring <b>rope</b> and <a href=\"https://example.org\">oil</a>.</p>"_s,
         u"Bring rope and oil."_s);
    QTest::keyClick(m_window.get(), Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(body->property("text").toString(),
                 u"Bring **rope** and [oil](https://example.org)."_s);
    // Ctrl+Shift+V pastes the plain text.
    body->setProperty("text", QString());
    QTest::keyClick(m_window.get(), Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(body->property("text").toString(), u"Bring rope and oil."_s);
    // A web address over words links them.
    body->setProperty("text", u"See the site."_s);
    QVERIFY(QMetaObject::invokeMethod(body, "select", Q_ARG(int, 4), Q_ARG(int, 12)));
    QGuiApplication::clipboard()->setText(u"https://example.org/ferry"_s);
    QTest::keyClick(m_window.get(), Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(body->property("text").toString(),
                 u"See [the site](https://example.org/ferry)."_s);
    // The right-click menu has both: Paste as Ctrl+V does, and Paste as plain text.
    const auto trigger = [this](const QString &name) {
        QObject *item = m_editor->findChild<QObject *>(name);
        QVERIFY(item);
        QCOMPARE(item->property("keys").toString().isEmpty(), false);
        QMetaObject::invokeMethod(item, "triggered");
    };
    copy(u"<p>Bring <b>rope</b>.</p>"_s, u"Bring rope."_s);
    body->setProperty("text", QString());
    trigger(u"editPaste"_s);
    QTRY_COMPARE(body->property("text").toString(), u"Bring **rope**."_s);
    body->setProperty("text", QString());
    trigger(u"editPastePlain"_s);
    QTRY_COMPARE(body->property("text").toString(), u"Bring rope."_s);
}

void TestNoteEditor::movesASectionToAnotherNote()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    const QString text =
        u"Intro\n\n## Packing\nBring [the pitch](Ashfall/Pitch.md).\n\n## Later\nlater on\n"_s;
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.indexOf(u"Bring")));
    // The switcher leaves out the note the text comes from while picking.
    m_vault->switcher()->setQuery(u"Welcome"_s);
    QCOMPARE(m_vault->switcher()->pathAt(0), u"Welcome.md"_s);
    m_vault->switcher()->setExcluded(u"Welcome.md"_s);
    QVERIFY(m_vault->switcher()->pathAt(0) != u"Welcome.md"_s);
    m_vault->switcher()->setExcluded({});
    m_vault->switcher()->setQuery({});
    QSignalSpy requested(m_editor.get(), SIGNAL(moveToNoteRequested()));
    QVariant done;
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "startMove", Q_RETURN_ARG(QVariant, done)));
    QVERIFY(done.toBool());
    QCOMPARE(requested.count(), 1);
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "finishMove", Q_RETURN_ARG(QVariant, done),
                                      Q_ARG(QVariant, u"Recipes/Pancakes.md"_s),
                                      Q_ARG(QVariant, QString()), Q_ARG(QVariant, true)));
    QVERIFY(done.toBool());
    // A link to it is left where the section was, and its links work from its new folder.
    QCOMPARE(body->property("text").toString(),
             u"Intro\n\n[Pancakes](Recipes/Pancakes.md)\n\n## Later\nlater on\n"_s);
    QString error;
    const QString pancakes =
        notefile::read(m_root + u"/Recipes/Pancakes.md"_s, &error).value_or(error);
    QVERIFY2(pancakes.endsWith(u"\n\n## Packing\nBring [the pitch](../Ashfall/Pitch.md).\n"_s),
             qPrintable(pancakes));

    // A selection goes to a new note beside this one, leaving nothing behind without a link.
    const qsizetype later = body->property("text").toString().indexOf(u"later on");
    QVERIFY(QMetaObject::invokeMethod(body, "select", Q_ARG(int, int(later)),
                                      Q_ARG(int, int(later) + 8)));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "startMove", Q_RETURN_ARG(QVariant, done)));
    QVERIFY(done.toBool());
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "finishMove", Q_RETURN_ARG(QVariant, done),
                                      Q_ARG(QVariant, QString()), Q_ARG(QVariant, u"Someday"_s),
                                      Q_ARG(QVariant, false)));
    QVERIFY(done.toBool());
    QVERIFY(!body->property("text").toString().contains(u"later on"_s));

    // Indented lines go as they are.
    body->setProperty("text", u"- top\n  - nested item\n"_s);
    QVERIFY(QMetaObject::invokeMethod(body, "select", Q_ARG(int, 6), Q_ARG(int, 22)));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "startMove", Q_RETURN_ARG(QVariant, done)));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "finishMove", Q_RETURN_ARG(QVariant, done),
                                      Q_ARG(QVariant, QString()), Q_ARG(QVariant, u"Nested"_s),
                                      Q_ARG(QVariant, false)));
    QVERIFY(done.toBool());
    QVERIFY(notefile::read(m_root + u"/Nested.md"_s, &error)
                .value_or(error)
                .endsWith(u"\n  - nested item\n"_s));
    QCOMPARE(notefile::read(m_root + u"/Someday.md"_s, &error)
                 .value_or(error)
                 .trimmed()
                 .endsWith(u"later on"_s),
             true);
}

void TestNoteEditor::focusingPutsAwayWhatIsOutside()
{
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const auto pictures = [body] {
        int count = 0;
        for (QQuickItem *child : body->childItems())
            count += child->objectName() == u"notePicture"_s && child->isVisible() ? 1 : 0;
        return count;
    };
    QTRY_VERIFY(pictures() > 0);
    QTRY_VERIFY(find(u"propertiesPanel"_s)->isVisible());
    // A section of its own at the end, away from the picture.
    const QString text = body->property("text").toString() + u"\n## Later\nJust words.\n"_s;
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.indexOf(u"Just words")));
    QTRY_VERIFY(!styler->property("folds").toList().isEmpty());
    QVariant done;
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "toggleFocus", Q_RETURN_ARG(QVariant, done)));
    QVERIFY(done.toBool());
    // The picture, the properties and what links here go with the rest of the note.
    QTRY_COMPARE(pictures(), 0);
    QVERIFY(!find(u"propertiesPanel"_s)->isVisible());
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "toggleFocus", Q_RETURN_ARG(QVariant, done)));
    QTRY_VERIFY(pictures() > 0);
}

void TestNoteEditor::focusesOnASection()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    body->forceActiveFocus();
    const QString text =
        u"# A\na text\n\n## A1\nunder A1\n\n- item\n  - beneath\n\n# B\nabout B\n"_s;
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.indexOf(u"under A1")));
    const auto shown = [body](const QString &words) {
        QTextDocument *doc =
            body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        return doc->find(words).block().isVisible();
    };
    QVariant done;
    QTRY_VERIFY(!styler->property("folds").toList().isEmpty());
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "toggleFocus", Q_RETURN_ARG(QVariant, done)));
    QVERIFY(done.toBool());
    // Only the section shows, under a bar naming the headings it sits under.
    const QVariantMap focus = styler->property("focus").toMap();
    QCOMPARE(focus.value(u"start"_s).toInt(), int(text.indexOf(u"## A1")));
    QCOMPARE(focus.value(u"trail"_s).toStringList(), (QStringList{u"A"_s, u"A1"_s}));
    QVERIFY(shown(u"under A1"_s));
    QVERIFY(shown(u"beneath"_s));
    QVERIFY(!shown(u"a text"_s));
    QVERIFY(!shown(u"about B"_s));
    QQuickItem *bar = find(u"focusBar"_s);
    QTRY_VERIFY(bar->isVisible());

    // Typing on the focused heading's own line keeps the focus.
    body->setProperty("cursorPosition", int(text.indexOf(u"## A1")) + 5);
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QTest::qWait(100);
    QCOMPARE(styler->property("focused").toString(), u"A1x"_s);
    QVERIFY(!shown(u"about B"_s));
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTRY_COMPARE(styler->property("focused").toString(), u"A1"_s);

    // Typing at the end of its last line, just before where it ends, or a new line there, keeps
    // the focus.
    QCOMPARE(styler->property("focus").toMap().value(u"end"_s).toInt(),
             int(text.indexOf(u"beneath")) + 8);
    body->setProperty("cursorPosition",
                      styler->property("focus").toMap().value(u"end"_s).toInt() - 1);
    QTest::keyClick(m_window.get(), Qt::Key_Y);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::qWait(100);
    QCOMPARE(styler->property("focused").toString(), u"A1"_s);
    QVERIFY(!shown(u"about B"_s));
    // Put back as it was, which a whole new text ends the focus on, and focused again.
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.indexOf(u"under A1")));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "toggleFocus", Q_RETURN_ARG(QVariant, done)));
    QTRY_COMPARE(styler->property("focused").toString(), u"A1"_s);

    // Going to its end, where the next hidden line starts, ends the focus.
    body->setProperty("cursorPosition", focus.value(u"end"_s).toInt());
    QTRY_VERIFY(shown(u"about B"_s));
    body->setProperty("cursorPosition", int(text.indexOf(u"under A1")));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "toggleFocus", Q_RETURN_ARG(QVariant, done)));
    QTRY_VERIFY(!shown(u"about B"_s));

    // Clicking the bar shows the whole note again.
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      bar->mapToScene({bar->width() / 2, bar->height() / 2}).toPoint());
    QTRY_VERIFY(shown(u"about B"_s));
    QCOMPARE(styler->property("focused").toString(), QString());

    // A list item can be focused on too, and going outside it ends the focus.
    body->setProperty("cursorPosition", int(text.indexOf(u"item")));
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "toggleFocus", Q_RETURN_ARG(QVariant, done)));
    QTRY_VERIFY(!shown(u"under A1"_s));
    QCOMPARE(styler->property("focus").toMap().value(u"trail"_s).toStringList(),
             (QStringList{u"A"_s, u"A1"_s, u"item"_s}));
    body->setProperty("cursorPosition", 0);
    QTRY_VERIFY(shown(u"under A1"_s));

    // Ctrl+click on a fold arrow focuses on its section and leaves the fold as it is.
    const auto arrowFor = [&](const QString &key) -> QQuickItem * {
        QQuickItem *found = nullptr;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (!found && item->objectName() == u"foldArrow"_s &&
                item->parentItem()->property("fold").toMap().value(u"key"_s) == key)
                found = item;
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(qobject_cast<QQuickItem *>(m_editor.get()));
        return found;
    };
    QQuickItem *arrow = nullptr;
    QTRY_VERIFY((arrow = arrowFor(u"A1"_s)));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::ControlModifier,
                      arrow->mapToScene({arrow->width() / 2, arrow->height() / 2}).toPoint());
    QTRY_COMPARE(styler->property("focused").toString(), u"A1"_s);
    QVERIFY(!m_editor->property("folded").toStringList().contains(u"A1"_s));
    QVERIFY(shown(u"under A1"_s));
}

void TestNoteEditor::asksWhichNoteAnAmbiguousLinkMeans()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Ashfall/Ideas.md"_s, u"ferry ideas\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/Recipes/Ideas.md"_s, u"cake ideas\n"_s, &error));
    m_vault->setCurrent(u"Welcome.md"_s);
    QTRY_COMPARE(m_vault->ambiguousTargets(u"Ideas"_s).size(), 2);
    QQuickItem *body = find(u"body"_s);
    body->setProperty("text", u"See [ideas](Ideas) and [again](Ideas), not `[code](Ideas)`.\n\n"
                              u"```\n[fenced](Ideas)\n```\n"_s);

    // Following it asks which is meant, rather than guessing.
    QSignalSpy asked(m_vault.get(), &VaultController::linkAmbiguous);
    QVERIFY(m_vault->follow(u"Ideas"_s));
    QCOMPARE(asked.count(), 1);
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
    auto *menu = m_editor->findChild<QObject *>(u"whichNote"_s);
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("opened").toBool());

    // The one chosen is written into its links, and opened.
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "chooseLinkTarget",
                                      Q_ARG(QVariant, u"Ideas"_s),
                                      Q_ARG(QVariant, u"Recipes/Ideas.md"_s)));
    QCOMPARE(m_vault->current(), u"Recipes/Ideas.md"_s);
    m_vault->setCurrent(u"Welcome.md"_s);
    QTRY_VERIFY(find(u"body"_s)->property("text").toString().contains(
        u"[ideas](Recipes/Ideas) and [again](Recipes/Ideas), not `[code](Ideas)`"_s));
    // Code is left as written.
    QVERIFY(find(u"body"_s)->property("text").toString().contains(u"[fenced](Ideas)"_s));
}

void TestNoteEditor::runsSlashCommands()
{
    QString error;
    QVERIFY(QDir().mkpath(m_root + u"/Templates"_s));
    QVERIFY(notefile::write(m_root + u"/Templates/Scene.md"_s,
                            u"---\nslash: scene\n---\n## Beats\nFor {{title}}.\n"_s, &error));
    m_vault->setCurrent(u"Welcome.md"_s);
    QTRY_COMPARE(m_vault->templates().size(), 1);
    QQuickItem *body = find(u"body"_s);
    auto *popup = m_editor->findChild<QObject *>(u"slashPopup"_s);
    QVERIFY(popup);
    const auto type = [this](const QString &text) {
        for (const QChar c : text)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };
    const auto offered = [popup] {
        QStringList texts;
        for (const QVariant &each : popup->property("items").toList())
            texts.append(each.toMap().value(u"text"_s).toString());
        return texts;
    };
    body->forceActiveFocus();
    body->setProperty("text", QString());

    // A slash at a line's start offers them all, and typing narrows them.
    type(u"/"_s);
    QTRY_VERIFY(offered().size() > 10);
    QVERIFY(offered().contains(u"scene"_s));
    type(u"cal"_s);
    // Each kind of callout, a note first.
    QTRY_COMPARE(offered().size(), 5);
    QCOMPARE(offered().first(), u"Callout: note"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(body->property("text").toString(), u"> [!NOTE]\n> "_s);
    // Its type after the word, as /callout tip.
    body->setProperty("text", QString());
    type(u"/callout ti"_s);
    QTRY_COMPARE(offered(), QStringList{u"Callout: tip"_s});
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(body->property("text").toString(), u"> [!TIP]\n> "_s);

    // After a space too; the command takes the slash and what was typed away.
    body->setProperty("text", QString());
    type(u"Pack /to-d"_s);
    QTRY_COMPARE(offered(), QStringList{u"To-do"_s});
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QTRY_COMPARE(body->property("text").toString(), u"- [ ] Pack "_s);

    // Inside a word, code, math or front matter it stays a slash.
    body->setProperty("text", QString());
    type(u"and/or"_s);
    QTest::qWait(50);
    QVERIFY(offered().isEmpty());
    QCOMPARE(body->property("text").toString(), u"and/or"_s);
    for (const QString &around : {u"```\ncd X\n```\n"_s, u"Sum $a X b$ here.\n"_s}) {
        body->setProperty("text", QString(around).replace(u"X"_s, QString()));
        body->setProperty("cursorPosition", int(around.indexOf(u'X')));
        type(u"/t"_s);
        QTest::qWait(50);
        QVERIFY2(offered().isEmpty(), qPrintable(around));
    }
    // The cursor never rests in hidden front matter, so the styler is asked there directly.
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    body->setProperty("text", u"---\nkey: a /t\n---\nText\n"_s);
    QVariantMap slash;
    QVERIFY(QMetaObject::invokeMethod(styler, "slashAt", Q_RETURN_ARG(QVariantMap, slash),
                                      Q_ARG(int, 13)));
    QVERIFY(slash.isEmpty());

    // A template, by the name its slash key gives it, is filled in at the cursor.
    body->setProperty("text", QString());
    type(u"/scene"_s);
    QTRY_COMPARE(offered(), QStringList{u"scene"_s});
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(body->property("text").toString(), u"## Beats\nFor Welcome.\n"_s);
}

void TestNoteEditor::cancelsToDos()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"- [ ] Go to the fair\n- [ ] Buy rope\n"_s);
    body->setProperty("cursorPosition", 8);
    QVariant done;
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "cancelTask", Q_RETURN_ARG(QVariant, done)));
    QVERIFY(done.toBool());
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    QCOMPARE(body->property("text").toString(),
             u"- [-] Go to the fair @cancelled %1\n- [ ] Buy rope\n"_s.arg(today));
    // One step to undo.
    QVERIFY(QMetaObject::invokeMethod(body, "undo"));
    QCOMPARE(body->property("text").toString(), u"- [ ] Go to the fair\n- [ ] Buy rope\n"_s);
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "cancelTask", Q_RETURN_ARG(QVariant, done)));

    // Clicking its box opens it again.
    body->setProperty("cursorPosition", int(body->property("text").toString().indexOf(u"Buy")));
    QTest::qWait(50);
    QRectF box;
    QVERIFY(QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, box),
                                      Q_ARG(int, 3)));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, body->mapToScene(box.center()).toPoint());
    QTRY_COMPARE(body->property("text").toString(), u"- [ ] Go to the fair\n- [ ] Buy rope\n"_s);
}

void TestNoteEditor::listsHeadingsInPlaceOfAContentsMarker()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    QVERIFY(styler);
    const auto headings = [styler] {
        const QVariantList contents = styler->property("contents").toList();
        return contents.isEmpty() ? QVariantList{QVariant(u"none"_s)}
                                  : contents.first().toMap().value(u"headings"_s).toList();
    };
    const QString text = u"${toc}\n\n# Plan\n\ntext\n\n## Later\n\nend\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.size()) - 1);
    QTRY_COMPARE(headings().size(), 2);
    QCOMPARE(headings().at(1).toMap().value(u"text"_s).toString(), u"Later"_s);
    QCOMPARE(headings().at(1).toMap().value(u"level"_s).toInt(), 2);

    // A heading added below shows in the list.
    body->setProperty("cursorPosition", int(text.indexOf(u"end"_s)));
    for (const QChar c : u"## Last"_s)
        QTest::keyClick(m_window.get(), c.toLatin1());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(headings().size(), 3);

    // Clicking an entry takes the cursor to its heading.
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = [&]() -> QQuickItem * {
        QQuickItem *found = nullptr;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (!found && item->objectName() == u"contentsEntry"_s &&
                item->property("modelData").toMap().value(u"text"_s) == u"Later"_s)
                found = item;
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(body);
        return found;
    }()));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      entry->mapToScene({10, entry->height() / 2}).toPoint());
    QTRY_COMPARE(body->property("cursorPosition").toInt(),
                 int(body->property("text").toString().indexOf(u"## Later"_s)));

    // On the cursor's line it is the marker again, to edit.
    body->setProperty("cursorPosition", 1);
    QTRY_COMPARE(styler->property("contents").toList().size(), 0);
}

void TestNoteEditor::readingShowsTheArrowAndAHandForClicks()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    find(u"body"_s)->setProperty(
        "text",
        u"Plain words to read.\n\n- [ ] Buy milk\n\nSee [the site](https://example.com).\n"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *hover = reader->findChild<QObject *>(u"readHover"_s);
    QVERIFY(hover);
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"Buy milk"_s));
    const auto at = [&](const QString &words, qreal dx) {
        QRectF place;
        QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, int(doc->toPlainText().indexOf(words))));
        return reader->mapToScene(place.center() + QPointF(dx, 0)).toPoint();
    };
    const auto shape = [&](const QPoint &point) {
        QTest::mouseMove(m_window.get(), point);
        return Qt::CursorShape(hover->property("cursorShape").toInt());
    };

    // Text to read takes the arrow, not the text cursor.
    QTRY_COMPARE(shape(at(u"words"_s, 0)), Qt::ArrowCursor);
    // What a click acts on takes the hand: a link, and a to-do's box left of its text.
    QTRY_COMPARE(shape(at(u"the site"_s, 2)), Qt::PointingHandCursor);
    QTRY_COMPARE(shape(at(u"Buy milk"_s, -12)), Qt::PointingHandCursor);
    QTRY_COMPARE(shape(at(u"Buy milk"_s, 4)), Qt::ArrowCursor);
    m_settings->setReadMode(false);
}

void TestNoteEditor::readingIndentsQuotesAStepWithABar()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    find(u"body"_s)->setProperty(
        "text", u"Plain line.\n\n> Quoted line.\n>\n> > Nested line.\n\nAfter.\n"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"Nested line."_s));
    const auto left = [&](const QString &words) {
        QRectF place;
        QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, int(doc->toPlainText().indexOf(words))));
        return place.x();
    };
    const qreal step = greylock::ui::Theme::instance()->space5();

    // A step in for each level, not Qt's wide indent.
    QCOMPARE(left(u"Quoted line."_s) - left(u"Plain line."_s), step);
    QCOMPARE(left(u"Nested line."_s) - left(u"Plain line."_s), 2 * step);
    QCOMPARE(left(u"After."_s), left(u"Plain line."_s));

    // A bar down each level: the outer one over both quoted lines, the inner over the nested.
    QList<QQuickItem *> bars;
    for (QQuickItem *child : reader->childItems()) {
        if (child->objectName() == u"quoteBar"_s)
            bars.append(child);
    }
    QTRY_COMPARE(bars.size(), 2);
    std::sort(bars.begin(), bars.end(),
              [](QQuickItem *a, QQuickItem *b) { return a->x() < b->x(); });
    QCOMPARE(bars.last()->x() - bars.first()->x(), step);
    QVERIFY(bars.first()->height() > bars.last()->height());
    QVERIFY(bars.first()->x() + bars.first()->width() <= left(u"Quoted line."_s));

    // Code in a quote keeps its indent; code straight after it, out of the quote, does not.
    m_settings->setReadMode(false);
    find(u"body"_s)->setProperty(
        "text", u"Plain line.\n\n> ```\n> quoted code\n> ```\n\n```\nplain code\n```\n"_s);
    m_settings->setReadMode(true);
    QTRY_VERIFY(doc->toPlainText().contains(u"plain code"_s));
    QTRY_COMPARE(left(u"quoted code"_s) - left(u"plain code"_s), step);
    m_settings->setReadMode(false);
}

void TestNoteEditor::findScrollsToEachMatch()
{
    QString text = u"A needle at the top.\n\n"_s;
    for (int i = 0; i < 120; ++i)
        text += u"Hay, line %1.\n\n"_s.arg(i);
    text += u"A needle at the bottom.\n"_s;
    QString error;
    QVERIFY(notefile::write(m_root + u"/Haystack.md"_s, text, &error));
    m_vault->setCurrent(u"Haystack.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    QQuickItem *scroll = find(u"scroll"_s);
    scroll->setProperty("contentY", 0);
    QMetaObject::invokeMethod(m_editor.get(), "find", Q_ARG(QVariant, false));
    QQuickItem *field = find(u"findField"_s);
    QTRY_VERIFY(field->hasActiveFocus());
    for (const char c : "needle")
        if (c != 0)
            QTest::keyClick(m_window.get(), c);
    QQuickItem *bar = find(u"findBar"_s);
    QTRY_COMPARE(bar->property("starts").toList().size(), 2);
    // The next match, far below, is brought into view though the find field has the keys.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(bar->property("current").toInt(), 1);
    const auto shown = [&] {
        const QRectF at = body->property("cursorRectangle").toRectF();
        const qreal y = body->mapToItem(scroll, at.topLeft()).y();
        return y >= 0 && y + at.height() <= scroll->height();
    };
    QTRY_VERIFY(shown());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(shown());

    // Back in the note with the bar still open, typing keeps typewriter scrolling's middle line.
    m_settings->setTypewriter(true);
    const auto typewriterOff = qScopeGuard([this] { m_settings->setTypewriter(false); });
    body->forceActiveFocus();
    QTRY_VERIFY(body->hasActiveFocus());
    QVERIFY(bar->isVisible());
    body->setProperty("cursorPosition", int(text.indexOf(u"line 60"_s)));
    QTest::qWait(50);
    scroll->setProperty("contentY", 0);
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QTRY_VERIFY(
        qAbs(body->mapToItem(scroll, body->property("cursorRectangle").toRectF().center()).y() -
             scroll->height() / 2) < 40);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
}

void TestNoteEditor::viFindsWithSlash()
{
    m_settings->setViMode(true);
    const auto off = qScopeGuard([this] { m_settings->setViMode(false); });
    QString text = u"A needle at the top.\n\n"_s;
    for (int i = 0; i < 120; ++i)
        text += u"Hay, line %1.\n\n"_s.arg(i);
    text += u"A needle at the bottom.\n"_s;
    QString error;
    QVERIFY(notefile::write(m_root + u"/Pins.md"_s, text, &error));
    // Once the vault has heard of the new file, so its word of it comes before the search.
    QTRY_VERIFY(m_vault->index()->note(u"Pins.md"_s));
    m_vault->setCurrent(u"Pins.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    QTRY_COMPARE(vi->property("mode").toString(), u"normal"_s);
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    // / opens find, and Return goes back to the note on the match, as in vim.
    type(u"/"_s);
    QQuickItem *field = find(u"findField"_s);
    QTRY_VERIFY(field->hasActiveFocus());
    type(u"needle"_s);
    QQuickItem *bar = find(u"findBar"_s);
    QTRY_COMPARE(bar->property("starts").toList().size(), 2);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(body->hasActiveFocus());
    QVERIFY(bar->isVisible());
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);

    // n and N go on and back through the matches, each brought into view.
    QQuickItem *scroll = find(u"scroll"_s);
    type(u"n"_s);
    QCOMPARE(bar->property("current").toInt(), 1);
    QTRY_VERIFY(body->mapToItem(scroll, body->property("cursorRectangle").toRectF().topLeft()).y() <
                scroll->height());
    type(u"N"_s);
    QCOMPARE(bar->property("current").toInt(), 0);
    QCOMPARE(body->property("text").toString(), text);

    // Written again as it was, outside Jot, the note stays as shown, the search open.
    QVERIFY(notefile::write(m_root + u"/Pins.md"_s, text, &error));
    QTest::qWait(600);
    QVERIFY(bar->isVisible());

    // Opened as Ctrl+F opens it, Return goes on to the next match, as without vi.
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!bar->isVisible());
    QMetaObject::invokeMethod(m_editor.get(), "find", Q_ARG(QVariant, false));
    QTRY_VERIFY(field->hasActiveFocus());
    QTRY_COMPARE(bar->property("starts").toList().size(), 2);
    const int at = bar->property("current").toInt();
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(bar->property("current").toInt(), (at + 1) % 2);
    QVERIFY(field->hasActiveFocus());
}

void TestNoteEditor::viGlidesAndKeepsLinesAroundTheCursor()
{
    m_settings->setViMode(true);
    m_settings->setViScrollMargin(5);
    const auto restore = qScopeGuard([this] {
        m_settings->setViMode(false);
        m_settings->setViScrollMargin(20);
        m_settings->setSmoothScroll(false);
    });
    QString text;
    for (int i = 0; i < 200; ++i)
        text += u"Line %1.\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Lines.md"_s, text, &error));
    m_vault->setCurrent(u"Lines.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    QQuickItem *scroll = find(u"scroll"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    QTRY_COMPARE(vi->property("mode").toString(), u"normal"_s);
    const auto below = [&] {
        const QRectF at = body->property("cursorRectangle").toRectF();
        return scroll->height() - (body->mapToItem(scroll, at.topLeft()).y() + at.height());
    };
    const qreal line = body->property("cursorRectangle").toRectF().height();

    // Going down with j, the view moves before the cursor reaches its foot, keeping five lines.
    for (int i = 0; i < 60; ++i)
        QTest::keyClick(m_window.get(), Qt::Key_J);
    QTRY_VERIFY(scroll->property("contentY").toReal() > 0);
    QTRY_VERIFY2(below() >= 5 * line - 2, qPrintable(QString::number(below() / line)));

    // Gliding, the view is on its way to the line rather than there at once.
    m_settings->setSmoothScroll(true);
    const qreal from = scroll->property("contentY").toReal();
    QTest::keyClick(m_window.get(), 'G');
    // Asked right away, as a slow runner may finish the glide before a later look.
    QVERIFY(scroll->property("gliding").toBool());
    QTRY_VERIFY(scroll->property("contentY").toReal() > from + 1000);
    // At the end, the margin gives way, even the default's 20 lines: the view goes no further
    // than the note's last line.
    m_settings->setViScrollMargin(20);
    m_settings->setSmoothScroll(false);
    body->setProperty("cursorPosition", body->property("length").toInt());
    QTest::qWait(500);
    QVERIFY(scroll->property("contentY").toReal() <=
            scroll->property("contentHeight").toReal() - scroll->height() + 1);
}

void TestNoteEditor::readingFindsSelectsAndCopies()
{
    QString error;
    QVERIFY(notefile::write(
        m_root + u"/Orchard.md"_s,
        u"An apple and a [pear](https://example.com/apple).\nAnother apple.\n"_s, &error));
    m_vault->setCurrent(u"Orchard.md"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    QTRY_VERIFY(reader->property("text").toString().contains(u"Another"_s));

    // Ctrl+F finds without leaving Read mode, in the note as drawn: not a link's address, and
    // nothing to replace.
    QMetaObject::invokeMethod(m_editor.get(), "find", Q_ARG(QVariant, true));
    QQuickItem *bar = find(u"findBar"_s);
    QTRY_VERIFY(bar->isVisible());
    QVERIFY(m_settings->readMode());
    QVERIFY(!bar->property("replacing").toBool());
    QTRY_VERIFY(find(u"findField"_s)->hasActiveFocus());
    for (const char c : "apple")
        if (c != 0)
            QTest::keyClick(m_window.get(), c);
    QTRY_COMPARE(bar->property("starts").toList().size(), 2);
    QCOMPARE(reader->property("selectedText").toString(), u"apple"_s);
    const auto marks = [reader] {
        int count = 0;
        for (QQuickItem *child : reader->childItems())
            count += child->objectName() == u"foundMark"_s && child->isVisible();
        return count;
    };
    QTRY_COMPARE(marks(), 2);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!bar->isVisible());
    QTRY_COMPARE(marks(), 0);
    QVERIFY(m_settings->readMode());

    // The keys select and copy; typing changes nothing.
    reader->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier);
    QVERIFY(reader->property("selectedText").toString().startsWith(u"An apple"_s));
    QTest::keyClick(m_window.get(), Qt::Key_C, Qt::ControlModifier);
    QVERIFY(QGuiApplication::clipboard()->text().contains(u"Another apple."_s));
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QTest::keyClick(m_window.get(), Qt::Key_Delete);
    QVERIFY(m_vault->currentText().startsWith(u"An apple"_s));
    QVERIFY(reader->property("text").toString().startsWith(u"An apple"_s));
    m_settings->setReadMode(false);
}

void TestNoteEditor::readingTakesViKeys()
{
    QString lines;
    for (int i = 0; i < 120; ++i)
        lines += u"Line %1 of the long note.\n\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Long.md"_s, lines + u"The last word.\n"_s, &error));
    m_vault->setCurrent(u"Long.md"_s);
    m_settings->setViMode(true);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    QTRY_VERIFY(reader->property("text").toString().contains(u"last word"_s));
    QQuickItem *scroll = find(u"scroll"_s);
    reader->forceActiveFocus();
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    // j and k scroll; G and gg go to the end and the start.
    type(u"j"_s);
    QTRY_VERIFY(scroll->property("contentY").toReal() > 0);
    type(u"G"_s);
    QTRY_VERIFY(scroll->property("contentY").toReal() > 1000);
    const qreal end = scroll->property("contentY").toReal();
    type(u"k"_s);
    QTRY_VERIFY(scroll->property("contentY").toReal() < end);
    type(u"gg"_s);
    QTRY_COMPARE(scroll->property("contentY").toReal(), 0.0);

    // / finds, Return goes back to the note on the match, and n and N step through them.
    type(u"/"_s);
    QQuickItem *bar = find(u"findBar"_s);
    QTRY_VERIFY(bar->isVisible());
    type(u"last"_s);
    QTRY_COMPARE(bar->property("starts").toList().size(), 1);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    type(u"Line 1"_s);
    QTRY_VERIFY(bar->property("starts").toList().size() > 2);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(reader->hasActiveFocus());
    QCOMPARE(bar->property("current").toInt(), 0);
    type(u"nn"_s);
    QCOMPARE(bar->property("current").toInt(), 2);
    type(u"N"_s);
    QCOMPARE(bar->property("current").toInt(), 1);
    QVERIFY(scroll->property("contentY").toReal() > 0);

    // y copies what is selected; Escape closes the bar, then leaves the note.
    type(u"y"_s);
    QCOMPARE(QGuiApplication::clipboard()->text(), u"Line 1"_s);
    QSignalSpy left(m_editor.get(), SIGNAL(leftNote()));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!bar->isVisible());
    QCOMPARE(left.size(), 0);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(left.size(), 1);
    m_settings->setReadMode(false);
    m_settings->setViMode(false);
}

void TestNoteEditor::foldsWhatIsUnderAListItem()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Trip.md"_s,
                            u"- [ ] Plan the trip\n    - [ ] book train\n    - [x] pack\n"
                            u"- [ ] Call Soren\n\nAfter the list.\n"_s,
                            &error));
    m_vault->setCurrent(u"Trip.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"After the list"_s));
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    // One fold, for the item with lines under it, known by its words, not its checkbox.
    QTRY_COMPARE(styler->property("folds").toList().size(), 1);
    QCOMPARE(styler->property("folds").toList().first().toMap().value(u"key"_s).toString(),
             u"- Plan the trip"_s);
    auto *document = body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    const auto shown = [document](const QString &words) {
        return document->findBlock(int(document->toPlainText().indexOf(words))).isVisible();
    };

    // Folded, its lines go and the rest stays; it is kept for the note.
    QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"- Plan the trip"_s),
                              Q_ARG(QVariant, true));
    QTRY_VERIFY(!shown(u"book train"_s));
    QVERIFY(!shown(u"pack"_s));
    QVERIFY(shown(u"Call Soren"_s));
    QVERIFY(shown(u"Plan the trip"_s));
    QCOMPARE(m_vault->foldsOf(u"Trip.md"_s), QStringList{u"- Plan the trip"_s});

    // Read leaves them out too, with the item's arrow where it is drawn.
    m_settings->setReadMode(true);
    auto *reader = m_editor->findChild<QObject *>(u"reading"_s);
    QVERIFY(reader);
    QTRY_COMPARE(reader->property("folds").toList().size(), 1);
    QVERIFY(reader->property("folds").toList().first().toMap().value(u"position"_s).toInt() >= 0);
    QQuickItem *reading = find(u"reader"_s);
    QVERIFY(!reading->property("text").toString().contains(u"book train"_s));
    m_settings->setReadMode(false);

    // Vi's za on the item opens it again; below the list, it has no fold of its own to use.
    m_settings->setViMode(true);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(body->property("text").toString().indexOf(u"Plan")));
    QTest::keyClick(m_window.get(), Qt::Key_Z);
    QTest::keyClick(m_window.get(), Qt::Key_A);
    QTRY_VERIFY(shown(u"book train"_s));
    QVariant found;
    body->setProperty("cursorPosition",
                      int(body->property("text").toString().indexOf(u"After the list")));
    QMetaObject::invokeMethod(m_editor.get(), "foldAtCursor", Q_RETURN_ARG(QVariant, found));
    QVERIFY(found.isNull() || !found.isValid() || found.toMap().isEmpty());
    m_settings->setViMode(false);

    // A heading named like an item folds on its own.
    QVERIFY(notefile::write(m_root + u"/Drafts.md"_s,
                            u"# - draft\nHeading text.\n\n- draft\n  under the item\n"_s, &error));
    m_vault->setCurrent(u"Drafts.md"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"under the item"_s));
    QTRY_COMPARE(styler->property("folds").toList().size(), 2);
    const QVariantList both = styler->property("folds").toList();
    QVERIFY(both.at(0).toMap().value(u"key"_s) != both.at(1).toMap().value(u"key"_s));
    QVERIFY(!both.at(0).toMap().value(u"list"_s).toBool());
    QVERIFY(both.at(1).toMap().value(u"list"_s).toBool());
    QMetaObject::invokeMethod(m_editor.get(), "setFold",
                              Q_ARG(QVariant, both.at(1).toMap().value(u"key"_s)),
                              Q_ARG(QVariant, true));
    QTRY_VERIFY(!shown(u"under the item"_s));
    QVERIFY(shown(u"Heading text"_s));
    QMetaObject::invokeMethod(m_editor.get(), "setFold",
                              Q_ARG(QVariant, both.at(1).toMap().value(u"key"_s)),
                              Q_ARG(QVariant, false));

    // A quoted list is drawn as one too, and the arrow still finds its item.
    const auto readFolded = [&](const QString &name, const QString &text) {
        QString failure;
        if (!notefile::write(m_root + u'/' + name, text, &failure))
            return false;
        m_vault->setCurrent(name);
        if (!QTest::qWaitFor([&] { return body->property("text").toString() == text; }))
            return false;
        QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"- a"_s),
                                  Q_ARG(QVariant, true));
        m_settings->setReadMode(true);
        return true;
    };
    QVERIFY(readFolded(u"Quoted.md"_s, u"- a\n  under a\n\n> - q\n"_s));
    QTRY_COMPARE(reader->property("folds").toList().size(), 1);
    QVERIFY(reader->property("folds").toList().first().toMap().value(u"position"_s).toInt() >= 0);
    QVERIFY(!reading->property("text").toString().contains(u"under a"_s));
    m_settings->setReadMode(false);

    // An item Read cannot find among those it draws, here as a code line looks like one, is
    // shown unfolded rather than hidden with no arrow.
    QVERIFY(readFolded(u"Coded.md"_s, u"- a\n  under a\n\nText.\n\n    - code\n"_s));
    QTRY_VERIFY(reading->property("text").toString().contains(u"under a"_s));
    m_settings->setReadMode(false);
}

void TestNoteEditor::foldingKeepsItsLineInPlace()
{
    QString text;
    for (const QString &heading : {u"Alpha"_s, u"Beta"_s, u"Gamma"_s}) {
        text += u"# "_s + heading + u"\n"_s;
        for (int i = 0; i < 40; ++i)
            text += u"A paragraph under "_s + heading + u".\n\n"_s;
    }
    QString error;
    QVERIFY(notefile::write(m_root + u"/Long.md"_s, text, &error));
    m_vault->setCurrent(u"Long.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    QQuickItem *scroll = find(u"scroll"_s);
    body->forceActiveFocus();
    QTRY_VERIFY(body->hasActiveFocus());
    // The cursor far below, out of view, where folding above it moves it.
    body->setProperty("cursorPosition", int(text.size()));
    const int beta = int(text.indexOf(u"# Beta"_s));

    // The heading's height on screen, in the view drawn now.
    const auto screenY = [&](QQuickItem *view, int position) {
        QRectF place;
        QMetaObject::invokeMethod(view, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, position));
        return view->mapToItem(scroll, place.topLeft()).y();
    };
    const auto fold = [this](const QString &key, bool folded) {
        QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, key),
                                  Q_ARG(QVariant, folded));
    };
    // Scrolled so Beta is halfway down, far above the cursor.
    QTRY_VERIFY(scroll->property("contentHeight").toReal() > 3 * scroll->height());
    scroll->setProperty("contentY", screenY(body, beta) + scroll->property("contentY").toReal() -
                                        scroll->height() / 2);
    const qreal before = screenY(body, beta);
    QVERIFY(scroll->property("contentY").toReal() > 0);
    QVERIFY(before > 0 && before < scroll->height());

    // Folding Beta, and opening it again, keeps it where it is.
    fold(u"Beta"_s, true);
    QTRY_VERIFY(!m_editor->property("held").isValid() || m_editor->property("held").isNull());
    QCOMPARE(screenY(body, beta), before);
    fold(u"Beta"_s, false);
    QTRY_VERIFY(m_editor->property("held").isNull());
    QCOMPARE(screenY(body, beta), before);

    // In Read too.
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTRY_VERIFY(reader->isVisible() && reading->property("folds").toList().size() == 3);
    // Once the line kept from writing is back at the top, as it is a moment after Read opens.
    QTRY_COMPARE(m_editor->property("lineToKeep").toInt(), 0);
    const int readBeta =
        reading->property("folds").toList().at(1).toMap().value(u"position"_s).toInt();
    // Read's own cursor where a click left it, below Beta.
    reader->setProperty("cursorPosition", reader->property("length").toInt() - 1);
    scroll->setProperty("contentY", screenY(reader, readBeta) +
                                        scroll->property("contentY").toReal() -
                                        scroll->height() / 2);
    const qreal readBefore = screenY(reader, readBeta);
    QVERIFY(scroll->property("contentY").toReal() > 0);
    fold(u"Beta"_s, true);
    QTRY_VERIFY(m_editor->property("held").isNull());
    // Within a pixel: Read lays its text out to half pixels on some platforms.
    QTRY_VERIFY(qAbs(screenY(reader, readBeta) - readBefore) <= 1);
    fold(u"Beta"_s, false);
    QTRY_VERIFY(m_editor->property("held").isNull());
    QTRY_VERIFY(qAbs(screenY(reader, readBeta) - readBefore) <= 1);

    m_settings->setReadMode(false);
}

void TestNoteEditor::foldingAllKeepsItsLineInPlace()
{
    // Enough sections that, folded, the note is still taller than the view.
    QString text;
    for (int i = 1; i <= 80; ++i) {
        text += u"# Section %1\n"_s.arg(i);
        for (int j = 0; j < 6; ++j)
            text += u"A paragraph under section %1.\n\n"_s.arg(i);
    }
    QString error;
    QVERIFY(notefile::write(m_root + u"/Sections.md"_s, text, &error));
    m_vault->setCurrent(u"Sections.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    QQuickItem *scroll = find(u"scroll"_s);
    const auto screenY = [&](QQuickItem *view, int position) {
        QRectF place;
        QMetaObject::invokeMethod(view, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, position));
        return view->mapToItem(scroll, place.topLeft()).y();
    };
    const auto foldAll = [this](bool fold) {
        QMetaObject::invokeMethod(m_editor.get(), "foldAll", Q_ARG(QVariant, fold));
        QTRY_VERIFY(m_editor->property("held").isNull());
    };
    body->forceActiveFocus();
    QTRY_VERIFY(body->hasActiveFocus());

    // In Styled, the cursor's line, in view, stays where it is.
    const int forty = int(text.indexOf(u"# Section 40\n"_s));
    body->setProperty("cursorPosition", forty);
    scroll->setProperty("contentY", scroll->property("contentY").toReal() + screenY(body, forty) -
                                        scroll->height() / 2);
    const qreal before = screenY(body, forty);
    QVERIFY(before > 0 && before < scroll->height());
    foldAll(true);
    QCOMPARE(screenY(body, forty), before);
    foldAll(false);
    QCOMPARE(screenY(body, forty), before);

    // In Read, the heading at the top stays there, though Read draws the note again without what
    // was folded above it.
    m_settings->setReadMode(true);
    const auto off = qScopeGuard([this] { m_settings->setReadMode(false); });
    QQuickItem *reader = find(u"reader"_s);
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTRY_VERIFY(reader->isVisible() && reading->property("folds").toList().size() == 80);
    QTRY_VERIFY(m_editor->property("held").isNull());
    // The line kept from the switch to Read is put back before this scrolls.
    QTRY_COMPARE(m_editor->property("lineToKeep").toInt(), 0);
    const auto fortyInRead = [&] {
        for (const QVariant &fold : reading->property("folds").toList()) {
            if (fold.toMap().value(u"key"_s).toString() == u"Section 40"_s)
                return fold.toMap().value(u"position"_s).toInt();
        }
        return -1;
    };
    scroll->setProperty("contentY",
                        scroll->property("contentY").toReal() + screenY(reader, fortyInRead()));
    QVERIFY(qAbs(screenY(reader, fortyInRead())) <= 1);
    foldAll(true);
    QTRY_VERIFY(qAbs(screenY(reader, fortyInRead())) <= 1);
    foldAll(false);
    QTRY_VERIFY(qAbs(screenY(reader, fortyInRead())) <= 1);
}

void TestNoteEditor::readsArrowKeepsItsLineInPlace()
{
    QString text;
    for (const QString &heading : {u"Alpha"_s, u"Beta"_s, u"Gamma"_s}) {
        text += u"# "_s + heading + u"\n"_s;
        for (int i = 0; i < 40; ++i)
            text += u"A paragraph under "_s + heading + u".\n\n"_s;
    }
    QString error;
    QVERIFY(notefile::write(m_root + u"/Arrows.md"_s, text, &error));
    m_vault->setCurrent(u"Arrows.md"_s);
    QTRY_COMPARE(find(u"body"_s)->property("text").toString(), text);
    QQuickItem *scroll = find(u"scroll"_s);
    m_settings->setReadMode(true);
    const auto off = qScopeGuard([this] { m_settings->setReadMode(false); });
    QQuickItem *reader = find(u"reader"_s);
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTRY_VERIFY(reader->isVisible() && reading->property("folds").toList().size() == 3);
    // Once the line kept from writing is back at the top, as it is a moment after Read opens.
    QTRY_COMPARE(m_editor->property("lineToKeep").toInt(), 0);
    const int readBeta =
        reading->property("folds").toList().at(1).toMap().value(u"position"_s).toInt();
    const auto screenY = [&](int position) {
        QRectF place;
        QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, position));
        return reader->mapToItem(scroll, place.topLeft()).y();
    };
    scroll->setProperty("contentY", screenY(readBeta) + scroll->property("contentY").toReal() -
                                        scroll->height() / 2);
    const qreal readBefore = screenY(readBeta);
    QVERIFY(scroll->property("contentY").toReal() > 0);

    // Clicked, as the arrow is in Read, which is how the issue was seen.
    const auto arrowOf = [&]() -> QQuickItem * {
        QQuickItem *found = nullptr;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *at) {
            for (QQuickItem *child : at->childItems()) {
                if (child->objectName() == u"foldLine"_s && child->isVisible() &&
                    child->property("fold").toMap().value(u"key"_s).toString() == u"Beta"_s)
                    found = child->findChild<QQuickItem *>(u"foldArrow"_s);
                look(child);
            }
        };
        look(reader->parentItem());
        return found;
    };
    const auto click = [&] {
        QQuickItem *arrow = nullptr;
        QTRY_VERIFY((arrow = arrowOf()) != nullptr);
        const QPoint at = arrow->mapToScene({arrow->width() / 2, arrow->height() / 2}).toPoint();
        QTest::mouseMove(m_window.get(), at);
        QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, at);
    };
    click();
    QTRY_VERIFY(!reader->property("text").toString().contains(u"under Beta"_s));
    QTest::qWait(300);
    QVERIFY(qAbs(screenY(readBeta) - readBefore) <= 1);
    click();
    QTRY_VERIFY(reader->property("text").toString().contains(u"under Beta"_s));
    QTest::qWait(300);
    QVERIFY(qAbs(screenY(readBeta) - readBefore) <= 1);
}

void TestNoteEditor::readFindsAListItemBelowEmbeds()
{
    // Videos above the item are drawn as cards of their own, which come after Read counts its
    // list items, so the item's arrow is found by its line, not where it was before them.
    const QString text = u"## Practice\n\n"
                         u"- [ ] Warm up\n  [Scales](https://youtu.be/aaaaaaaaaaa)\n"
                         u"- [ ] Long tones\n  [Tones](https://youtu.be/bbbbbbbbbbb)\n\n"
                         u"## Reel\n\n"
                         u"- [ ] Put together a reel\n"
                         u"  [Doubling](https://youtu.be/ccccccccccc)\n\n"
                         u"  First paragraph under it.\n\n"
                         u"  Second paragraph under it.\n"_s;
    QString error;
    QVERIFY(notefile::write(m_root + u"/Reel.md"_s, text, &error));
    m_vault->setCurrent(u"Reel.md"_s);
    QTRY_COMPARE(find(u"body"_s)->property("text").toString(), text);
    m_settings->setReadMode(true);
    const auto off = qScopeGuard([this] { m_settings->setReadMode(false); });
    QQuickItem *reader = find(u"reader"_s);
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *document = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    int position = -1;
    QTRY_VERIFY([&] {
        for (const QVariant &fold : reading->property("folds").toList()) {
            if (fold.toMap().value(u"key"_s).toString() == u"- Put together a reel"_s)
                position = fold.toMap().value(u"position"_s).toInt();
        }
        return position >= 0;
    }());
    QVERIFY2(document->findBlock(position).text().contains(u"Put together a reel"_s),
             qPrintable(document->findBlock(position).text()));
}

void TestNoteEditor::keepsFoldArrowsInView()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->setProperty("text", u"# One\nunder one\n# Two\nunder two\n"_s);
    auto *editor = qobject_cast<QQuickItem *>(m_editor.get());
    const auto arrow = [body] {
        QQuickItem *found = nullptr;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (!found && item->objectName() == u"foldArrow"_s)
                found = item;
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(body);
        return found;
    };
    QTRY_VERIFY(arrow());
    // Wide, it sits out in the margin, left of the text.
    editor->setWidth(1600);
    QTRY_VERIFY(arrow()->x() < 0);
    // Just wide enough for the note, it still shows whole, inside the editor's edge.
    editor->setWidth(560);
    QTRY_VERIFY2(arrow()->mapToItem(editor, QPointF()).x() >= 0,
                 qPrintable(QString::number(arrow()->mapToItem(editor, QPointF()).x())));
    QVERIFY(arrow()->x() < 0);
    // With line numbers, it takes its line's number's place, wide or narrow.
    m_settings->setLineNumbers(true);
    QQuickItem *gutter = find(u"gutter"_s);
    QTRY_VERIFY(gutter->isVisible());
    QTRY_COMPARE(arrow()->x(), gutter->x() + gutter->width() - arrow()->width());
    editor->setWidth(1600);
    QTRY_COMPARE(arrow()->x(), gutter->x() + gutter->width() - arrow()->width());
    // Unseen there, it takes no clicks.
    QVERIFY(arrow()->opacity() == 0 && !arrow()->isEnabled());
    // In a note of a hundred lines or more, what it draws over covers the whole number.
    const qreal twoDigits = gutter->width();
    body->setProperty("text", u"# One\n"_s + u"line\n"_s.repeated(120));
    QTRY_VERIFY(arrow() && gutter->width() > twoDigits);
    const auto cover = [&arrow] {
        QQuickItem *found = arrow();
        return found ? found->property("background").value<QQuickItem *>() : nullptr;
    };
    QTRY_VERIFY(cover() && cover()->isVisible());
    QTRY_VERIFY2(cover()->mapToItem(gutter, QPointF()).x() <= 0.01,
                 qPrintable(QString::number(cover()->mapToItem(gutter, QPointF()).x())));
    QVERIFY(cover()->mapToItem(gutter, QPointF(cover()->width(), 0)).x() >= gutter->width() - 0.01);
    m_settings->setLineNumbers(false);
    editor->setWidth(900);
}

void TestNoteEditor::aNoteWithNothingToFoldHasNoArrows()
{
    // Opened after one with headings, a note with nothing to fold keeps none of its arrows.
    m_vault->setCurrent(u"Ashfall/Crossings.md"_s);
    QQuickItem *body = find(u"body"_s);
    const auto lines = [body] {
        int count = 0;
        for (QQuickItem *child : body->childItems())
            count += child->objectName() == u"foldLine"_s ? 1 : 0;
        return count;
    };
    QTRY_VERIFY(lines() > 0);
    m_vault->setCurrent(u"Inbox/Groceries.md"_s);
    QTRY_COMPARE(lines(), 0);
}

void TestNoteEditor::foldsHeadingsAway()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Folds.md"_s,
                            u"# One\nIntro line.\n\n## Sub\nSub line.\n\n# Two\nTwo line.\n"_s,
                            &error));
    m_vault->setCurrent(u"Folds.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"Two line"_s));
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    QTRY_COMPARE(styler->property("folds").toList().size(), 3);
    const QString text = body->property("text").toString();
    const auto top = [&](const QString &words) {
        QRectF place;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, int(text.indexOf(words))));
        return place.y();
    };
    const auto folded = [this] { return m_editor->property("folded").toStringList(); };
    const auto arrows = [body] {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == u"foldArrow"_s)
                found.append(item);
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(body);
        std::sort(found.begin(), found.end(), [](QQuickItem *a, QQuickItem *b) {
            return a->mapToScene({}).y() < b->mapToScene({}).y();
        });
        return found;
    };
    const qreal height = body->property("contentHeight").toReal();
    const qreal two = top(u"# Two"_s);
    m_settings->setSourceMode(true);
    QTRY_VERIFY(body->property("contentHeight").toReal() != height);
    const qreal sourceHeight = body->property("contentHeight").toReal();
    m_settings->setSourceMode(false);
    QTRY_COMPARE(body->property("contentHeight").toReal(), height);

    // The arrow by a heading folds what is under it, down to the next of its level, away.
    QTRY_COMPARE(arrows().size(), 3);
    QQuickItem *arrow = arrows().first();
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      arrow->mapToScene({arrow->width() / 2, arrow->height() / 2}).toPoint());
    QTRY_COMPARE(folded(), QStringList{u"One"_s});
    QTRY_VERIFY(body->property("contentHeight").toReal() < height);
    QVERIFY(top(u"# Two"_s) < two);
    QVERIFY(styler->property("folds").toList().first().toMap().value(u"folded"_s).toBool());
    bool hidden = false;
    QMetaObject::invokeMethod(styler, "isFolded", Q_RETURN_ARG(bool, hidden),
                              Q_ARG(int, int(text.indexOf(u"Sub line"_s))));
    QVERIFY(hidden);
    // The note is unchanged; the fold is kept in the vault's layout, for next time.
    QCOMPARE(m_vault->currentText(), text);
    QCOMPARE(m_vault->foldsOf(u"Folds.md"_s), QStringList{u"One"_s});
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->setCurrent(u"Folds.md"_s);
    QTRY_COMPARE(folded(), QStringList{u"One"_s});

    // Source mode shows everything, and so does Read mode leave the fold's text out.
    m_settings->setSourceMode(true);
    QTRY_COMPARE(body->property("contentHeight").toReal(), sourceHeight);
    m_settings->setSourceMode(false);
    QTRY_VERIFY(body->property("contentHeight").toReal() < height);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->property("text").toString().contains(u"Two line"_s));
    QVERIFY(!reader->property("text").toString().contains(u"Intro line"_s));
    m_settings->setReadMode(false);

    // Folding with the cursor inside puts the cursor on the heading, so the fold stays.
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(text.indexOf(u"Two line"_s)));
    QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"Two"_s),
                              Q_ARG(QVariant, true));
    QCOMPARE(body->property("cursorPosition").toInt(), int(text.indexOf(u"# Two"_s)));
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->setCurrent(u"Folds.md"_s);
    QTRY_COMPARE(folded(), (QStringList{u"One"_s, u"Two"_s}));
    QMetaObject::invokeMethod(m_editor.get(), "setFold", Q_ARG(QVariant, u"Two"_s),
                              Q_ARG(QVariant, false));

    // A heading folded away with another has no arrow of its own.
    QTRY_COMPARE(arrows().size(), 2);
    const auto onLine = [&](QQuickItem *arrow, const QString &heading) {
        const qreal y = arrow->mapToScene({0, arrow->height() / 2}).y() - body->mapToScene({}).y();
        return y > top(heading) && y < top(heading) + 2 * arrow->height() + 20;
    };
    QVERIFY(onLine(arrows().first(), u"# One"_s));
    QVERIFY(onLine(arrows().last(), u"# Two"_s));

    // The cursor going into a fold shows it again.
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(text.indexOf(u"Intro"_s)));
    QTRY_COMPARE(folded(), QStringList());
    QTRY_COMPARE(body->property("contentHeight").toReal(), height);

    // Vi's za folds the cursor's heading, zM every one and zR none.
    m_settings->setViMode(true);
    body->setProperty("cursorPosition", int(text.indexOf(u"Two line"_s)));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    body->forceActiveFocus();
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1(),
                            c.isUpper() ? Qt::ShiftModifier : Qt::NoModifier);
    };
    body->setProperty("cursorPosition", int(text.indexOf(u"# Two"_s)));
    type(u"za"_s);
    QTRY_COMPARE(folded(), QStringList{u"Two"_s});
    type(u"zR"_s);
    QTRY_COMPARE(folded(), QStringList());
    type(u"zM"_s);
    QTRY_COMPARE(folded().size(), 3);
    type(u"zR"_s);
    m_settings->setViMode(false);
}

void TestNoteEditor::readingFindsTheHeadingAContentsEntryNames()
{
    // An underlined heading counts and one in a quote does not, in the list and the reader alike.
    QString error;
    QVERIFY(notefile::write(
        m_root + u"/Contents.md"_s,
        u"${toc}\n\nTitle\n=====\n\n> # Quoted\n\n> Also\n> ===\n\n## Later\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Contents.md"_s), 3000);
    m_vault->setCurrent(u"Contents.md"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *reading = m_editor->findChild<QObject *>(u"reading"_s);
    QVERIFY(reading);
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"Later"_s));
    int position = -1;
    QMetaObject::invokeMethod(reading, "headingPosition", Q_RETURN_ARG(int, position),
                              Q_ARG(int, 1));
    QCOMPARE(doc->findBlock(position).text(), u"Later"_s);
    m_settings->setReadMode(false);
}

void TestNoteEditor::outlinesTheNoteBesideIt()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *outline = find(u"outline"_s);
    QVERIFY(outline);
    QVERIFY(!outline->isVisible());
    m_settings->setOutlineShown(true);
    QTRY_VERIFY(outline->isVisible());
    // The note gives up the room the outline takes.
    QVERIFY(find(u"scroll"_s)->width() <= m_window->width() - outline->width());

    QString text = u"# Plan\n\n"_s;
    for (int i = 0; i < 60; ++i)
        text += u"line\n"_s;
    text += u"## Later\n\nend\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 2);
    QTRY_COMPARE(outline->property("headings").toList().size(), 2);
    QCOMPARE(outline->property("current").toInt(), 0);
    // A top heading's words line up with the outline's title.
    QQuickItem *title = find(u"outlineTitle"_s, outline);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = [outline]() -> QQuickItem * {
        QQuickItem *found = nullptr;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (!found && item->objectName() == u"outlineEntry"_s)
                found = item;
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(outline);
        return found;
    }()));
    QQuickItem *words = nullptr;
    for (QQuickItem *child : entry->childItems()) {
        if (QString::fromLatin1(child->metaObject()->className()).startsWith(u"QQuickText"))
            words = child;
    }
    QVERIFY(title && words);
    QCOMPARE(words->mapToItem(outline, {words->property("leftPadding").toReal(), 0}).x(),
             title->mapToItem(outline, {0, 0}).x());
    // Above the first heading, under none; hidden, it reads nothing.
    body->setProperty("text", u"---\ntitle: x\n---\nIntro\n"_s + text);
    body->setProperty("cursorPosition", 18);
    QTRY_COMPARE(outline->property("current").toInt(), -1);
    m_settings->setOutlineShown(false);
    QTRY_COMPARE(outline->property("headings").toList().size(), 0);
    m_settings->setOutlineShown(true);
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 2);
    QTRY_COMPARE(outline->property("current").toInt(), 0);

    // Choosing a heading takes the cursor there and scrolls it into view.
    QVERIFY(QMetaObject::invokeMethod(outline, "chosen", Q_ARG(int, 1)));
    QTRY_COMPARE(body->property("cursorPosition").toInt(), int(text.indexOf(u"## Later"_s)));
    QCOMPARE(outline->property("current").toInt(), 1);
    QVERIFY(find(u"scroll"_s)->property("contentY").toReal() > 0);

    // Too narrow a window keeps the room for the note: the outline lies over its edge.
    m_window->resize(600, 700);
    qobject_cast<QQuickItem *>(m_editor.get())->setSize(m_window->size());
    QTRY_VERIFY(outline->property("floating").toBool());
    QVERIFY(outline->isVisible());
    QQuickItem *backdrop = find(u"outlineBackdrop"_s);
    QVERIFY(backdrop && backdrop->isVisible());
    QCOMPARE(find(u"scroll"_s)->width(), m_window->width());
    // The word count under the note keeps its width too.
    QCOMPARE(find(u"wordCount"_s)->width(), m_window->width());
    // Choosing a heading there puts it away, as does a click on the note beside it.
    QVERIFY(QMetaObject::invokeMethod(outline, "chosen", Q_ARG(int, 0)));
    QTRY_VERIFY(!outline->isVisible());
    QVERIFY(!m_settings->outlineShown());
    QVERIFY(body->hasActiveFocus());
    // So does Ctrl+Shift+O putting it away.
    m_settings->setOutlineShown(true);
    QTRY_VERIFY(outline->hasActiveFocus());
    m_settings->setOutlineShown(false);
    QTRY_VERIFY(body->hasActiveFocus());
    QVERIFY(!backdrop->isVisible());
    m_settings->setOutlineShown(true);
    QTRY_VERIFY(backdrop->isVisible());
    QTest::mouseClick(
        m_window.get(), Qt::LeftButton, {},
        backdrop->mapToScene({backdrop->width() / 2, backdrop->height() / 2}).toPoint());
    QTRY_VERIFY(!outline->isVisible());
    QVERIFY(body->hasActiveFocus());

    // Opened over the note it has the keys, and Escape puts it away, back in the note.
    m_settings->setOutlineShown(true);
    QTRY_VERIFY(outline->hasActiveFocus());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!outline->isVisible());
    QVERIFY(!m_settings->outlineShown());
    QVERIFY(body->hasActiveFocus());
}

void TestNoteEditor::aTagLinkOpensTheTagsView()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(QMetaObject::invokeMethod(m_editor.get(), "openLink",
                                      Q_ARG(QVariant, u"jot-tag:cast%2Flead"_s)));
    QCOMPARE(m_vault->shownTag(), u"cast/lead"_s);
    m_vault->setShownTag({});
}

void TestNoteEditor::showsTabsOverTheNote()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(m_vault->setNotebookEmoji(u"Recipes"_s, u"🥞"_s));
    QQuickItem *tabs = find(u"noteTabs"_s);
    QVERIFY(tabs);
    // One note needs no tabs.
    QVERIFY(!tabs->isVisible());
    m_vault->openInNewTab(u"Recipes/Pancakes.md"_s);
    QTRY_VERIFY(tabs->isVisible());

    const auto tabAt = [tabs](int index) -> QQuickItem * {
        QQuickItem *found = nullptr;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (!found && item->objectName() == u"tab"_s && item->property("index") == index)
                found = item;
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(tabs);
        return found;
    };
    QTRY_VERIFY(tabAt(0));
    // A note in a notebook with an emoji shows it before its title; one at the top shows none.
    QCOMPARE(find(u"tabEmoji"_s, tabAt(1))->property("text").toString(), u"🥞"_s);
    // One in a notebook with none of its own shows the nearest one's above it.
    QCOMPARE(m_vault->notebookEmojiFor(u"Recipes/Baking/Rye.md"_s), u"🥞"_s);
    QCOMPARE(m_vault->notebookEmojiFor(u"Welcome.md"_s), QString());
    QVERIFY(!find(u"tabEmoji"_s, tabAt(0))->isVisible());
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      tabAt(0)->mapToScene({20, tabAt(0)->height() / 2}).toPoint());
    QTRY_COMPARE(m_vault->current(), u"Welcome.md"_s);

    // Its X closes it, leaving one note and no tabs.
    QQuickItem *close = find(u"closeTab"_s, tabAt(1));
    QVERIFY(close);
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      close->mapToScene({close->width() / 2, close->height() / 2}).toPoint());
    QTRY_COMPARE(m_vault->tabs(), QStringList{u"Welcome.md"_s});
    QTRY_VERIFY(!tabs->isVisible());
}

void TestNoteEditor::recordsUnderAMicrophone()
{
    // The record button shows a microphone, drawn rather than spelled out.
    QQuickItem *record = find(u"recordButton"_s);
    QVERIFY(record);
    QCOMPARE(record->property("glyph").toString(), u"mic"_s);
    QCOMPARE(record->property("label").toString(), QString());
    const std::function<bool(QQuickItem *)> drawn = [&drawn](QQuickItem *at) {
        for (QQuickItem *child : at->childItems()) {
            if (QString::fromLatin1(child->metaObject()->className()).contains(u"Canvas"_s) &&
                child->isVisible() && child->width() > 0)
                return true;
            if (drawn(child))
                return true;
        }
        return false;
    };
    QTRY_VERIFY(drawn(record));
}

void TestNoteEditor::keepsDeleteAwayFromTheTitle()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Crossings.md"_s, u"Text.\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Crossings.md"_s), 3000);
    m_vault->setCurrent(u"Crossings.md"_s);
    QQuickItem *title = find(u"title"_s);
    QQuickItem *trash = find(u"trash"_s);
    QVERIFY(title && trash);
    QTRY_COMPARE(title->property("text").toString(), u"Crossings"_s);
    const qreal line = QFontMetricsF(title->property("font").value<QFont>()).height();
    auto *editor = qobject_cast<QQuickItem *>(m_editor.get());

    // Delete is in the bar above the note, so the title has the whole line, even narrow.
    for (const int width : {240, 900}) {
        editor->setWidth(width);
        QTRY_VERIFY(trash->isVisible());
        QTRY_VERIFY(trash->mapToScene({0, trash->height()}).y() <= title->mapToScene({0, 0}).y());
        QTRY_VERIFY2(title->property("contentHeight").toReal() < 1.5 * line,
                     qPrintable(QString::number(title->property("contentHeight").toReal())));
    }
    // The mode switch is above the formatting, and stays where it is as the mode changes; Read
    // shows it alone, with Delete and nothing to format.
    QQuickItem *modes = find(u"modes"_s);
    QTRY_VERIFY(find(u"formatButtons"_s)->isVisible());
    const QPointF where = modes->mapToScene({0, 0});
    QVERIFY(where.y() < find(u"formatButtons"_s)->mapToScene({0, 0}).y());
    m_settings->setSourceMode(true);
    QTRY_COMPARE(modes->mapToScene({0, 0}), where);
    m_settings->setSourceMode(false);
    m_settings->setReadMode(true);
    QTRY_VERIFY(!find(u"formatButtons"_s)->isVisible());
    QVERIFY(modes->isVisible());
    QVERIFY(trash->isVisible());
    QCOMPARE(modes->mapToScene({0, 0}), where);
    m_settings->setReadMode(false);
    QTRY_VERIFY(find(u"formatButtons"_s)->isVisible());

    // The trash icon asks in the trash dialog first.
    auto *confirm = m_editor->findChild<QObject *>(u"trashConfirm"_s);
    QMetaObject::invokeMethod(trash, "clicked");
    QTRY_VERIFY(confirm->property("opened").toBool());
    QCOMPARE(confirm->property("path").toString(), u"Crossings.md"_s);
    QVERIFY(QFileInfo::exists(m_root + u"/Crossings.md"_s));
    QMetaObject::invokeMethod(confirm, "close");
}

void TestNoteEditor::foldsFormattingThatDoesNotFitIntoAMenu()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *buttons = find(u"formatButtons"_s);
    QQuickItem *more = find(u"formatMore"_s);
    QVERIFY(buttons && more);
    const auto shown = [buttons] {
        return std::ranges::count_if(buttons->childItems(),
                                     [](QQuickItem *item) { return item->isVisible(); });
    };
    // With room, every button shows and there is nothing more.
    QTRY_COMPARE(shown(), buttons->childItems().size());
    QVERIFY(!more->isVisible());

    // Narrow, those that do not fit go into the more menu, on the same line as the rest.
    auto *editor = qobject_cast<QQuickItem *>(m_editor.get());
    editor->setWidth(400);
    QTRY_VERIFY(more->isVisible());
    QVERIFY(shown() < buttons->childItems().size());
    QCOMPARE(more->mapToScene({0, 0}).y(), buttons->mapToScene({0, 0}).y());
    QObject *bar = buttons->parentItem();
    const QVariantList overflow = bar->property("overflow").toList();
    QVERIFY(!overflow.isEmpty());
    QCOMPARE(overflow.last().toMap().value(u"format"_s).toString(), u"record"_s);
    // What it offers formats as its button does.
    QSignalSpy asked(bar, SIGNAL(formatRequested(QString)));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      more->mapToScene({more->width() / 2, more->height() / 2}).toPoint());
    QQuickItem *entry = nullptr;
    const QString codeBlock = u"Code block"_s;
    QTRY_VERIFY([&] {
        const std::function<QQuickItem *(QQuickItem *)> look = [&](QQuickItem *at) -> QQuickItem * {
            for (QQuickItem *child : at->childItems()) {
                if (child->isVisible() && child->property("text").toString() == codeBlock &&
                    child->inherits("QQuickAbstractButton"))
                    return child;
                if (QQuickItem *found = look(child))
                    return found;
            }
            return nullptr;
        };
        entry = look(m_window->contentItem());
        return entry != nullptr;
    }());
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      entry->mapToScene({entry->width() / 2, entry->height() / 2}).toPoint());
    QTRY_COMPARE(asked.size(), 1);
    QCOMPARE(asked.first().first().toString(), u"codeblock"_s);
    editor->setWidth(900);
}

void TestNoteEditor::countsTheNotesWords()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *count = find(u"wordCount"_s);
    QVERIFY(count);
    QVERIFY(count->isVisible());
    body->forceActiveFocus();
    body->setProperty("text", u"---\ntarget: 8\n---\nOne two three four\n"_s);
    QTRY_VERIFY(
        count->property("text").toString().startsWith(u"4 words, 18 characters, 50% of 8"_s));
    // What is picked is counted against the whole.
    QVERIFY(QMetaObject::invokeMethod(body, "select", Q_ARG(int, 19), Q_ARG(int, 26)));
    QTRY_VERIFY(count->property("text").toString().startsWith(u"2 of 4 words"_s));

    // In a notebook with a target, its words so far, this note's as it is now among them, and
    // with a deadline ten days away, counting today, the words a day still needed.
    QString error;
    QVERIFY(QDir(m_root).mkpath(u"Novel"_s));
    QVERIFY(notefile::write(m_root + u"/Novel/Ch 1.md"_s, u"One two three.\n"_s, &error));
    QVERIFY(notefile::write(m_root + u"/Novel/Ch 2.md"_s, u"Four five six seven.\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Novel/Ch 2.md"_s), 3000);
    const QDate due = QDate::currentDate().addDays(9);
    QVERIFY(m_vault->setNotebookTarget(u"Novel"_s, 107, due.toString(Qt::ISODate)));
    m_vault->setCurrent(u"Novel/Ch 2.md"_s);
    QTRY_VERIFY2(
        count->property("text").toString().contains(
            u"Novel: 7 of 107, 10 a day to make %1"_s.arg(QLocale().toString(due, u"MMM d"_s))),
        qPrintable(count->property("text").toString()));
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    for (const char key : QByteArrayView("Eight "))
        QTest::keyClick(m_window.get(), key);
    QTRY_VERIFY2(count->property("text").toString().contains(u"Novel: 8 of 107"_s),
                 qPrintable(count->property("text").toString()));
}

void TestNoteEditor::fadesAllButTheParagraphInFocusMode()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTextDocument *doc =
        body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    const QColor faint = greylock::ui::Theme::instance()->textFaint();
    // Whether every letter of the block holding `text` is drawn faint.
    const auto faded = [&](const QString &text) {
        const QTextBlock block = doc->findBlock(int(doc->toPlainText().indexOf(text)));
        const QList<QTextLayout::FormatRange> formats = block.layout()->formats();
        return !formats.isEmpty() && std::ranges::all_of(formats, [&](const auto &range) {
            const QColor color = range.format.foreground().color();
            return color == faint || color.alpha() == 0;
        });
    };
    body->forceActiveFocus();
    body->setProperty("text", u"First part\nstill first\n\nSecond part\n"_s);
    body->setProperty("cursorPosition", 3);
    m_settings->setFocusMode(true);
    QTRY_VERIFY(faded(u"Second"_s));
    QVERIFY(!faded(u"First"_s));
    QVERIFY(!faded(u"still"_s));

    body->setProperty("cursorPosition",
                      int(body->property("text").toString().indexOf(u"Second"_s)));
    QTRY_VERIFY(faded(u"First"_s));
    QVERIFY(!faded(u"Second"_s));

    // Typing on the blank line joins the paragraphs, all of it lit.
    body->setProperty("cursorPosition",
                      int(body->property("text").toString().indexOf(u"\n\nSecond"_s)) + 1);
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QTRY_VERIFY(!faded(u"First"_s));
    QVERIFY(!faded(u"Second"_s));

    // Out of the editor, nothing is faded.
    body->setProperty("text", u"One\n\nTwo\n"_s);
    body->setProperty("cursorPosition", 0);
    QTRY_VERIFY(faded(u"Two"_s));
    find(u"title"_s)->forceActiveFocus();
    QTRY_VERIFY(!faded(u"Two"_s));

    body->forceActiveFocus();
    QTRY_VERIFY(faded(u"Two"_s));
    m_settings->setFocusMode(false);
    QTRY_VERIFY(!faded(u"Two"_s));
}

void TestNoteEditor::keepsTheLineInTheMiddleForTypewriterScrolling()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *scroll = find(u"scroll"_s);
    QString text;
    for (int i = 0; i < 120; ++i)
        text += u"Line %1\n"_s.arg(i);
    body->forceActiveFocus();
    body->setProperty("text", text);
    m_settings->setTypewriter(true);
    const auto middleOf = [&](int line) {
        const int position = int(text.indexOf(u"Line %1\n"_s.arg(line)));
        body->setProperty("cursorPosition", position);
        QRectF rect;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, rect),
                                  Q_ARG(int, position));
        return body->mapToItem(scroll, rect.center()).y();
    };
    // A line near the middle of the note sits in the middle of the view.
    int line = 60;
    QTRY_VERIFY(std::abs(middleOf(line) - scroll->height() / 2) < 4);
    // The last line too, as there is room under it.
    line = 119;
    QTRY_VERIFY(std::abs(middleOf(line) - scroll->height() / 2) < 4);
}

void TestNoteEditor::showsOnlyTheNoteWhenDistractionFree()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->openInNewTab(u"Recipes/Pancakes.md"_s);
    QTRY_VERIFY(find(u"formatBar"_s)->isVisible());
    QVERIFY(find(u"noteTabs"_s)->isVisible());
    m_editor->setProperty("distractionFree", true);
    QVERIFY(!find(u"formatBar"_s)->isVisible());
    QVERIFY(!find(u"noteTabs"_s)->isVisible());
    QVERIFY(find(u"body"_s)->isVisible());
}

void TestNoteEditor::showsCriticCommentsInTheMargin()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const auto notes = [this] {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == u"marginNote"_s && item->isVisible())
                found.append(item);
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(qobject_cast<QQuickItem *>(m_editor.get()));
        return found;
    };
    const QString text = u"First line\n\nA claim{>>Source?<<} here.\n\nMore {++added++}.\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 2);
    QTRY_COMPARE(notes().size(), 1);
    QVERIFY(styler->property("foldComments").toBool());
    QCOMPARE(notes().first()->property("modelData").toMap().value(u"text"_s).toString(),
             u"Source?"_s);
    // The note sits beside its line, right of the text.
    QVERIFY(notes().first()->mapToItem(body, {0, 0}).x() > body->width());

    // Clicking it takes the cursor into the comment, to edit.
    QQuickItem *note = notes().first();
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      note->mapToScene({note->width() / 2, note->height() / 2}).toPoint());
    QTRY_COMPARE(body->property("cursorPosition").toInt(), int(text.indexOf(u"Source"_s)));

    // In code, the marks are text: no note, nothing folded. Code in a comment stays in its note.
    body->setProperty("text", text + u"`{>>not a note<<} {--kept--}` {>>use `f()` here<<}\n"_s);
    body->setProperty("cursorPosition", 2);
    QTest::qWait(100);
    QTRY_COMPARE(notes().size(), 2);
    QCOMPARE(styler->property("comments").toList().size(), 2);
    QCOMPARE(styler->property("comments").toList().last().toMap().value(u"text"_s).toString(),
             u"use `f()` here"_s);

    // Without room beside the note, comments stay in the text.
    m_window->resize(560, 700);
    qobject_cast<QQuickItem *>(m_editor.get())->setSize(m_window->size());
    QTRY_VERIFY(!styler->property("foldComments").toBool());
    QTRY_COMPARE(notes().size(), 0);
}

void TestNoteEditor::underlinesMisspelledWords()
{
    if (!Sonnet::Speller(u"en_US"_s).isValid() ||
        !Sonnet::Speller().availableLanguages().contains(u"en_US"_s))
        QSKIP("No English dictionary to check with");
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const QString text =
        u"---\nlang: en_US\n---\nRecieve **ferrie** crossed `wrnog` [boat](Qwzx.md) #qwzx\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 0);
    const auto wrong = [&](const QString &word) {
        QVariantMap found;
        QMetaObject::invokeMethod(styler, "misspelledAt", Q_RETURN_ARG(QVariantMap, found),
                                  Q_ARG(int, int(text.indexOf(word)) + 1));
        return found;
    };
    QTRY_COMPARE(wrong(u"Recieve"_s).value(u"word"_s).toString(), u"Recieve"_s);
    QVERIFY(wrong(u"Recieve"_s).value(u"suggestions"_s).toStringList().contains(u"Receive"_s));
    // Bold is still prose; code, links and tags are not.
    QCOMPARE(wrong(u"ferrie"_s).value(u"word"_s).toString(), u"ferrie"_s);
    QVERIFY(wrong(u"wrnog"_s).isEmpty());
    QVERIFY(wrong(u"Qwzx"_s).isEmpty());
    QVERIFY(wrong(u"qwzx\n"_s).isEmpty());
    QVERIFY(wrong(u"crossed"_s).isEmpty());

    // A closing quote is not part of the word.
    QCOMPARE(wrong(u"Recieve"_s).value(u"end"_s).toInt(), int(text.indexOf(u"Recieve"_s)) + 7);
    body->setProperty("text", text + u"Say 'wrnoger' twice\n"_s);
    QVariantMap quoted;
    QTRY_VERIFY([&] {
        QMetaObject::invokeMethod(styler, "misspelledAt", Q_RETURN_ARG(QVariantMap, quoted),
                                  Q_ARG(int, int(text.size() + 12)));
        return !quoted.isEmpty();
    }());
    QCOMPARE(quoted.value(u"word"_s).toString(), u"wrnoger"_s);
    body->setProperty("text", text);

    // Ignored for now, it is no longer marked.
    QVERIFY(QMetaObject::invokeMethod(styler, "acceptWord", Q_ARG(QString, u"Recieve"_s),
                                      Q_ARG(bool, true)));
    QTRY_VERIFY(wrong(u"Recieve"_s).isEmpty());

    m_settings->setSpellcheck(false);
    QTRY_VERIFY(wrong(u"ferrie"_s).isEmpty());
}

void TestNoteEditor::playsVideosWhereTheyAreEmbedded()
{
    QVERIFY(Vault::isVideoFile(u"a/Ferry.MP4"_s));
    QVERIFY(Vault::isVideoFile(u"clip.webm"_s));
    QVERIFY(!Vault::isVideoFile(u"clip.mp4/notes"_s));
    QVERIFY(!Vault::isVideoFile(u"Take 1.wav"_s));
    // Attached, a video is embedded, to play there.
    QFile clip(m_dir->filePath(u"clip.mp4"_s));
    QVERIFY(clip.open(QIODevice::WriteOnly));
    clip.write(QByteArray(64, '\0'));
    clip.close();
    m_vault->setCurrent(u"Welcome.md"_s);
    QCOMPARE(m_vault->attachFiles({QUrl::fromLocalFile(clip.fileName())}),
             u"![](Welcome.assets/clip.mp4)"_s);
    QQuickItem *body = find(u"body"_s);
    const QString text = u"Before\n\n![](Welcome.assets/clip.mp4)\n\nAfter\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 1);
    const auto players = [this](const QString &name) {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == name)
                found.append(item);
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(qobject_cast<QQuickItem *>(m_editor.get()));
        return found;
    };
    // A player at the picture's width, never playing by itself.
    QTRY_COMPARE(players(u"videoPlayer"_s).size(), 1);
    QQuickItem *player = players(u"videoPlayer"_s).first();
    QTRY_VERIFY2(player->width() > 0 && player->height() > player->width() * 9 / 16,
                 qPrintable(u"%1x%2"_s.arg(player->width()).arg(player->height())));
    QVERIFY(!player->property("playing").toBool());
    QVERIFY(player->property("source").toUrl().toLocalFile().endsWith(u"/clip.mp4"_s));
    // In source mode the link shows as written, as a sound's does.
    m_settings->setSourceMode(true);
    QTRY_COMPARE(players(u"videoPlayer"_s).size(), 0);
    m_settings->setSourceMode(false);
    QTRY_COMPARE(players(u"videoPlayer"_s).size(), 1);

    // Read, it plays in place too.
    m_settings->setReadMode(true);
    QTRY_VERIFY(find(u"reader"_s)->isVisible());
    QTRY_COMPARE(players(u"readVideoPlayer"_s).size(), 1);
    QVERIFY(players(u"readAudioPlayer"_s).isEmpty());
    m_settings->setReadMode(false);
}

void TestNoteEditor::showsWebVideosAsCardsToPlay()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"Before\n\n![](https://youtu.be/dQw4w9WgXcQ?t=30)\n\n"
                              u"![](https://example.com/clip.mp4)\n\nAfter\n"_s);
    body->setProperty("cursorPosition", 1);
    const auto cards = [this](const QString &name) {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == name && item->isVisible())
                found.append(item);
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(qobject_cast<QQuickItem *>(m_editor.get()));
        return found;
    };
    // A YouTube link gets a card at a 16:9 picture's size, naming the site, and nothing else
    // becomes one.
    QTRY_COMPARE(cards(u"webVideo"_s).size(), 1);
    QQuickItem *card = cards(u"webVideo"_s).first();
    QTRY_VERIFY2(card->width() > 0 && qAbs(card->height() - card->width() * 9 / 16) <= 1,
                 qPrintable(u"%1x%2"_s.arg(card->width()).arg(card->height())));
    QCOMPARE(card->property("site").toString(), u"YouTube"_s);
    QCOMPARE(card->property("embed").toUrl(),
             QUrl(u"https://www.youtube-nocookie.com/embed/dQw4w9WgXcQ?start=30"_s));
    // Moving along its line shows the link, to be edited; in source mode, as written.
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(u"Before\n\n"_s.size()));
    QTest::keyClick(m_window.get(), Qt::Key_Right);
    QTRY_COMPARE(cards(u"webVideo"_s).size(), 0);
    body->setProperty("cursorPosition", 1);
    QTRY_COMPARE(cards(u"webVideo"_s).size(), 1);
    m_settings->setSourceMode(true);
    QTRY_COMPARE(cards(u"webVideo"_s).size(), 0);
    m_settings->setSourceMode(false);

    // Read, it is a card too.
    m_settings->setReadMode(true);
    QTRY_VERIFY(find(u"reader"_s)->isVisible());
    QTRY_COMPARE(cards(u"readWebVideo"_s).size(), 1);
    QCOMPARE(cards(u"readWebVideo"_s).first()->property("site").toString(), u"YouTube"_s);
    QVERIFY(cards(u"readAudioPlayer"_s).isEmpty());
    m_settings->setReadMode(false);
}

void TestNoteEditor::playsSoundsWhereTheyAreEmbedded()
{
    // A recording attached to the note is embedded, to play there.
    QFile sound(m_dir->filePath(u"Take 1.wav"_s));
    QVERIFY(sound.open(QIODevice::WriteOnly));
    sound.write(QByteArray("RIFF") + QByteArray(40, '\0'));
    sound.close();
    m_vault->setCurrent(u"Welcome.md"_s);
    const QString markdown = m_vault->attachFiles({QUrl::fromLocalFile(sound.fileName())});
    QCOMPARE(markdown, u"![](Welcome.assets/Take%201.wav)"_s);

    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const QString text = u"Before\n\n"_s + markdown + u"\n\nAfter\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", 1);
    const auto players = [this] {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == u"audioPlayer"_s)
                found.append(item);
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(qobject_cast<QQuickItem *>(m_editor.get()));
        return found;
    };
    QTRY_COMPARE(players().size(), 1);
    QVERIFY(styler->property("images").toList().first().toMap().value(u"audio"_s).toBool());
    QVERIFY(players().first()->height() > 20);
    // Typing elsewhere keeps the same player, so one playing plays on.
    QPointer<QQuickItem> player = players().first();
    body->setProperty("cursorPosition", 3);
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QTest::qWait(100);
    QVERIFY(player);
    QCOMPARE(players().first(), player.data());
    // Moving along its line shows the link again, to edit.
    body->setProperty("cursorPosition", int(text.indexOf(u"Welcome.assets"_s)));
    QTest::keyClick(m_window.get(), Qt::Key_Right);
    QTRY_COMPARE(players().size(), 0);

    // Read, it plays in place too, between the lines around it; a sound only linked to, or
    // sharing its line, stays a link.
    body->setProperty(
        "text", text + u"\nHear [it](Welcome.assets/Take%201.wav) and "
                       u"![](Welcome.assets/Take%201.wav)\n\n- ![](Welcome.assets/Take%201.wav)\n"
                       u"\n| A |\n|---|\n| ![](Welcome.assets/Take%201.wav) |\n"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    const auto readPlayers = [this] {
        QList<QQuickItem *> found;
        const std::function<void(QQuickItem *)> look = [&](QQuickItem *item) {
            if (item->objectName() == u"readAudioPlayer"_s)
                found.append(item);
            for (QQuickItem *child : item->childItems())
                look(child);
        };
        look(qobject_cast<QQuickItem *>(m_editor.get()));
        return found;
    };
    // In a list it sits past the bullet; in a table cell, with no room for it, it stays a link.
    QTRY_COMPARE(readPlayers().size(), 2);
    QQuickItem *played = readPlayers().first();
    QTRY_VERIFY(readPlayers().last()->x() > played->x());
    QVERIFY(played->property("source").toUrl().toLocalFile().endsWith(u"/Take 1.wav"_s));
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    const auto top = [&](const QString &words) {
        QRectF line;
        QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, line),
                                  Q_ARG(int, int(doc->toPlainText().indexOf(words))));
        return line.y();
    };
    QTRY_VERIFY(played->y() > top(u"Before"_s) &&
                played->y() + played->height() <= top(u"After"_s));
    m_settings->setReadMode(false);
}

void TestNoteEditor::drawsMath()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const auto drawn = [styler](bool inLine) {
        QVariantList found;
        for (const QVariant &each : styler->property("images").toList()) {
            if (each.toMap().value(u"inline"_s).toBool() == inLine &&
                each.toMap().value(u"math"_s).toBool())
                found.append(each);
        }
        return found;
    };
    const QString text =
        u"Einstein: $E = mc^2$ costs $5 and $10.\n\n$$\n\\int_0^1 x\\,dx\n$$\n\nend\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.size()) - 1);
    // One formula in the line, prices left alone, and the display math drawn on its first line.
    QTRY_COMPARE(drawn(true).size(), 1);
    QCOMPARE(drawn(true).first().toMap().value(u"position"_s).toInt(), int(text.indexOf(u"$E"_s)));
    QTRY_COMPARE(drawn(false).size(), 1);
    QCOMPARE(drawn(false).first().toMap().value(u"position"_s).toInt(), int(text.indexOf(u"$$"_s)));
    QVERIFY(drawn(false).first().toMap().value(u"height"_s).toInt() > 20);
    // Each drawn at the screen's ratio and a whole size at it, so shown pixel for pixel.
    for (const QVariant &each : drawn(true) + drawn(false)) {
        const QVariantMap math = each.toMap();
        const qreal ratio = math.value(u"ratio"_s).toReal();
        QCOMPARE(ratio, m_window->effectiveDevicePixelRatio());
        const QImage image(math.value(u"source"_s).toUrl().toLocalFile());
        QCOMPARE(image.width(), qRound(math.value(u"width"_s).toInt() * ratio));
        QCOMPARE(image.height(), qRound(math.value(u"height"_s).toInt() * ratio));
    }
    // Moved to a screen of another ratio, the math is drawn again for it and placed on its
    // pixels.
    const qreal screen = styler->property("pixelRatio").toReal();
    QVERIFY(styler->setProperty("pixelRatio", 1.5));
    const auto restore =
        qScopeGuard([styler, screen] { styler->setProperty("pixelRatio", screen); });
    QTRY_COMPARE(drawn(true).first().toMap().value(u"ratio"_s).toReal(), 1.5);
    qreal placed = 0;
    QVERIFY(QMetaObject::invokeMethod(styler, "onPixel", Q_RETURN_ARG(qreal, placed),
                                      Q_ARG(qreal, 10.4)));
    QCOMPARE(placed, 32 / 3.0);

    // Where the cursor is, the TeX shows to edit.
    body->setProperty("cursorPosition", int(text.indexOf(u"int_0"_s)));
    QTRY_COMPARE(drawn(false).size(), 0);
    body->setProperty("cursorPosition", int(text.indexOf(u"mc^2"_s)));
    QTRY_COMPARE(drawn(true).size(), 0);
}

void TestNoteEditor::readsMathAtHalfItsDrawnSize()
{
    // A picture of the note's own named @2x keeps its size, though it has no words; drawn
    // math is shown at half.
    QString error;
    QVERIFY(QDir(m_root).mkpath(u"Shots.assets"_s));
    QVERIFY(QImage(40, 20, QImage::Format_RGB32).save(m_root + u"/Shots.assets/shot@2x.png"_s));
    QVERIFY(notefile::write(m_root + u"/Shots.md"_s, u"![](Shots.assets/shot@2x.png) and $x$\n"_s,
                            &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Shots.md"_s), 3000);
    m_vault->setCurrent(u"Shots.md"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    const auto widths = [doc] {
        QList<int> found;
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                if (it.fragment().charFormat().isImageFormat())
                    found << int(it.fragment().charFormat().toImageFormat().width());
            }
        }
        return found;
    };
    QTRY_COMPARE(widths().size(), 2);
    QCOMPARE(widths().first(), 40);
    QVERIFY(widths().last() > 0 && widths().last() < 20);
    m_settings->setReadMode(false);
}

void TestNoteEditor::readsEachMathOnce()
{
    // TeX with a backslash, or marks Markdown reads as emphasis, is drawn once, not once for
    // each piece of its words.
    QString error;
    QVERIFY(notefile::write(m_root + u"/Prices.md"_s,
                            u"It cost $\\$3,000$, or $\\pi r^2$, or $a_1 * b_2$.\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Prices.md"_s), 3000);
    m_vault->setCurrent(u"Prices.md"_s);
    m_settings->setReadMode(true);
    const auto off = qScopeGuard([this] { m_settings->setReadMode(false); });
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    const auto pictures = [doc] {
        int found = 0;
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it)
                found += it.fragment().charFormat().isImageFormat() ? it.fragment().length() : 0;
        }
        return found;
    };
    QTRY_COMPARE(pictures(), 3);
}

void TestNoteEditor::keepsTheTopLineAcrossModes()
{
    QString text = u"---\ntype: Character\n---\n# Lines\n\n"_s;
    for (int i = 1; i <= 120; ++i)
        text += u"Paragraph %1 has a few words in it.\n\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Modes.md"_s, text, &error));
    m_vault->setCurrent(u"Modes.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    QQuickItem *scroll = find(u"scroll"_s);
    QQuickItem *reader = find(u"reader"_s);
    const auto modes = qScopeGuard([this] {
        m_settings->setReadMode(false);
        m_settings->setSourceMode(false);
    });
    // The words of the line at the top of the view, in whichever is shown.
    const auto topWords = [&]() -> QString {
        const bool reading = m_settings->readMode();
        QQuickItem *view = reading ? reader : body;
        const QPointF top = scroll->mapToItem(view, QPointF(0, 1));
        int position = 0;
        QMetaObject::invokeMethod(view, "positionAt", Q_RETURN_ARG(int, position),
                                  Q_ARG(qreal, view->property("leftPadding").toReal() + 1),
                                  Q_ARG(qreal, std::max<qreal>(top.y(), 0) + 1));
        auto *doc = view->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        return doc->findBlock(position).text().left(13);
    };
    // A paragraph put at the top, in Styled.
    const auto scrollTo = [&](const QString &words) {
        QRectF place;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, int(text.indexOf(words))));
        scroll->setProperty("contentY", scroll->property("contentY").toReal() +
                                            body->mapToItem(scroll, place.topLeft()).y());
    };
    scrollTo(u"Paragraph 60 "_s);
    QTRY_COMPARE(topWords(), u"Paragraph 60 "_s);

    // Source, then Read, then back to Styled, each keeps it at the top.
    m_settings->setSourceMode(true);
    QTRY_COMPARE(topWords(), u"Paragraph 60 "_s);
    m_settings->setSourceMode(false);
    QTRY_COMPARE(topWords(), u"Paragraph 60 "_s);
    m_settings->setReadMode(true);
    QTRY_VERIFY(reader->isVisible());
    QTRY_COMPARE(topWords(), u"Paragraph 60 "_s);
    m_settings->setReadMode(false);
    QTRY_COMPARE(topWords(), u"Paragraph 60 "_s);

    // Leaving Read from a data file, then switching in the note, keeps the note's own line,
    // not the one Read last had.
    m_settings->setReadMode(true);
    QTRY_COMPARE(topWords(), u"Paragraph 60 "_s);
    QFile data(m_root + u"/modes.json"_s);
    QVERIFY(data.open(QIODevice::WriteOnly));
    data.write("[{\"name\": \"Mara\"}]\n");
    data.close();
    m_vault->setCurrent(u"modes.json"_s);
    m_settings->setReadMode(false);
    m_vault->setCurrent(u"Modes.md"_s);
    QTRY_COMPARE(body->property("text").toString(), text);
    QTRY_VERIFY(body->isVisible());
    scrollTo(u"Paragraph 30 "_s);
    QTRY_COMPARE(topWords(), u"Paragraph 30 "_s);
    m_settings->setSourceMode(true);
    QTRY_COMPARE(topWords(), u"Paragraph 30 "_s);
}

void TestNoteEditor::drawsDiagramsInPlaceOfTheirText()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    QVERIFY(styler);
    const auto diagrams = [styler] {
        QVariantList found;
        for (const QVariant &each : styler->property("images").toList()) {
            if (each.toMap().value(u"source"_s).toUrl().path().endsWith(u".svg"_s))
                found.append(each);
        }
        return found;
    };
    const QString text =
        u"# Plan\n\n```mermaid\nflowchart LR\n  A[Write] --> B[Read]\n```\n\nafter\n"_s;
    body->forceActiveFocus();
    body->setProperty("text", text);
    body->setProperty("cursorPosition", int(text.size()) - 2);
    QTRY_COMPARE(diagrams().size(), 1);
    const QVariantMap shown = diagrams().first().toMap();
    QCOMPARE(shown.value(u"position"_s).toInt(), int(text.indexOf(u"```"_s)));
    QVERIFY(shown.value(u"height"_s).toInt() > 20);

    // In its fence it is the text again, to edit.
    body->setProperty("cursorPosition", int(text.indexOf(u"Write"_s)));
    QTRY_COMPARE(diagrams().size(), 0);
    body->setProperty("cursorPosition", int(text.size()) - 2);
    QTRY_COMPARE(diagrams().size(), 1);

    // A diagram with a mistake in it stays as its text.
    QString wrong = text;
    wrong.replace(u"A[Write]"_s, u"A[Write"_s);
    body->setProperty("text", wrong);
    body->setProperty("cursorPosition", int(wrong.size()) - 2);
    QTRY_COMPARE(diagrams().size(), 0);
}

int TestNoteEditor::blueInk()
{
    const QImage image = m_window->grabWindow();
    int count = 0;
    for (int y = 0; y < image.height(); y += 2) {
        for (int x = 0; x < image.width(); x += 2) {
            const QColor c = image.pixelColor(x, y);
            count += c.blue() > 200 && c.red() < 140 && c.green() > 110 ? 1 : 0;
        }
    }
    return count;
}

void TestNoteEditor::switchingAwayFromAPictureLeavesNoStalePlace()
{
    // The picture's place is from The Ferry; a shorter note must not be asked for it.
    QTest::failOnWarning(QRegularExpression(u"out of range"_s));
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    QTRY_VERIFY_WITH_TIMEOUT(blueInk() > 1000, 3000);
    m_vault->setCurrent(u"Welcome.md"_s);
    QTRY_VERIFY_WITH_TIMEOUT(blueInk() < 50, 3000);
}

void TestNoteEditor::formatsAndUndoesInOneStep()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    const QString before = body->property("text").toString();
    const int word = int(before.indexOf(u"plain"_s));
    QVERIFY(word >= 0);
    QMetaObject::invokeMethod(body, "select", Q_ARG(int, word), Q_ARG(int, word + 5));

    QMetaObject::invokeMethod(m_editor.get(), "format", Q_ARG(QVariant, u"bold"_s),
                              Q_ARG(QVariant, QString()));

    QCOMPARE(body->property("text").toString().mid(word, 9), u"**plain**"_s);
    QCOMPARE(body->property("selectedText").toString(), u"plain"_s);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QString error;
    QVERIFY(notefile::read(m_root + u"/Welcome.md"_s, &error)->contains(u"**plain**"_s));

    QMetaObject::invokeMethod(body, "undo");
    QCOMPARE(body->property("text").toString(), before);
}

void TestNoteEditor::formatsFromTheKeyboard()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    const QString before = body->property("text").toString();
    const int word = int(before.indexOf(u"plain"_s));
    body->setProperty("cursorPosition", word + 1);

    QTest::keyClick(m_window.get(), Qt::Key_I, Qt::ControlModifier);
    QCOMPARE(body->property("text").toString().mid(word, 7), u"*plain*"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return, Qt::ControlModifier);
    QVERIFY(body->property("text").toString().contains(u"- [ ] "_s));
}

void TestNoteEditor::setsAToDosDayAndRepeat()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"# Chores\n- [ ] water the plants every week\nsweep\n"_s);
    const auto text = [body] { return body->property("text").toString(); };
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    const auto schedule = [this] {
        QTest::keyClick(m_window.get(), Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
    };

    // Words that say when become the markers, in one step to undo.
    body->setProperty("cursorPosition", 12);
    schedule();
    QCOMPARE(text(), u"# Chores\n- [ ] water the plants @weekly @due %1\nsweep\n"_s.arg(today));
    QMetaObject::invokeMethod(body, "undo");
    QCOMPARE(text(), u"# Chores\n- [ ] water the plants every week\nsweep\n"_s);

    // A line that is no to-do becomes one, and with nothing said, the popup asks when.
    const qsizetype sweep = text().indexOf(u"sweep"_s);
    body->setProperty("cursorPosition", int(sweep) + 2);
    schedule();
    QVERIFY(text().contains(u"- [ ] sweep\n"_s));
    auto *popup = m_editor->findChild<QObject *>(u"scheduleInput"_s);
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("activeFocus").toBool());
    for (const QChar c : u"2026-12-24 every year"_s)
        QTest::keyClick(m_window.get(), c.toLatin1());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(text().contains(u"- [ ] sweep @yearly @due 2026-12-24\n"_s));

    // Asked again, it offers what is there; emptied, it takes the day and repeat away.
    body->setProperty("cursorPosition", int(text().indexOf(u"sweep"_s)) + 2);
    schedule();
    QTRY_VERIFY(popup->property("activeFocus").toBool());
    QCOMPARE(popup->property("text").toString(), u"2026-12-24 every year"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(text().contains(u"- [ ] sweep\n"_s));

    // A to-do of nothing but its day is cleared too.
    body->setProperty("text", u"- [ ] @due 2026-12-24"_s);
    body->setProperty("cursorPosition", 3);
    schedule();
    QTRY_VERIFY(popup->property("activeFocus").toBool());
    QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(text(), u"- [ ] "_s);
}

void TestNoteEditor::zoomsTheNote()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    const auto size = [body] { return body->property("font").value<QFont>().pixelSize(); };
    const int usual = size();
    m_settings->setNoteZoom(150);
    QTRY_COMPARE(size(), qRound(usual * 1.5));
    QTRY_VERIFY(find(u"zoomLabel"_s)->isVisible());
    m_settings->setReadMode(true);
    QTRY_COMPARE(find(u"reader"_s)->property("font").value<QFont>().pixelSize(), size());
    m_settings->setReadMode(false);
    m_settings->setNoteZoom(100);
    QTRY_COMPARE(size(), usual);
}

void TestNoteEditor::indentsWithTheChosenUnit()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    const auto text = [body] { return body->property("text").toString(); };
    const qreal tab = body->property("tabStopDistance").toReal();
    QVERIFY(tab > 0);

    // Two spaces: Tab puts them in at the cursor, Shift+Tab takes them off, and a tab shows
    // half as wide as before.
    m_settings->setIndent(u"2"_s);
    // Within a pixel, which the editor rounds to.
    QTRY_VERIFY(qAbs(body->property("tabStopDistance").toReal() - tab / 2) <= 1);
    body->setProperty("text", u"code\n- a\n- b\n1. c\n2. d"_s);
    body->setProperty("cursorPosition", 0);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(text(), u"  code\n- a\n- b\n1. c\n2. d"_s);
    QCOMPARE(body->property("cursorPosition").toInt(), 2);
    QTest::keyClick(m_window.get(), Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(text(), u"code\n- a\n- b\n1. c\n2. d"_s);

    // List items still nest under the item above, whatever the indent.
    m_settings->setIndent(u"4"_s);
    body->setProperty("cursorPosition", int(text().indexOf(u"- b"_s)));
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    body->setProperty("cursorPosition", int(text().indexOf(u"2. d"_s)));
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(text(), u"code\n- a\n  - b\n1. c\n   2. d"_s);
    m_settings->setIndent(u"tab"_s);
    QTRY_COMPARE(body->property("tabStopDistance").toReal(), tab);
}

void TestNoteEditor::indentsAndUnindentsLines()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"\tone\n\ttwo\nthree"_s);
    const auto text = [body] { return body->property("text").toString(); };

    // Shift+Tab takes an indent off the cursor's line, and keeps the keys in the note.
    body->setProperty("cursorPosition", 3);
    QTest::keyClick(m_window.get(), Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(text(), u"one\n\ttwo\nthree"_s);
    QVERIFY(body->hasActiveFocus());
    QTest::keyClick(m_window.get(), Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(text(), u"one\n\ttwo\nthree"_s);
    QVERIFY(body->hasActiveFocus());

    // Over a selection, Tab indents every line and Shift+Tab takes it off again.
    QMetaObject::invokeMethod(body, "select", Q_ARG(int, 0), Q_ARG(int, int(text().size())));
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(text(), u"\tone\n\t\ttwo\n\tthree"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Backtab, Qt::ShiftModifier);
    QTest::keyClick(m_window.get(), Qt::Key_Backtab, Qt::ShiftModifier);
    QCOMPARE(text(), u"one\ntwo\nthree"_s);

    // Vi's >> and << do the line; > and < the lines visual mode selects.
    m_settings->setViMode(true);
    body->setProperty("cursorPosition", 5);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    body->forceActiveFocus();
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1(), Qt::NoModifier);
    };
    body->setProperty("cursorPosition", 5);
    type(u">>"_s);
    QCOMPARE(text(), u"one\n\ttwo\nthree"_s);
    type(u"<<"_s);
    QCOMPARE(text(), u"one\ntwo\nthree"_s);
    body->setProperty("cursorPosition", 0);
    type(u"vj>"_s);
    QCOMPARE(text(), u"\tone\n\ttwo\nthree"_s);
    QCOMPARE(m_editor->findChild<QObject *>(u"vi"_s)->property("mode").toString(), u"normal"_s);
    m_settings->setViMode(false);
}

void TestNoteEditor::continuesAndNestsLists()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    const QString before = body->property("text").toString();
    const auto type = [this](const QString &text) {
        for (const QChar c : text)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"- eggs"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    type(u"brown"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::keyClick(m_window.get(), Qt::Key_Backtab);
    type(u"milk"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"done"_s);
    QCOMPARE(body->property("text").toString().mid(before.size()),
             u"\n- eggs\n  - brown\n- milk\ndone"_s);

    // Shift+Return is a plain line break, even in a list.
    QTest::keyClick(m_window.get(), Qt::Key_Return, Qt::ShiftModifier);
    QVERIFY(body->property("text").toString().endsWith(u"done\n"_s));
}

void TestNoteEditor::fillsInTablesWithTheKeys()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    const QString before = body->property("text").toString();
    const auto type = [this](const QString &text) {
        for (const QChar c : text)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    // The note ends in a line break, so one more leaves a blank line above the table. The
    // table button selects the first heading, so typing replaces it.
    QMetaObject::invokeMethod(m_editor.get(), "format", Q_ARG(QVariant, u"table"_s),
                              Q_ARG(QVariant, QString()));
    type(u"Name"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    type(u"Role"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    type(u"Mara"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    type(u"Captain"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"After"_s);

    QCOMPARE(body->property("text").toString().mid(before.size()),
             u"\n| Name | Role    |\n| ---- | ------- |\n| Mara | Captain |\nAfter"_s);
}

void TestNoteEditor::completesLinkTargetsFromTheKeyboard()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    const QString before = body->property("text").toString();
    const auto type = [this](const QString &text) {
        for (const QChar c : text)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    // Notes are offered for a link's target, written from the note's folder.
    type(u"See [bread](sourd"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u" and [boat](ferry"_s);
    // Escape puts the notes away, so Return breaks the line instead.
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(body->property("text").toString().mid(before.size()),
             u"See [bread](Recipes/Sourdough.md) and [boat](ferry\n"_s);

    // Ctrl+K with nothing selected offers notes too, and the one picked names the link.
    const int at = int(body->property("text").toString().size());
    body->setProperty("cursorPosition", at);
    QTest::keyClick(m_window.get(), Qt::Key_K, Qt::ControlModifier);
    type(u"pancak"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(body->property("text").toString().mid(at), u"[Pancakes](Recipes/Pancakes.md)"_s);

    // Moving into a finished link offers nothing, so Return still breaks the line.
    const int inside = int(body->property("text").toString().indexOf(u"Sourd"_s)) + 2;
    body->setProperty("cursorPosition", inside);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QVERIFY(body->property("text").toString().contains(u"Recipes/So\nurdough.md"_s));
}

void TestNoteEditor::putsInEmojiTypedAfterAColon()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    const QString before = body->property("text").toString();
    const auto type = [this](const QString &text) {
        for (const QChar c : text)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    type(u"Nice :fox"_s);
    auto *popup = m_editor->findChild<QObject *>(u"emojiPopup"_s);
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    // Escape leaves the name as typed, so Return breaks the line.
    type(u" at 10:30 :thumbs"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTest::keyClick(m_window.get(), Qt::Key_Return);

    QCOMPARE(body->property("text").toString().mid(before.size()), u"Nice 🦊 at 10:30 :thumbs\n"_s);

    // On a to-do's line, an @ offers its markers, written as they are kept.
    type(u"- [ ] water @we"_s);
    auto *markers = m_editor->findChild<QObject *>(u"markerPopup"_s);
    QVERIFY(markers);
    QTRY_VERIFY(markers->property("visible").toBool());
    QCOMPARE(markers->property("items").toList().first().toMap().value(u"text"_s).toString(),
             u"@weekly"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"@due"_s);
    QTRY_VERIFY(markers->property("visible").toBool());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(body->property("text").toString().endsWith(
        u"- [ ] water @weekly @due %1 "_s.arg(QDate::currentDate().toString(Qt::ISODate))));

    // A day said in words is written as its date once the cursor leaves the line, and a to-do
    // said done is ticked.
    // Return carries the list on, so the new to-do's box is there already.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"pay rent @done yesterday"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY2(body->property("text").toString().contains(u"- [x] pay rent @done %1\n"_s.arg(
                     QDate::currentDate().addDays(-1).toString(Qt::ISODate))),
                 qPrintable(body->property("text").toString()));

    // A to-do in a code block is an example, and stays as written.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"```"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"- [ ] call @due tomorrow"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"```"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY2(body->property("text").toString().contains(u"- [ ] call @due tomorrow\n"_s),
                 qPrintable(body->property("text").toString()));
}

void TestNoteEditor::togglesSourceMode()
{
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    find(u"body"_s)->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(blueInk() > 1000, 3000);

    // As written, the picture is its link again; Ctrl+/ again brings it back.
    QTest::keyClick(m_window.get(), Qt::Key_Slash, Qt::ControlModifier);
    QVERIFY(m_settings->sourceMode());
    QTRY_VERIFY_WITH_TIMEOUT(blueInk() < 50, 3000);
    QTest::keyClick(m_window.get(), Qt::Key_Slash, Qt::ControlModifier);
    QVERIFY(!m_settings->sourceMode());
    QTRY_VERIFY_WITH_TIMEOUT(blueInk() > 1000, 3000);

    // The format row's switch does the same, its thumb sliding under the choice.
    QQuickItem *modes = find(u"modes"_s);
    QVERIFY(modes);
    QQuickItem *thumb = find(u"thumb"_s, modes);
    // At rest under Formatted, once back from the Ctrl+/ above.
    const qreal start = greylock::ui::Theme::instance()->space1();
    QTRY_COMPARE(thumb->x(), start);
    const auto click = [this, modes](int choice) {
        QQuickItem *item = find(u"choice%1"_s.arg(choice), modes);
        QTest::mouseClick(
            m_window.get(), Qt::LeftButton, {},
            item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
        return item;
    };
    QQuickItem *source = click(1);
    QVERIFY(m_settings->sourceMode());
    QTRY_COMPARE(thumb->x(), start + source->x());
    QTRY_COMPARE(thumb->width(), source->width());
    click(0);
    QVERIFY(!m_settings->sourceMode());
    QTRY_COMPARE(thumb->x(), start);
    // Read draws the note to read, and Formatted goes back to writing.
    QQuickItem *read = click(2);
    QVERIFY(m_settings->readMode());
    QTRY_VERIFY(!find(u"body"_s)->isVisible());
    QTRY_COMPARE(thumb->x(), start + read->x());
    click(0);
    QVERIFY(!m_settings->readMode());
    QVERIFY(!m_settings->sourceMode());
    // Slimmer than the row, so it does not touch its edges.
    const int slim = AppTheme::instance()->switchHeight();
    QCOMPARE(modes->height(), qreal(slim));
    QVERIFY(find(u"formatBar"_s)->height() >= slim + 2 * greylock::ui::Theme::instance()->space2());
}

void TestNoteEditor::readsTheNoteWithLinksAndBoxesToTick()
{
    QString error;
    QVERIFY(notefile::write(
        m_root + u"/Reading.md"_s,
        u"---\ntags: [demo]\n---\n# Today\n\n- [ ] Buy rope\n- [x] Patch the hull\n- [-] \n\nSee [Mara Vey](Ashfall/Characters/Mara%20Vey.md) and #ferry.\n\n> A quote.\n\n| Crossing | Fare |\n|---|---|\n| Dawn | 2 |\n\n```\nlet fare = 2\n```\n"_s,
        &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Reading.md"_s), 3000);
    m_vault->setCurrent(u"Reading.md"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QVERIFY(reader);
    QTRY_VERIFY(reader->isVisible());
    QVERIFY(!find(u"body"_s)->isVisible());
    // Drawn, not written: no front matter, marks or brackets.
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"Buy rope"_s));
    const QString shown = doc->toPlainText();
    QVERIFY2(!shown.contains(u"tags:"_s) && !shown.contains(u"](Ashfall"_s) &&
                 !shown.contains(u"# "_s),
             qPrintable(shown));

    // A click left of the task's text ticks it in the file. The view lays itself out again as it
    // settles into the editor's place, so the click is aimed afresh until it lands.
    const auto ticked = [&] {
        return notefile::read(m_root + u"/Reading.md"_s, &error)->contains(u"- [x] Buy rope"_s);
    };
    for (int attempt = 0; attempt < 10 && !ticked(); ++attempt) {
        QRectF line;
        QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, line),
                                  Q_ARG(int, int(doc->toPlainText().indexOf(u"Buy rope"_s))));
        QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                          reader->mapToScene(QPointF(line.x() - 6, line.center().y())).toPoint());
        if (QTest::qWaitFor(ticked, 300))
            break;
    }
    QVERIFY(ticked());

    // Each box is drawn as the app's own, and a ticked one's text struck through. A click on the
    // box itself unticks it.
    const auto drawnBox = [&](const QString &text) {
        const QTextBlock block = doc->findBlock(int(doc->toPlainText().indexOf(text)));
        const QTextCharFormat first = block.begin().fragment().charFormat();
        return first.isImageFormat() ? first.toImageFormat().name() : QString();
    };
    QTRY_COMPARE(drawnBox(u"Patch the hull"_s), u"jot-task:done"_s);
    QCOMPARE(drawnBox(u"Buy rope"_s), u"jot-task:done"_s);
    const int hull = int(doc->toPlainText().indexOf(u"Patch the hull"_s));
    QTextCursor struck(doc);
    struck.setPosition(hull + 1);
    QVERIFY(struck.charFormat().fontStrikeOut());
    // An empty cancelled one beside them, drawn with no box, leaves the boxes clickable.
    // A click on the box moves it on: done to cancelled, then open again.
    const auto clickBox = [&](const QString &says) {
        const auto written = [&] {
            return notefile::read(m_root + u"/Reading.md"_s, &error)->contains(says);
        };
        for (int attempt = 0; attempt < 10 && !written(); ++attempt) {
            const int at = int(doc->toPlainText().indexOf(u"Patch the hull"_s));
            QRectF box;
            QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, box),
                                      Q_ARG(int, at - 1));
            QRectF text;
            QMetaObject::invokeMethod(reader, "positionToRectangle", Q_RETURN_ARG(QRectF, text),
                                      Q_ARG(int, at));
            QTest::mouseClick(
                m_window.get(), Qt::LeftButton, {},
                reader->mapToScene(QPointF(box.x() + (text.x() - box.x()) / 3, text.center().y()))
                    .toPoint());
            if (QTest::qWaitFor(written, 300))
                break;
        }
        return written();
    };
    QVERIFY(clickBox(u"- [-] Patch the hull @cancelled "_s));
    QTRY_COMPARE(drawnBox(u"Patch the hull"_s), u"jot-task:cancelled"_s);
    QVERIFY(!doc->findBlock(int(doc->toPlainText().indexOf(u"Patch the hull"_s)))
                 .text()
                 .contains(u"[-]"_s));
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    QVERIFY(clickBox(u"- [ ] Patch the hull\n"_s));
    QTRY_COMPARE(drawnBox(u"Patch the hull"_s), u"jot-task:open"_s);
    // Copied, the boxes leave nothing behind in the text.
    reader->forceActiveFocus();
    QMetaObject::invokeMethod(reader, "selectAll");
    QTest::keySequence(m_window.get(), QKeySequence::Copy);
    const QString copied = QGuiApplication::clipboard()->text();
    QVERIFY2(copied.contains(u"\nBuy rope"_s) && copied.contains(u"\nPatch the hull"_s),
             qPrintable(copied));
    QVERIFY(!copied.contains(QChar::ObjectReplacementCharacter));

    // Its links lead to the note, and to the tag's view.
    QMetaObject::invokeMethod(reader, "linkActivated", Q_ARG(QString, u"jot-tag:ferry"_s));
    QCOMPARE(m_vault->shownTag(), u"ferry"_s);
    m_vault->setShownTag({});
    // The link as the reader drew it, which is what a click gives.
    QString href;
    for (QTextBlock block = doc->begin(); block.isValid() && href.isEmpty(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            if (it.fragment().text().contains(u"Mara Vey"_s))
                href = it.fragment().charFormat().anchorHref();
        }
    }
    QVERIFY2(href.contains(u"Mara"_s), qPrintable(href));
    QMetaObject::invokeMethod(reader, "linkActivated", Q_ARG(QString, href));
    QCOMPARE(m_vault->current(), u"Ashfall/Characters/Mara Vey.md"_s);
    // Ctrl+/ there goes back to writing, in Source.
    m_vault->setCurrent(u"Reading.md"_s);
    reader->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_Slash, Qt::ControlModifier);
    QVERIFY(!m_settings->readMode());
    QVERIFY(m_settings->sourceMode());
    QTRY_VERIFY(find(u"body"_s)->isVisible());
    m_settings->setSourceMode(false);
}

void TestNoteEditor::readsDiagramsAsPictures()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Diagrams.md"_s,
                            u"# Plan\n\n```mermaid\nflowchart LR\n  A[Write] --> B[Read]\n```\n\n"
                            "```mermaid\nflowchart LR\n  C[Broken --> D\n```\n"_s,
                            &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Diagrams.md"_s), 3000);
    m_vault->setCurrent(u"Diagrams.md"_s);
    m_settings->setReadMode(true);
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"Plan"_s));

    QList<QTextImageFormat> pictures;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            if (it.fragment().charFormat().isImageFormat())
                pictures.append(it.fragment().charFormat().toImageFormat());
        }
    }
    QCOMPARE(pictures.size(), 1);
    QVERIFY(pictures.first().name().endsWith(u".svg"_s));
    QVERIFY(pictures.first().width() > 20);
    const QString shown = doc->toPlainText();
    QVERIFY2(!shown.contains(u"A[Write]"_s), qPrintable(shown));
    // One with a mistake in it is shown as its code.
    QVERIFY2(shown.contains(u"C[Broken --> D"_s), qPrintable(shown));

    // A picture beside the note is found from its relative link, as before.
    m_vault->setCurrent(u"Ashfall/Places/The Ferry.md"_s);
    QTRY_VERIFY([doc] {
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat format = it.fragment().charFormat();
                if (format.isImageFormat() && format.toImageFormat().width() > 20)
                    return true;
            }
        }
        return false;
    }());
    m_settings->setReadMode(false);
}

void TestNoteEditor::tickingARepeatingToDoWritesTheNext()
{
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Chores.md"_s, u"- [ ] Water @daily @due %1\n"_s.arg(today),
                            &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Chores.md"_s), 3000);
    m_vault->setCurrent(u"Chores.md"_s);
    QQuickItem *body = find(u"body"_s);
    QPointF placed(-1, -1);
    QTRY_VERIFY([&] {
        const QPointF now = body->mapToScene(QPointF(0, 0));
        const bool settled = now == placed;
        placed = now;
        return settled;
    }());
    // A click on the box, where the mark between the brackets is.
    QRectF mark;
    QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, mark),
                              Q_ARG(int, 3));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      body->mapToScene(mark.center()).toPoint());
    const QString tomorrow = QDate::currentDate().addDays(1).toString(Qt::ISODate);
    QTRY_COMPARE_WITH_TIMEOUT(
        body->property("text").toString(),
        u"- [ ] Water @daily @due %1\n- [x] Water @daily @due %2 @done %2\n"_s.arg(tomorrow, today),
        3000);
}

void TestNoteEditor::aClickMovesAToDoOn()
{
    QString error;
    QVERIFY(notefile::write(m_root + u"/Chores.md"_s,
                            u"- [x] Sweep @due 2026-11-01 @done 2026-11-02\n"_s, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Chores.md"_s), 3000);
    m_vault->setCurrent(u"Chores.md"_s);
    QQuickItem *body = find(u"body"_s);
    QPointF placed(-1, -1);
    QTRY_VERIFY([&] {
        const QPointF now = body->mapToScene(QPointF(0, 0));
        const bool settled = now == placed;
        placed = now;
        return settled;
    }());
    QRectF mark;
    QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, mark),
                              Q_ARG(int, 3));
    // A click moves it on: done to cancelled, in place of the day it was done, then open again.
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      body->mapToScene(mark.center()).toPoint());
    QTRY_COMPARE_WITH_TIMEOUT(body->property("text").toString(),
                              u"- [-] Sweep @due 2026-11-01 @cancelled %1\n"_s.arg(today), 3000);
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      body->mapToScene(mark.center()).toPoint());
    QTRY_COMPARE_WITH_TIMEOUT(body->property("text").toString(), u"- [ ] Sweep @due 2026-11-01\n"_s,
                              3000);
}

void TestNoteEditor::writesInTheChosenFont()
{
    QQuickItem *body = find(u"body"_s);
    auto *styler = body->findChild<MarkdownStyler *>();
    QVERIFY(styler);
    const auto family = [body] { return body->property("font").value<QFont>().family(); };
    const greylock::ui::Theme &theme = *greylock::ui::Theme::instance();
    // The default theme leaves its mono family empty, so mono must not come out empty.
    QVERIFY(theme.monoFontFamily().isEmpty());
    QCOMPARE(family(), AppTheme::instance()->editorFontFamily());

    m_settings->setNoteFont(u"mono"_s);
    QCOMPARE(family(), u"monospace"_s);
    QCOMPARE(styler->fontFamily(), u"monospace"_s);
    m_settings->setNoteFont(u"serif"_s);
    QCOMPARE(family(), AppTheme::instance()->noteFontFamily(u"serif"_s));
    QVERIFY(family() != AppTheme::instance()->editorFontFamily());
    m_settings->setNoteFont({});
    QCOMPARE(family(), AppTheme::instance()->editorFontFamily());
    QCOMPARE(styler->fontFamily(), AppTheme::instance()->editorFontFamily());
}

void TestNoteEditor::editsDataFilesAsPlainText()
{
    QFile file(m_root + u"/cast.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[{\"name\": \"**Mara**\"}]\n");
    file.close();
    m_settings->setReadMode(true);
    m_vault->setCurrent(u"cast.json"_s);
    // A list of records opens as a table; this is about its text.
    m_editor->setProperty("keptAsText", true);
    // Switching fonts on the way in sends nothing of the last note into this one.
    QCOMPARE(m_vault->currentText(), u"[{\"name\": \"**Mara**\"}]\n"_s);
    QVERIFY(!m_vault->unsaved());
    // Its text as it is, in the mono font, even in read mode, with no Markdown buttons or
    // styling; the bar keeps only its row with the mode switch and Delete.
    QQuickItem *body = find(u"body"_s);
    QVERIFY(body->isVisible());
    QVERIFY(!find(u"reader"_s)->isVisible());
    QVERIFY(find(u"formatBar"_s)->isVisible());
    QVERIFY(!find(u"formatButtons"_s)->isVisible());
    QVERIFY(find(u"viewSwitch"_s)->isVisible());
    QVERIFY(find(u"trash"_s)->isVisible());
    QCOMPARE(body->property("text").toString(), u"[{\"name\": \"**Mara**\"}]\n"_s);
    QCOMPARE(body->property("font").value<QFont>().family(), u"monospace"_s);
    QVERIFY(!body->findChild<MarkdownStyler *>()->document());

    // A note after it is styled again.
    m_settings->setReadMode(false);
    m_vault->setCurrent(u"Welcome.md"_s);
    QVERIFY(body->findChild<MarkdownStyler *>()->document());
    QVERIFY(find(u"formatBar"_s)->isVisible());
}

void TestNoteEditor::colorsNumbersAndChecksDataFiles()
{
    QFile file(m_root + u"/cast.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[\n  {\"name\": \"Mara [the ferrywoman]\"},\n  {\"name\": 3}\n]\n");
    file.close();
    m_vault->setCurrent(u"cast.json"_s);
    m_editor->setProperty("keptAsText", true);
    QQuickItem *body = find(u"body"_s);
    auto *styler = body->findChild<DataStyler *>();
    QVERIFY(styler);

    // Its words are colored by their kind.
    QTextDocument *document = styler->document()->textDocument();
    const QTextBlock second = document->findBlockByNumber(1);
    QVERIFY(std::ranges::any_of(second.layout()->formats(), [](const QTextLayout::FormatRange &f) {
        return f.format.foreground().style() != Qt::NoBrush;
    }));

    // A number for each line in view, and none for lines that are not there.
    QCOMPARE(DataStyler::lineTops(styler->document(), 0, 100000).size(), 5);
    QVERIFY(find(u"gutter"_s)->isVisible());

    // The brackets around a record pair up, while one inside a string is passed over.
    const QString text = body->property("text").toString();
    const int open = int(text.indexOf(u'{'));
    QCOMPARE(styler->brackets(open), (QVariantList{open, int(text.indexOf(u'}'))}));
    QCOMPARE(styler->brackets(0), (QVariantList{0, int(text.lastIndexOf(u']'))}));
    QVERIFY(styler->brackets(int(text.indexOf(u"[the"_s))).isEmpty());

    // Breaking it says where, and clicking there takes the cursor to it.
    QVERIFY(!find(u"dataProblem"_s)->isVisible());
    body->setProperty("text", u"[\n  {\"name\": }\n]\n"_s);
    styler->checkNow();
    QQuickItem *problem = find(u"dataProblem"_s);
    QVERIFY(problem->isVisible());
    QVERIFY2(problem->property("text").toString().startsWith(u"Line 2"_s),
             qPrintable(problem->property("text").toString()));
    QTRY_VERIFY(problem->height() > 0);
    find(u"scroll"_s)->setProperty("contentY", 0);
    QPointF placed(-1, -1);
    QTRY_VERIFY([&] {
        const QPointF now = problem->mapToScene(QPointF(0, 0));
        const bool settled = now == placed;
        placed = now;
        return settled;
    }());
    const QPointF middle = problem->mapToScene(QPointF(20, problem->height() / 2));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, middle.toPoint());
    QTRY_COMPARE(body->property("cursorPosition").toInt(), styler->problemPosition());
    QVERIFY(styler->problemPosition() > 0);
}

void TestNoteEditor::opensANoteLinkedFromATable()
{
    QFile file(m_root + u"/reading.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("- title: Welcome\n  note: \"[[Welcome]]\"\n  said: \"see [[Welcome]]\"\n");
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"reading.yaml"_s), 3000);
    m_vault->setCurrent(u"reading.yaml"_s);
    QQuickItem *view = find(u"tableView"_s);
    QTRY_VERIFY(view->isVisible());
    auto *records = view->property("records").value<DataTableModel *>();

    // A value that is one link alone shows its note, and text that only mentions one does not.
    QCOMPARE(records->data(records->index(0, 1), DataTableModel::LinkRole).toString(),
             u"Welcome"_s);
    QCOMPARE(records->data(records->index(0, 1), DataTableModel::LabelRole).toString(),
             u"Welcome"_s);
    QVERIFY(records->data(records->index(0, 2), DataTableModel::LinkRole).toString().isEmpty());
    // The note lists the table among its backlinks.
    bool listed = false;
    for (const NoteLink &link : m_vault->index()->backlinks(u"Welcome.md"_s))
        listed = listed || link.source == u"reading.yaml";
    QVERIFY(listed);

    // Ctrl and a click on the link opens its note; a click alone picks the cell.
    QQuickItem *table = find(u"table"_s);
    const auto cellAt = [&](int row, int column) {
        QQuickItem *cell = nullptr;
        QMetaObject::invokeMethod(table, "itemAtCell", Q_RETURN_ARG(QQuickItem *, cell),
                                  Q_ARG(QPoint, QPoint(column, row)));
        return cell;
    };
    QTRY_VERIFY(cellAt(0, 1));
    QQuickItem *cell = cellAt(0, 1);
    const QPoint middle =
        cell->mapToScene(QPointF(cell->width() / 2, cell->height() / 2)).toPoint();
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, middle);
    QTest::qWait(300);
    QCOMPARE(m_vault->current(), u"reading.yaml"_s);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::ControlModifier, middle);
    QTRY_COMPARE(m_vault->current(), u"Welcome.md"_s);
}

void TestNoteEditor::picksADayInADateColumn()
{
    QFile file(m_root + u"/reading.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("- title: Dune\n  finished: 2026-03-14\n- title: Kindred\n  finished: null\n");
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"reading.yaml"_s), 3000);
    m_vault->setCurrent(u"reading.yaml"_s);
    QQuickItem *view = find(u"tableView"_s);
    QTRY_VERIFY(view->isVisible());
    auto *records = view->property("records").value<DataTableModel *>();

    // With no schema, a column of dates and empty values is a date column.
    QVERIFY(records->isDateColumn(1));
    QVERIFY(!records->isDateColumn(0));

    // Editing one of its cells opens a month, and a day typed in words is written as a date.
    QMetaObject::invokeMethod(view, "pick", Q_ARG(QVariant, 1), Q_ARG(QVariant, 1));
    QMetaObject::invokeMethod(view, "edit", Q_ARG(QVariant, QVariant()));
    auto *picker = view->findChild<QQuickItem *>(u"cellDate"_s);
    QVERIFY(picker);
    QTRY_VERIFY(picker->isVisible());
    auto *calendar = picker->findChild<QObject *>(u"calendar"_s);
    QTRY_VERIFY(calendar->property("opened").toBool());
    auto *field = calendar->property("contentItem")
                      .value<QQuickItem *>()
                      ->findChild<QQuickItem *>(u"typedDay"_s);
    QVERIFY(field);
    QTRY_VERIFY(field->hasActiveFocus());
    for (const QChar c : u"the 12th"_s)
        QTest::keyClick(m_window.get(), c.toLatin1());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    const QDate today = QDate::currentDate();
    QDate twelfth(today.year(), today.month(), 12);
    if (twelfth < today)
        twelfth = twelfth.addMonths(1);
    QTRY_VERIFY2(m_vault->currentText().contains(u"finished: "_s + twelfth.toString(Qt::ISODate)),
                 qPrintable(m_vault->currentText()));
    QTRY_VERIFY(!picker->isVisible());

    // A schema decides instead: without "format": "date" the column is text.
    QFile schema(m_root + u"/reading.schema.json"_s);
    QVERIFY(schema.open(QIODevice::WriteOnly));
    schema.write(
        R"({"type": "array", "items": {"properties": {"finished": {"type": ["string", "null"]}}}})");
    schema.close();
    m_vault->setCurrent(u"Welcome.md"_s);
    m_vault->setCurrent(u"reading.yaml"_s);
    QTRY_VERIFY(!view->property("records").value<DataTableModel *>()->schemaFile().isEmpty());
    QVERIFY(!view->property("records").value<DataTableModel *>()->isDateColumn(1));
}

void TestNoteEditor::cardsSideBySideStayPut()
{
    for (const QString &name : {u"report.zip"_s, u"ledger.zip"_s}) {
        QFile file(m_root + u'/' + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("PK");
    }
    QFile note(m_root + u"/Files.md"_s);
    QVERIFY(note.open(QIODevice::WriteOnly));
    const QByteArray text =
        "# Files\n\nAbove.\n[report](report.zip)\n[ledger](ledger.zip)\nBelow.\n";
    note.write(text);
    note.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Files.md"_s), 3000);
    m_vault->setCurrent(u"Files.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *scroll = find(u"scroll"_s);
    const std::function<void(QQuickItem *, QList<QQuickItem *> &)> collect =
        [&collect](QQuickItem *from, QList<QQuickItem *> &into) {
            for (QQuickItem *child : from->childItems()) {
                if (child->objectName() == u"attachmentCard")
                    into << child;
                collect(child, into);
            }
        };
    const auto cards = [&] {
        QList<QQuickItem *> found;
        collect(scroll, found);
        QStringList ys;
        for (QQuickItem *card : found)
            ys << QString::number(card->y());
        return ys;
    };
    QTRY_COMPARE(cards().size(), 2);
    const QStringList shown = cards();
    const qreal height = body->height();
    body->forceActiveFocus();
    body->setProperty("cursorPosition", int(QString::fromUtf8(text).indexOf(u"Above."_s)));

    // Passing over the cards, line by line, leaves them, and the lines around them, where they
    // were.
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(m_window.get(), Qt::Key_Down);
        QTest::qWait(50);
        QCOMPARE(cards(), shown);
        QCOMPARE(body->height(), height);
        // The card the cursor rests on is outlined; on the line below the cards, none is.
        QCOMPARE(find(u"embedCursor"_s)->isVisible(), i < 2);
    }
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(m_window.get(), Qt::Key_Up);
        QTest::qWait(50);
        QCOMPARE(cards(), shown);
    }
    // Moving along a card's line shows its link, to edit, and leaving the line the card again.
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QTest::keyClick(m_window.get(), Qt::Key_End);
    QTRY_COMPARE(cards().size(), 1);
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QTRY_COMPARE(cards(), shown);
    // So does a click on its line, beside the card.
    QRectF line;
    QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, line),
                              Q_ARG(int, int(QString::fromUtf8(text).indexOf(u"[ledger]"_s))));
    const QPointF beside(body->width() - 10, line.center().y());
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, body->mapToScene(beside).toPoint());
    QTRY_COMPARE(cards().size(), 1);

    // In vi, copying a card's line leaves it drawn, and deleting it leaves the card that moves
    // up drawn too.
    m_settings->setViMode(true);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    body->setProperty("cursorPosition", int(QString::fromUtf8(text).indexOf(u"Above."_s)));
    QTest::keyClick(m_window.get(), Qt::Key_J);
    QTRY_COMPARE(cards(), shown);
    QTest::keyClick(m_window.get(), Qt::Key_Y);
    QTest::keyClick(m_window.get(), Qt::Key_Y);
    QTest::qWait(50);
    QCOMPARE(cards(), shown);
    QTest::keyClick(m_window.get(), Qt::Key_D);
    QTest::keyClick(m_window.get(), Qt::Key_D);
    QTRY_VERIFY(!body->property("text").toString().contains(u"[report]"_s));
    QTest::qWait(100);
    QCOMPARE(cards(), QStringList{shown.first()});
    m_settings->setViMode(false);
}

void TestNoteEditor::startsASchemaFromTheTable()
{
    QFile file(m_root + u"/films.csv"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("name,year\nAlien,1979\n");
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"films.csv"_s), 3000);
    m_vault->setCurrent(u"films.csv"_s);

    // With no schema yet, the table offers one, made from what the file holds.
    QQuickItem *view = find(u"tableView"_s);
    QTRY_VERIFY(view->isVisible());
    auto *button = view->findChild<QQuickItem *>(u"newSchema"_s);
    QVERIFY(button && button->isVisible());
    QMetaObject::invokeMethod(button, "clicked");
    QTRY_COMPARE(m_vault->current(), u"films.schema.json"_s);
    QVERIFY(QFileInfo::exists(m_root + u"/films.schema.json"_s));

    // Back on the file, it is checked against that schema, so the button is gone.
    m_vault->setCurrent(u"films.csv"_s);
    QTRY_VERIFY(view->isVisible());
    QTRY_VERIFY(!button->isVisible());
}

void TestNoteEditor::headsAOneListFileWithItsKey()
{
    QFile file(m_root + u"/reading.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("books:\n  - title: Dune\n    author: Frank Herbert\n");
    file.close();
    m_vault->setCurrent(u"reading.yaml"_s);

    // One list under a key reads as its heading, not as a lone tab, with room before the tools.
    QQuickItem *view = find(u"tableView"_s);
    QTRY_VERIFY(view->isVisible());
    auto *heading = view->findChild<QQuickItem *>(u"partHeading"_s);
    QVERIFY(heading && heading->isVisible());
    QCOMPARE(heading->property("text").toString(), u"books"_s);
    QVERIFY(!view->findChild<QQuickItem *>(u"partTabs"_s)->isVisible());
    auto *tools = view->findChild<QQuickItem *>(u"tableTools"_s);
    QVERIFY(tools->y() >=
            heading->y() + heading->height() + greylock::ui::Theme::instance()->space4());
}

void TestNoteEditor::showsEachListOfAFileAsATab()
{
    const QByteArray text = "# The ferry\ntitle: Ashfall\ncast:\n  - name: Mara\n    age: 31\n"
                            "crew:\n  - name: Ox\n    job: cook\n";
    QFile file(m_root + u"/ensemble.yaml"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
    file.close();
    m_vault->setCurrent(u"ensemble.yaml"_s);

    // Several lists open as a table too, a tab for each, the first one shown.
    QQuickItem *view = find(u"tableView"_s);
    QTRY_VERIFY(view->isVisible());
    auto *records = view->property("records").value<DataTableModel *>();
    QCOMPARE(records->partNames(), (QStringList{u"cast"_s, u"crew"_s}));
    QVERIFY(view->findChild<QQuickItem *>(u"partTabs"_s)->isVisible());
    QCOMPARE(records->columns(), (QStringList{u"name"_s, u"age"_s}));

    // Another tab is another list; an edit there rewrites its part alone, and the tab stays.
    records->setPart(1);
    QCOMPARE(records->columns(), (QStringList{u"name"_s, u"job"_s}));
    QVERIFY(records->setCell(0, 1, u"captain"_s));
    QTRY_COMPARE(m_vault->currentText(),
                 QString::fromUtf8(text).replace(u"job: cook"_s, u"job: captain"_s));
    QCOMPARE(records->part(), 1);
    records->undo();
    QCOMPARE(records->part(), 1);
    QTRY_COMPARE(m_vault->currentText(), QString::fromUtf8(text));

    // A schema describes the lists under their keys, and marks the tab's own cells.
    QFile schema(m_root + u"/ensemble.schema.json"_s);
    QVERIFY(schema.open(QIODevice::WriteOnly));
    schema.write(R"({"properties": {"crew": {"items": {"properties": {
        "job": {"enum": ["cook", "pilot"]}}}}}})");
    schema.close();
    QVERIFY(records->setCell(0, 1, u"captain"_s));
    QCOMPARE(records->schemaFile(), m_root + u"/ensemble.schema.json"_s);
    QCOMPARE(records->data(records->index(0, 1), DataTableModel::ProblemRole).toString(),
             u"should be one of \"cook\", \"pilot\""_s);
    QCOMPARE(records->choices(1), (QStringList{u"cook"_s, u"pilot"_s}));
}

void TestNoteEditor::editsAListOfRecordsAsATable()
{
    QFile file(m_root + u"/cast.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(
        "[\n  {\"name\": \"Mara\", \"age\": 31},\n  {\"name\": \"Soren\", \"age\": 40}\n]\n");
    file.close();
    m_vault->setCurrent(u"cast.json"_s);

    // A list of records opens as a table, in place of its text.
    QQuickItem *view = find(u"tableView"_s);
    QVERIFY(view->isVisible());
    QVERIFY(!find(u"body"_s)->isVisible());
    auto *records = view->property("records").value<DataTableModel *>();
    QVERIFY(records);
    QCOMPARE(records->rowCount(), 2);
    QCOMPARE(records->columns(), (QStringList{u"name"_s, u"age"_s}));

    // Typing over a cell keeps its type, and the file changes there alone.
    auto *table = view->findChild<QQuickItem *>(u"table"_s);
    QVERIFY(table);
    table->forceActiveFocus();
    view->setProperty("row", 1);
    view->setProperty("column", 1);
    QTest::keyClick(m_window.get(), '4');
    QTest::keyClick(m_window.get(), '1');
    QTRY_VERIFY(view->findChild<QQuickItem *>(u"cellEditor"_s)->isVisible());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(
        m_vault->currentText(),
        u"[\n  {\"name\": \"Mara\", \"age\": 31},\n  {\"name\": \"Soren\", \"age\": 41}\n]\n"_s);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);

    // Sorting shows the rows in another order without touching the file.
    records->sortBy(0);
    records->sortBy(0);
    QCOMPARE(records->data(records->index(0, 0)).toString(), u"Soren"_s);
    QVERIFY(m_vault->currentText().indexOf(u"Mara"_s) < m_vault->currentText().indexOf(u"Soren"_s));
    // The column sorted by shows which way, in the accent; the others show nothing until hovered.
    const auto arrowOf = [&](int column) -> QQuickItem * {
        const std::function<QQuickItem *(QQuickItem *)> look = [&](QQuickItem *at) -> QQuickItem * {
            for (QQuickItem *child : at->childItems()) {
                if (child->objectName() == u"sortArrow"_s &&
                    child->parentItem()->property("index").toInt() == column)
                    return child;
                if (QQuickItem *found = look(child))
                    return found;
            }
            return nullptr;
        };
        return look(find(u"tableHeader"_s));
    };
    QTRY_VERIFY(arrowOf(0) && arrowOf(0)->isVisible());
    QCOMPARE(arrowOf(0)->property("color").value<QColor>(),
             greylock::ui::Theme::instance()->accent());
    QCOMPARE(arrowOf(0)->rotation(), 0.0);
    QVERIFY(!arrowOf(1)->isVisible());
    records->sortBy(0);
    QTRY_VERIFY(!arrowOf(0)->isVisible());
    records->sortBy(0);
    records->sortBy(0);

    // A row added under a sort is picked where the sort shows it, and stays empty until typed in.
    const int added = records->addRowAfter(0);
    QVERIFY(added >= 0);
    QCOMPARE(records->data(records->index(added, 0), DataTableModel::TypeRole).toString(),
             u"missing"_s);
    QCOMPARE(records->rowCount(), 3);
    records->undo();
    QTRY_COMPARE(records->rowCount(), 2);

    // The keys redo and undo too, with the table in focus.
    find(u"table"_s)->forceActiveFocus();
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(records->rowCount(), 3);
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(records->rowCount(), 2);
    QTest::keyClick(m_window.get(), Qt::Key_Y, Qt::ControlModifier);
    QTRY_COMPARE(records->rowCount(), 3);
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(records->rowCount(), 2);

    // Undo puts the file back; the text view shows what the table wrote.
    records->undo();
    QTRY_VERIFY(m_vault->currentText().contains(u"\"age\": 40"_s));
    const auto choice = [this](int index) {
        return find(u"choice%1"_s.arg(index), find(u"viewSwitch"_s));
    };
    const auto pick = [this, &choice](int index) {
        QQuickItem *item = choice(index);
        QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                          item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
    };
    pick(1);
    QTRY_VERIFY(m_settings->sourceMode());
    QVERIFY(find(u"body"_s)->isVisible());
    QVERIFY(find(u"body"_s)->property("text").toString().contains(u"\"age\": 40"_s));

    // Read shows the table, whose cells cannot be changed then.
    pick(2);
    QTRY_VERIFY(find(u"tableView"_s)->isVisible());
    QVERIFY(m_settings->readMode());
    QVERIFY(!find(u"tableView"_s)->property("editable").toBool());
    pick(0);
    QTRY_VERIFY(find(u"tableView"_s)->property("editable").toBool());
    QVERIFY(!m_settings->readMode() && !m_settings->sourceMode());

    // A YAML list of records opens as a table too.
    QFile yaml(m_root + u"/cast.yaml"_s);
    QVERIFY(yaml.open(QIODevice::WriteOnly));
    yaml.write("# cast\n- name: Mara\n  age: 31\n");
    yaml.close();
    m_vault->setCurrent(u"cast.yaml"_s);
    QVERIFY(find(u"tableView"_s)->isVisible());
    QCOMPARE(records->rowCount(), 1);
    QVERIFY(records->setCell(0, 1, u"32"_s));
    QTRY_COMPARE(m_vault->currentText(), u"# cast\n- name: Mara\n  age: 32\n"_s);
    m_vault->setCurrent(u"cast.json"_s);
    pick(1);

    // Text that is no list of records cannot be asked to be a table, and typing one in
    // leaves the text showing until a table is asked for.
    QQuickItem *body = find(u"body"_s);
    body->setProperty("text", u"{\"not\": \"records\"}"_s);
    QTRY_VERIFY(choice(0)->property("blocked").toBool());
    QVERIFY(choice(2)->property("blocked").toBool());
    // Resting on it says why.
    QTest::mouseMove(
        m_window.get(),
        choice(0)->mapToScene({choice(0)->width() / 2, choice(0)->height() / 2}).toPoint());
    const auto tipSays = [this] {
        const std::function<QString(QQuickItem *)> walk = [&](QQuickItem *item) -> QString {
            const QString text = item->property("text").toString();
            if (item->isVisible() && text.startsWith(u"Only a list of rows"_s))
                return text;
            for (QQuickItem *child : item->childItems()) {
                if (const QString found = walk(child); !found.isEmpty())
                    return found;
            }
            return {};
        };
        return walk(m_window->contentItem());
    };
    QTRY_COMPARE(tipSays(), u"Only a list of rows with named fields shows as a table."_s);
    QTest::mouseMove(m_window.get(), {1, 1});
    body->setProperty("text", u"[{\"name\": \"Mo\"}]"_s);
    QTRY_VERIFY(!choice(0)->property("blocked").toBool());
    QVERIFY(body->isVisible());
    pick(0);
    QTRY_VERIFY(find(u"tableView"_s)->isVisible());

    // Held as text while in Styled already, picking Styled reads it as a table again.
    m_editor->setProperty("keptAsText", true);
    QTRY_VERIFY(body->isVisible());
    QVERIFY(!m_settings->sourceMode() && !m_settings->readMode());
    pick(0);
    QTRY_VERIFY(find(u"tableView"_s)->isVisible());

    // A file that is no table opens as its text, with no table to ask for.
    QFile schema(m_root + u"/cast.schema.json"_s);
    QVERIFY(schema.open(QIODevice::WriteOnly));
    schema.write("{\"type\": \"array\"}\n");
    schema.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"cast.schema.json"_s), 3000);
    m_vault->setCurrent(u"cast.schema.json"_s);
    QVERIFY(body->isVisible());
    QVERIFY(choice(0)->property("blocked").toBool());
    // A blocked mode is not taken.
    pick(0);
    QVERIFY(body->isVisible());
}

void TestNoteEditor::removingARowOrColumnAsksWithATrashCan()
{
    QFile file(m_root + u"/pair.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[\n  {\"name\": \"Mara\", \"age\": 31, \"town\": \"Vey\"},\n"
               "  {\"name\": \"Soren\", \"age\": 40, \"town\": \"Ost\"}\n]\n");
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"pair.json"_s), 3000);
    m_vault->setCurrent(u"pair.json"_s);
    QQuickItem *view = find(u"tableView"_s);
    QTRY_VERIFY(view->isVisible());
    auto *records = view->property("records").value<DataTableModel *>();
    QQuickItem *rows = find(u"rowHeader"_s);
    // Views hang their delegates on the item tree, not the object tree.
    const std::function<QList<QQuickItem *>(QQuickItem *, const QString &)> named =
        [&named](QQuickItem *from, const QString &name) {
            QList<QQuickItem *> found;
            for (QQuickItem *child : from->childItems()) {
                if (child->objectName() == name)
                    found << child;
                found << named(child, name);
            }
            return found;
        };
    // The button in a header's first cell as it is laid out now. Views remake their delegates
    // after a change, so it is looked up again for every use.
    const auto button = [&named](QQuickItem *header, const QString &name) {
        QQuickItem *cell = nullptr;
        QMetaObject::invokeMethod(header, "itemAtCell", qReturnArg(cell), QPoint(0, 0));
        const QList<QQuickItem *> found = cell ? named(cell, name) : QList<QQuickItem *>();
        return QPointer<QQuickItem>(!found.isEmpty() && found.first()->isVisible() ? found.first()
                                                                                   : nullptr);
    };
    const auto said = [&button](QQuickItem *header, const QString &name, const char *property) {
        const QPointer<QQuickItem> item = button(header, name);
        return item ? item->property(property) : QVariant();
    };
    // Points at the button first, as a mouse would, so it knows it is hovered, then clicks.
    const auto clickOn = [this, &button](QQuickItem *header, const QString &name,
                                         bool twice = false) {
        QPointer<QQuickItem> item;
        QTRY_VERIFY((item = button(header, name)));
        const QPoint at =
            item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
        QTest::mouseMove(m_window.get(), at);
        QTRY_VERIFY((item = button(header, name)) && item->property("hovered").toBool());
        if (twice)
            QTest::mouseDClick(m_window.get(), Qt::LeftButton, {}, at);
        else
            QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, at);
    };
    const QString removeRow = u"removeRow"_s;
    const QString removeColumn = u"removeColumn"_s;
    // The table reloads once a removal is saved, remaking its headings and with them a button's
    // armed state; that is let pass before the next click.
    QSignalSpy reloaded(records, &QAbstractItemModel::modelReset);
    const auto settle = [&reloaded] {
        for (int quiet = 0; quiet < 20; ++quiet) {
            reloaded.clear();
            QTest::qWait(300);
            if (reloaded.isEmpty())
                return;
        }
    };

    // Over the first row, its X; a click turns it into a trash can and takes nothing yet.
    QTRY_VERIFY(!named(m_window->contentItem(), removeRow).isEmpty());
    const QPoint first = rows->mapToScene(QPointF(rows->width() / 2, 10)).toPoint();
    QTest::mouseMove(m_window.get(), first + QPoint(0, 300));
    QTest::mouseMove(m_window.get(), first);
    QTRY_COMPARE(said(rows, removeRow, "glyph").toString(), u"close"_s);
    clickOn(rows, removeRow);
    QTRY_COMPARE(said(rows, removeRow, "glyph").toString(), u"trash"_s);
    QCOMPARE(records->rowCount(), 2);
    // Moving away puts the X back.
    QTest::mouseMove(m_window.get(), first + QPoint(400, 200));
    QTRY_VERIFY(!button(rows, removeRow));
    QTest::mouseMove(m_window.get(), first);
    QTRY_COMPARE(said(rows, removeRow, "armed").toBool(), false);
    // A second click on the can takes the row.
    clickOn(rows, removeRow);
    QTRY_COMPARE(said(rows, removeRow, "armed").toBool(), true);
    clickOn(rows, removeRow);
    QTRY_COMPARE(records->rowCount(), 1);
    QTRY_VERIFY(m_vault->currentText().contains(u"Soren"_s) &&
                !m_vault->currentText().contains(u"Mara"_s));
    settle();

    // A column asks the same way.
    QQuickItem *header = find(u"tableHeader"_s);
    QVERIFY(header);
    const QPoint heading = header->mapToScene(QPointF(30, header->height() / 2)).toPoint();
    QTest::mouseMove(m_window.get(), heading);
    clickOn(header, removeColumn);
    QTRY_COMPARE(said(header, removeColumn, "armed").toBool(), true);
    QCOMPARE(records->columns().size(), 3);
    // The click is the button's alone: the heading under it neither sorts nor renames.
    QCOMPARE(records->sortColumn(), -1);
    clickOn(header, removeColumn);
    QTRY_COMPARE(records->columns().size(), 2);
    settle();

    // Two quick clicks, which come as a double click, take it too.
    QTest::mouseMove(m_window.get(), heading + QPoint(0, 300));
    QTest::mouseMove(m_window.get(), heading);
    clickOn(header, removeColumn, true);
    QTRY_COMPARE(records->columns().size(), 1);
    QCOMPARE(records->sortColumn(), -1);

    // Beside the X, a double click on the heading renames it without sorting the table, so the
    // field stays where it opened.
    const auto renaming = [header] {
        QQuickItem *cell = nullptr;
        QMetaObject::invokeMethod(header, "itemAtCell", qReturnArg(cell), QPoint(0, 0));
        return cell && cell->property("renaming").toBool();
    };
    settle();
    QTest::mouseMove(m_window.get(), heading);
    QTest::mouseDClick(m_window.get(), Qt::LeftButton, {}, heading);
    QTRY_VERIFY(renaming());
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 100);
    QVERIFY(renaming());
    QCOMPARE(records->sortColumn(), -1);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!renaming());

    // And a single click sorts.
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, heading);
    QTRY_COMPARE(records->sortColumn(), 0);
}

void TestNoteEditor::wrapsTheTableToolsWhenNarrow()
{
    QFile file(m_root + u"/cast.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[{\"name\": \"Mara\"}]\n");
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"cast.json"_s), 3000);
    m_vault->setCurrent(u"cast.json"_s);
    QQuickItem *view = find(u"tableView"_s);
    QQuickItem *tools = find(u"tableTools"_s);
    QTRY_VERIFY(view && tools && tools->isVisible());
    // As narrow as the note gets, every tool stays in view, Undo and Redo too.
    qobject_cast<QQuickItem *>(m_editor.get())->setWidth(240);
    QTRY_VERIFY(tools->height() > 40);
    const qreal right = view->mapToScene({view->width(), 0}).x();
    for (QQuickItem *tool : tools->childItems()) {
        if (tool->isVisible())
            QVERIFY2(tool->mapToScene({tool->width(), 0}).x() <= right + 0.5,
                     qPrintable(tool->property("text").toString()));
    }
    qobject_cast<QQuickItem *>(m_editor.get())->setWidth(900);

    // In vi mode the status line shows only while the file is edited as text, not as a table.
    m_settings->setViMode(true);
    QQuickItem *line = find(u"viStatusLine"_s);
    QTRY_VERIFY(!line->isVisible());
    QQuickItem *source = find(u"choice1"_s, find(u"viewSwitch"_s));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                      source->mapToScene({source->width() / 2, source->height() / 2}).toPoint());
    QTRY_VERIFY(find(u"body"_s)->isVisible());
    QTRY_VERIFY(line->isVisible());
    m_settings->setViMode(false);
    m_settings->setSourceMode(false);
}

void TestNoteEditor::scrollsAWideTableAcross()
{
    QFile file(m_root + u"/wide.json"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QStringList fields;
    for (int i = 0; i < 16; ++i)
        fields << u"\"field%1\": %1"_s.arg(i);
    file.write((u"[{"_s + fields.join(u", "_s) + u"}]\n"_s).toUtf8());
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"wide.json"_s), 3000);
    m_vault->setCurrent(u"wide.json"_s);
    QQuickItem *table = find(u"table"_s);
    QTRY_VERIFY(table->isVisible() && table->property("contentWidth").toReal() > table->width());
    QCOMPARE(table->property("contentX").toReal(), 0.0);

    // The wheel with Shift held scrolls across, over the cells or either header.
    for (const QString &name : {u"table"_s, u"tableHeader"_s, u"rowHeader"_s}) {
        table->setProperty("contentX", 0.0);
        QQuickItem *over = find(name);
        const QPointF at = over->mapToScene(QPointF(std::min(over->width() / 2, 40.0), 10));
        QWheelEvent wheel(at, m_window->mapToGlobal(at), QPoint(), QPoint(0, -120), Qt::NoButton,
                          Qt::ShiftModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(m_window.get(), &wheel);
        QTRY_VERIFY2(table->property("contentX").toReal() > 0, qPrintable(name));
    }
    // Some systems turn Shift and the wheel into a sideways wheel before it arrives.
    for (const QString &name : {u"table"_s, u"tableHeader"_s, u"rowHeader"_s}) {
        table->setProperty("contentX", 0.0);
        QQuickItem *over = find(name);
        const QPointF at = over->mapToScene(QPointF(std::min(over->width() / 2, 40.0), 10));
        QWheelEvent wheel(at, m_window->mapToGlobal(at), QPoint(), QPoint(-120, 0), Qt::NoButton,
                          Qt::ShiftModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(m_window.get(), &wheel);
        QTRY_VERIFY2(table->property("contentX").toReal() > 0,
                     qPrintable(u"sideways over "_s + name));
    }
    // And under the rows, where a short table leaves the rest of the view empty.
    table->setProperty("contentX", 0.0);
    const QPointF below = table->mapToScene(QPointF(40, table->height() + 40));
    QWheelEvent under(below, m_window->mapToGlobal(below), QPoint(), QPoint(0, -120), Qt::NoButton,
                      Qt::ShiftModifier, Qt::NoScrollPhase, false);
    QGuiApplication::sendEvent(m_window.get(), &under);
    QTRY_VERIFY2(table->property("contentX").toReal() > 0, "under the rows");
    // And the bar for it shows all along, not only while scrolling.
    QQuickItem *across = nullptr;
    for (QQuickItem *child : table->findChildren<QQuickItem *>()) {
        if (QByteArray(child->metaObject()->className()).contains("ScrollBar") &&
            child->property("orientation").toInt() == Qt::Horizontal)
            across = child;
    }
    QVERIFY(across);
    QCOMPARE(across->property("policy").toInt(), 2); // ScrollBar.AlwaysOn
    // Right under the one row, not down at the bottom of the window.
    const qreal rowBottom =
        table->mapToScene(QPointF(0, table->property("contentHeight").toReal())).y();
    const qreal barTop = across->mapToScene(QPointF(0, 0)).y();
    QVERIFY2(barTop >= rowBottom - 1 && barTop - rowBottom < 4,
             qPrintable(u"row ends at %1, bar starts at %2"_s.arg(rowBottom).arg(barTop)));
    QVERIFY(table->mapToScene(QPointF(0, table->height())).y() < m_window->height() / 2.0);
}

void TestNoteEditor::checksATableAgainstItsSchema()
{
    const auto write = [this](const QString &name, const QByteArray &text) {
        QFile file(m_root + u'/' + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    };
    write(u"cast.schema.json"_s,
          "{\"type\": \"array\", \"items\": {\"properties\": {\"role\": {\"enum\": [\"lead\", "
          "\"chorus\"]}, \"age\": {\"type\": \"integer\"}}}}");
    write(u"cast.json"_s, "[{\"name\": \"Mara\", \"role\": \"extra\", \"age\": 31}]\n");
    m_vault->setCurrent(u"cast.json"_s);
    auto *records = find(u"tableView"_s)->property("records").value<DataTableModel *>();
    QVERIFY(records);

    // The value that breaks it is marked with why, and the line says so.
    QCOMPARE(records->schemaFile(), m_root + u"/cast.schema.json"_s);
    QCOMPARE(records->schemaProblems().size(), 1);
    QCOMPARE(records->data(records->index(0, 1), DataTableModel::ProblemRole).toString(),
             u"should be one of \"lead\", \"chorus\""_s);
    QVERIFY(records->data(records->index(0, 0), DataTableModel::ProblemRole).toString().isEmpty());
    QVERIFY(find(u"schemaLine"_s)->isVisible());
    // Only that cell is drawn as wrong.
    QQuickItem *table = find(u"table"_s);
    const auto cellColor = [table](int column) {
        QQuickItem *item = nullptr;
        QMetaObject::invokeMethod(table, "itemAtCell", Q_RETURN_ARG(QQuickItem *, item),
                                  Q_ARG(QPoint, QPoint(column, 0)));
        return item ? item->property("color").value<QColor>() : QColor();
    };
    QTRY_VERIFY(cellColor(0).isValid() && cellColor(1).isValid());
    QVERIFY(cellColor(0) != cellColor(1));
    // The schema's values are offered for the column, and taking one clears the mark.
    QCOMPARE(records->choices(1), (QStringList{u"lead"_s, u"chorus"_s}));
    QVERIFY(records->choices(0).isEmpty());
    QVERIFY(records->setCell(0, 1, u"lead"_s));
    QVERIFY(records->schemaProblems().isEmpty());
    QVERIFY(!find(u"schemaLine"_s)->isVisible());
    // A schema that does not read says why, rather than counting as a value that breaks it.
    write(u"cast.schema.json"_s, "{\"type\": ");
    const QString path = records->path();
    records->setPath(QString());
    records->setPath(path);
    QVERIFY(records->schemaProblems().isEmpty());
    QVERIFY2(records->schemaSummary().startsWith(u"cast.schema.json is not JSON"_s),
             qPrintable(records->schemaSummary()));
    QTRY_VERIFY(find(u"schemaLine"_s)->isVisible());
}

void TestNoteEditor::viKeepsTheCursorInViewOnScroll()
{
    QString lines;
    for (int i = 0; i < 120; ++i)
        lines += u"Line %1 of a long note.\n\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Long.md"_s, lines, &error));
    m_vault->setCurrent(u"Long.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"Line 119"_s));
    // The properties card, only a head on this note, laid out before the view moves under it.
    QQuickItem *card = find(u"propertiesPanel"_s);
    QTRY_VERIFY(card->height() < 3 * card->property("rowHeight").toReal());
    QQuickItem *scroll = find(u"scroll"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    const auto inView = [&] {
        const QRectF at = body->mapRectToItem(scroll, body->property("cursorRectangle").toRectF());
        return at.top() >= 0 && at.bottom() <= scroll->height();
    };

    // Outside vi mode, scrolling leaves the cursor where it was.
    scroll->setProperty("contentY", 1500.0);
    QCOMPARE(body->property("cursorPosition").toInt(), 0);
    scroll->setProperty("contentY", 0.0);

    // In vi mode, as in vi, it comes onto the first line in view, so i types where the note is
    // shown rather than off out of sight.
    m_settings->setViMode(true);
    body->forceActiveFocus();
    scroll->setProperty("contentY", 1500.0);
    QTRY_VERIFY(inView());
    QTest::keyClick(m_window.get(), Qt::Key_I);
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QVERIFY(inView());
    QCOMPARE(scroll->property("contentY").toReal(), 1500.0);
    QVERIFY(!body->property("text").toString().startsWith(u"x"_s));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);

    // Scrolled back up, it comes onto the last line in view.
    scroll->setProperty("contentY", 200.0);
    QTRY_VERIFY(inView());

    // A note opened at its saved place keeps it, though opening it scrolls the view to the top
    // first.
    QVERIFY(notefile::write(m_root + u"/Longer.md"_s, lines, &error));
    const QString text = body->property("text").toString();
    const int saved = int(text.indexOf(u"Line 100 "_s));
    body->setProperty("cursorPosition", saved);
    QTRY_VERIFY(scroll->property("contentY").toReal() > 1000);
    m_vault->setCurrent(u"Longer.md"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"Line 119"_s));
    body->forceActiveFocus();
    body->setProperty("cursorPosition", saved);
    QTRY_VERIFY(scroll->property("contentY").toReal() > 1000);
    QVERIFY(m_vault->goBack());
    QTRY_COMPARE(m_vault->current(), u"Long.md"_s);
    QTRY_COMPARE(body->property("cursorPosition").toInt(), saved);
    QTRY_VERIFY(inView());
    m_settings->setViMode(false);
}

void TestNoteEditor::viScrollLeavesPicturesDrawn()
{
    QString lines;
    for (int i = 0; i < 60; ++i)
        lines += (i == 30 ? u"![](The%20Ferry.assets/ferry.png)\n\n"_s
                          : u"Line %1 of a long note.\n\n"_s.arg(i));
    QString error;
    QVERIFY(notefile::write(m_root + u"/Ashfall/Places/Pictured.md"_s, lines, &error));
    m_settings->setViMode(true);
    const auto restore = qScopeGuard([this] { m_settings->setViMode(false); });
    m_vault->setCurrent(u"Ashfall/Places/Pictured.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"Line 59"_s));
    // The properties card, only a head on this note, laid out before the view moves under it.
    QQuickItem *card = find(u"propertiesPanel"_s);
    QTRY_VERIFY(card->height() < 3 * card->property("rowHeight").toReal());
    QQuickItem *scroll = find(u"scroll"_s);
    const auto pictures = [body] {
        int count = 0;
        for (QQuickItem *child : body->childItems())
            count += child->objectName() == u"notePicture"_s && child->isVisible() ? 1 : 0;
        return count;
    };
    QTRY_COMPARE(pictures(), 1);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    const int picture = int(body->property("text").toString().indexOf(u"!["_s));

    // Scrolled down past it a little at a time, the cursor following the view comes onto the
    // picture's line, which stays a picture rather than opening to its link.
    QTRY_VERIFY(scroll->property("contentHeight").toReal() > 2 * scroll->height());
    bool landed = false;
    const qreal end = scroll->property("contentHeight").toReal() - scroll->height();
    for (qreal y = 0; y < end && !landed; y += 8) {
        scroll->setProperty("contentY", y);
        QCoreApplication::processEvents();
        landed = body->property("cursorPosition").toInt() == picture;
    }
    QVERIFY(landed);
    QCOMPARE(pictures(), 1);

    // Typing there shows the line's link to edit.
    QTest::keyClick(m_window.get(), Qt::Key_I);
    QTRY_COMPARE(pictures(), 0);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
}

void TestNoteEditor::viKeysAndClicksKeepUpWithTheGlide()
{
    QString lines;
    for (int i = 0; i < 120; ++i)
        lines += u"Line %1 of a long note.\n\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Glide.md"_s, lines, &error));
    m_settings->setViMode(true);
    m_settings->setSmoothScroll(true);
    const auto restore = qScopeGuard([this] {
        m_settings->setSmoothScroll(false);
        m_settings->setViMode(false);
    });
    m_vault->setCurrent(u"Glide.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body->property("text").toString().contains(u"Line 119"_s));
    QQuickItem *scroll = find(u"scroll"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    const QString text = body->property("text").toString();
    const auto lineOf = [&] {
        const int at = body->property("cursorPosition").toInt();
        return text.left(at).count(u'\n');
    };

    // j held down, as a key repeats, lands on the line it counted to, with the view following
    // it rather than pulling it back.
    for (int i = 0; i < 80; ++i) {
        QTest::keyClick(m_window.get(), Qt::Key_J);
        QTest::qWait(30);
    }
    QTRY_VERIFY(!scroll->property("moving").toBool());
    QTest::qWait(300);
    QCOMPARE(lineOf(), 80);
    for (int i = 0; i < 30; ++i) {
        QTest::keyClick(m_window.get(), Qt::Key_K);
        QTest::qWait(30);
    }
    QTest::qWait(300);
    QCOMPARE(lineOf(), 50);

    // A click near the bottom of the view, inside the margin vi keeps, puts the cursor where it
    // points and leaves the view where it was.
    const qreal before = scroll->property("contentY").toReal();
    const QPointF near(body->width() / 2,
                       scroll->mapToItem(body, QPointF(0, scroll->height() * 0.8)).y());
    int pointed = 0;
    QMetaObject::invokeMethod(body, "positionAt", Q_RETURN_ARG(int, pointed),
                              Q_ARG(qreal, near.x()), Q_ARG(qreal, near.y()));
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, body->mapToScene(near).toPoint());
    QTest::qWait(300);
    QCOMPARE(body->property("cursorPosition").toInt(), pointed);
    QCOMPARE(scroll->property("contentY").toReal(), before);
}

void TestNoteEditor::opensAToDoInTheMiddleOfTheView()
{
    QString lines;
    for (int i = 0; i < 120; ++i)
        lines +=
            i == 90 ? u"- [ ] water the plants\n\n"_s : u"Line %1 of a long note.\n\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Chores.md"_s, lines, &error));
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Chores.md"_s), 3000);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *scroll = find(u"scroll"_s);
    // Line 181 of the file, from 1, as the to-do lists give it.
    m_vault->openAt(u"Chores.md"_s, 181);
    QTRY_COMPARE(body->property("cursorPosition").toInt(),
                 int(body->property("text").toString().indexOf(u"- [ ] water"_s)));
    const auto middle = [&] {
        const QRectF at = body->mapRectToItem(scroll, body->property("cursorRectangle").toRectF());
        return qAbs(at.center().y() - scroll->height() / 2) <= at.height();
    };
    QTRY_VERIFY(middle());
}

void TestNoteEditor::readingStaysPutOnAClick()
{
    QString lines;
    for (int i = 0; i < 120; ++i)
        lines += u"Line %1 of a long note.\n\n"_s.arg(i);
    QString error;
    QVERIFY(notefile::write(m_root + u"/Clicks.md"_s, lines, &error));
    m_vault->setCurrent(u"Clicks.md"_s);
    m_settings->setReadMode(true);
    const auto restore = qScopeGuard([this] {
        m_settings->setViMode(false);
        m_settings->setReadMode(false);
    });
    QQuickItem *reader = find(u"reader"_s);
    QTRY_VERIFY(reader->isVisible());
    auto *doc = reader->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    QTRY_VERIFY(doc->toPlainText().contains(u"Line 119"_s));
    QQuickItem *scroll = find(u"scroll"_s);
    QTRY_VERIFY(scroll->property("contentHeight").toReal() > 3 * scroll->height());
    // Read puts back the line that was at the top a moment after it draws the note.
    QTest::qWait(500);

    // Text to read has no cursor to keep in view, so a click anywhere leaves the view where it
    // was: in the middle, inside the margin vi keeps, and on a line the edge cuts.
    for (const bool vi : {false, true}) {
        m_settings->setViMode(vi);
        for (const qreal down : {0.5, 0.9, 0.995}) {
            scroll->setProperty("contentY", scroll->property("contentHeight").toReal() / 3);
            QTRY_VERIFY(!scroll->property("moving").toBool());
            const qreal before = scroll->property("contentY").toReal();
            const QPointF point(reader->width() / 2,
                                scroll->mapToItem(reader, QPointF(0, scroll->height() * down)).y());
            QTest::mouseClick(m_window.get(), Qt::LeftButton, {},
                              reader->mapToScene(point).toPoint());
            QTest::qWait(300);
            QVERIFY2(qAbs(scroll->property("contentY").toReal() - before) < 1,
                     qPrintable(u"vi %1, at %2: %3 to %4"_s.arg(vi).arg(down).arg(before).arg(
                         scroll->property("contentY").toReal())));
        }
    }

    // A selection dragged past the bottom edge still takes the view with it.
    m_settings->setViMode(false);
    const qreal before = scroll->property("contentY").toReal();
    const auto in = [&](qreal down) {
        return reader
            ->mapToScene(
                QPointF(reader->width() / 2,
                        scroll->mapToItem(reader, QPointF(0, scroll->height() * down)).y()))
            .toPoint();
    };
    QTest::mousePress(m_window.get(), Qt::LeftButton, {}, in(0.5));
    QTest::mouseMove(m_window.get(), in(0.8));
    QTest::mouseMove(m_window.get(), in(1.2));
    QTest::mouseRelease(m_window.get(), Qt::LeftButton, {}, in(1.2));
    QTRY_VERIFY(scroll->property("contentY").toReal() > before + 1);
}

void TestNoteEditor::viActsOnWhatTheMouseSelects()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"alpha beta gamma"_s);
    body->setProperty("cursorPosition", 0);
    const auto at = [body](int position) {
        QRectF place;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, place),
                                  Q_ARG(int, position));
        return body->mapToScene(place.center()).toPoint();
    };
    QTRY_COMPARE(vi->property("mode").toString(), u"normal"_s);

    // Dragged over "beta ", it is visual mode's selection, which d deletes.
    QTest::mousePress(m_window.get(), Qt::LeftButton, {}, at(6));
    QTest::mouseMove(m_window.get(), at(8));
    QTest::mouseMove(m_window.get(), at(11));
    QTest::mouseRelease(m_window.get(), Qt::LeftButton, {}, at(11));
    QTRY_VERIFY(body->property("selectedText").toString().contains(u"beta"_s));
    QCOMPARE(vi->property("mode").toString(), u"visual"_s);
    QTest::keyClick(m_window.get(), Qt::Key_D);
    QCOMPARE(body->property("text").toString().count(u"beta"_s), 0);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);

    // A click that selects nothing leaves visual mode as it came.
    QTest::mousePress(m_window.get(), Qt::LeftButton, {}, at(0));
    QTest::mouseMove(m_window.get(), at(3));
    QTest::mouseRelease(m_window.get(), Qt::LeftButton, {}, at(3));
    QTRY_COMPARE(vi->property("mode").toString(), u"visual"_s);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, {}, at(1));
    QTRY_COMPARE(vi->property("mode").toString(), u"normal"_s);
    m_settings->setViMode(false);
}

void TestNoteEditor::viActsOnTextObjects()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    body->forceActiveFocus();
    const auto text = [body] { return body->property("text").toString(); };
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };
    const auto start = [&](const QString &with, const QString &at) {
        body->setProperty("text", with);
        body->setProperty("cursorPosition", int(with.indexOf(at)));
        QTRY_COMPARE(vi->property("mode").toString(), u"normal"_s);
    };

    // diw takes the word; daw the space after it too.
    start(u"one two three"_s, u"two"_s);
    type(u"diw"_s);
    QCOMPARE(text(), u"one  three"_s);
    start(u"one two three"_s, u"two"_s);
    type(u"daw"_s);
    QCOMPARE(text(), u"one three"_s);

    // ci" changes what is quoted, in insert mode after.
    start(u"say \"hello there\" now"_s, u"there"_s);
    type(u"ci\""_s);
    QCOMPARE(vi->property("mode").toString(), u"insert"_s);
    type(u"bye"_s);
    QCOMPARE(text(), u"say \"bye\" now"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);

    // ya( keeps the brackets and what is in them, and p puts them back.
    start(u"f(a, b) end"_s, u"b)"_s);
    type(u"ya("_s);
    QCOMPARE(text(), u"f(a, b) end"_s);
    QCOMPARE(QGuiApplication::clipboard()->text(), u"(a, b)"_s);

    // viw selects the word, which d then deletes.
    start(u"alpha beta gamma"_s, u"eta"_s);
    type(u"viw"_s);
    QCOMPARE(body->property("selectedText").toString(), u"beta"_s);
    type(u"d"_s);
    QCOMPARE(text(), u"alpha  gamma"_s);

    // dap takes a paragraph with the blank line after it.
    start(u"one\n\ntwo\nthree\n\nfour"_s, u"three"_s);
    type(u"dap"_s);
    QCOMPARE(text(), u"one\n\nfour"_s);

    // The last paragraph, with no line break after it, goes back whole as a line.
    start(u"a\n\nb"_s, u"b"_s);
    type(u"yip"_s);
    body->setProperty("cursorPosition", 0);
    type(u"p"_s);
    QCOMPARE(text(), u"a\nb\n\nb"_s);

    // On a note that cannot change, d takes nothing, not even into the clipboard.
    QGuiApplication::clipboard()->setText(u"kept"_s);
    start(u"one two"_s, u"two"_s);
    body->setProperty("readOnly", true);
    type(u"diw"_s);
    body->setProperty("readOnly", false);
    QCOMPARE(text(), u"one two"_s);
    QCOMPARE(QGuiApplication::clipboard()->text(), u"kept"_s);
    m_settings->setViMode(false);
}

void TestNoteEditor::viClearsTheLineWhileInserting()
{
    m_settings->setViMode(true);
    const auto off = qScopeGuard([this] { m_settings->setViMode(false); });
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"first\n    indented words\nlast"_s);
    const auto text = [body] { return body->property("text").toString(); };
    const auto clear = [this] { QTest::keyClick(m_window.get(), Qt::Key_U, Qt::ControlModifier); };

    // In normal mode it changes nothing.
    body->setProperty("cursorPosition", 16);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);
    clear();
    QCOMPARE(text(), u"first\n    indented words\nlast"_s);

    // Inserting, it deletes back to the line's first word, then to its start, and undoes.
    QTest::keyClick(m_window.get(), 'A');
    QCOMPARE(vi->property("mode").toString(), u"insert"_s);
    clear();
    QCOMPARE(text(), u"first\n    \nlast"_s);
    QCOMPARE(body->property("cursorPosition").toInt(), 10);
    clear();
    QCOMPARE(text(), u"first\n\nlast"_s);
    QCOMPARE(vi->property("mode").toString(), u"insert"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTest::keyClick(m_window.get(), 'u');
    QTRY_COMPARE(text(), u"first\n    \nlast"_s);
}

void TestNoteEditor::editsInViModes()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    QVERIFY(vi);
    body->forceActiveFocus();
    body->setProperty("text", u"alpha beta\ngamma"_s);
    body->setProperty("cursorPosition", 0);
    const auto text = [body] { return body->property("text").toString(); };
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };
    QSignalSpy left(m_editor.get(), SIGNAL(leftNote()));

    // A note opens in normal mode, where letters move and edit rather than type.
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);
    type(u"xw"_s);
    QCOMPARE(text(), u"lpha beta\ngamma"_s);
    QCOMPARE(body->property("cursorPosition").toInt(), 5);
    type(u"i"_s);
    QCOMPARE(vi->property("mode").toString(), u"insert"_s);
    type(u"big "_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);
    QCOMPARE(text(), u"lpha big beta\ngamma"_s);

    // Lines are cut and pasted whole, and undone.
    type(u"jdd"_s);
    QCOMPARE(text(), u"lpha big beta"_s);
    type(u"p"_s);
    QCOMPARE(text(), u"lpha big beta\ngamma"_s);
    type(u"u"_s);
    QCOMPARE(text(), u"lpha big beta"_s);

    // Visual mode selects with the same moves, and cuts what it selected.
    type(u"0vll"_s);
    QCOMPARE(vi->property("mode").toString(), u"visual"_s);
    type(u"d"_s);
    QCOMPARE(text(), u"ha big beta"_s);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);

    type(u"oz"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(text(), u"ha big beta\nz"_s);
    // With no router, the leader is only swallowed.
    type(u","_s);
    QCOMPARE(text(), u"ha big beta\nz"_s);
    // Ctrl and a letter vi does not use still formats.
    type(u"0"_s);
    QTest::keyClick(m_window.get(), Qt::Key_B, Qt::ControlModifier);
    QCOMPARE(text(), u"ha big beta\n**z**"_s);

    // Escape in normal mode hands the keyboard back; off, keys type as ever.
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(left.size(), 1);
    m_settings->setViMode(false);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", 0);
    type(u"j"_s);
    QCOMPARE(text(), u"jha big beta\n**z**"_s);
}

void TestNoteEditor::runsViCommands()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    QQuickItem *command = find(u"viCommand"_s);
    QQuickItem *message = find(u"viMessage"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"one cat\ntwo cat cat\nthree"_s);
    body->setProperty("cursorPosition", 0);
    const auto text = [body] { return body->property("text").toString(); };
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };
    const auto run = [&](const QString &typed) {
        type(u":"_s);
        QTRY_VERIFY(command->hasActiveFocus());
        type(typed);
        QTest::keyClick(m_window.get(), Qt::Key_Return);
        QTRY_VERIFY(body->hasActiveFocus());
    };

    // A line number goes there, $ to the end.
    run(u"3"_s);
    QCOMPARE(vi->property("line").toInt(), 3);
    run(u"0"_s);
    QCOMPARE(vi->property("line").toInt(), 1);
    run(u"$"_s);
    QCOMPARE(vi->property("line").toInt(), 3);

    // Replacing on the line takes the first match, or every one with g.
    run(u"2"_s);
    run(u"s/cat/dog/"_s);
    QCOMPARE(text(), u"one cat\ntwo dog cat\nthree"_s);
    run(u"%s/cat/cow/g"_s);
    QCOMPARE(text(), u"one cow\ntwo dog cow\nthree"_s);
    QVERIFY(message->property("text").toString().contains(u"2"_s));
    // The whole note's replace is one step to undo.
    type(u"u"_s);
    QCOMPARE(text(), u"one cat\ntwo dog cat\nthree"_s);
    // One match keeps what is around it, for lookarounds and groups alike.
    body->setProperty("text", u"one cat\ntwo dog cat\nthree"_s);
    run(u"2"_s);
    run(u"s/(?<=two )(d)og/\\1ingo/"_s);
    QCOMPARE(text(), u"one cat\ntwo dingo cat\nthree"_s);
    run(u"s/CAT/cow/i"_s);
    QCOMPARE(text(), u"one cat\ntwo dingo cow\nthree"_s);
    // With g, groups and a doubled backslash read the same as for one match.
    run(u"s/(o)/[\\1\\\\]/g"_s);
    QCOMPARE(text(), u"one cat\ntw[o\\] ding[o\\] c[o\\]w\nthree"_s);
    type(u"u"_s);
    type(u"u"_s);
    type(u"u"_s);
    run(u"s/zebra/x/"_s);
    QVERIFY(message->property("text").toString().contains(u"zebra"_s));

    // Commands are offered as they are typed: Tab takes one, and one needing more typed, as s/
    // does, waits on the line for it.
    QQuickItem *offered = find(u"viCommandList"_s);
    type(u":"_s);
    QTRY_VERIFY(command->hasActiveFocus());
    QVERIFY(offered->isVisible());
    type(u"no"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(command->property("text").toString(), u"noh"_s);
    QVERIFY(!offered->isVisible());
    command->setProperty("text", QString());
    type(u"s"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(command->property("text").toString(), u"s/"_s);
    QVERIFY(command->hasActiveFocus());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(body->hasActiveFocus());

    // What it does not know, it says; Escape leaves without running anything.
    run(u"frobnicate"_s);
    QVERIFY(message->property("text").toString().contains(u"frobnicate"_s));
    run(u"3"_s);
    type(u":"_s);
    QTRY_VERIFY(command->hasActiveFocus());
    type(u"1"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(body->hasActiveFocus());
    QCOMPARE(vi->property("line").toInt(), 3);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);

    // With the palette's actions too: named as vim's plugins name theirs, matched in any case,
    // and help, which vi has, offered once.
    auto *router = new KeyRouter(m_editor.get());
    m_editor->setProperty("router", QVariant::fromValue(router));
    const auto restore = qScopeGuard([this] { m_editor->setProperty("router", QVariant()); });
    QSignalSpy triggered(router, &KeyRouter::triggered);
    QObject *line = find(u"viStatusLine"_s);
    const auto offeredNames = [line] {
        QStringList names;
        for (const QVariant &each : line->property("offered").toList())
            names << each.toMap().value(u"text"_s).toString();
        return names;
    };
    type(u":"_s);
    QTRY_VERIFY(command->hasActiveFocus());
    type(u"he"_s);
    QCOMPARE(offeredNames().filter(u"help"_s, Qt::CaseInsensitive).size(), 1);
    command->setProperty("text", QString());
    type(u"moveti"_s);
    QCOMPARE(offeredNames(), QStringList{u"MoveTicked"_s});
    // The list is as wide as its words.
    auto *list = find(u"viCommandList"_s);
    for (auto *words : list->findChildren<QQuickItem *>()) {
        if (words->inherits("QQuickText"))
            QVERIFY2(words->mapToItem(list, QPointF(words->implicitWidth(), 0)).x() <=
                         list->width(),
                     qPrintable(words->property("text").toString()));
    }
    // Return with one offered for what is not a command itself runs that one.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_COMPARE(triggered.size(), 1);
    QCOMPARE(triggered.takeFirst().first().toString(), u"moveTicked"_s);
    // A command typed whole runs as it is, though another starts with it: w saves, not wq.
    run(u"w"_s);
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.takeFirst().first().toString(), u"save"_s);
    run(u"Untick-All"_s);
    QCOMPARE(triggered.takeFirst().first().toString(), u"untickAll"_s);
    // Vi's own help, whatever the case, not the palette's of the same name.
    run(u"Help"_s);
    QCOMPARE(triggered.takeFirst().first().toString(), u"viHelp"_s);
    // gt and gT go to the next and previous tab, as in vim.
    QTRY_VERIFY(body->hasActiveFocus());
    type(u"gt"_s);
    QTRY_COMPARE(triggered.size(), 1);
    QCOMPARE(triggered.takeFirst().first().toString(), u"nextTab"_s);
    type(u"gT"_s);
    QTRY_COMPARE(triggered.size(), 1);
    QCOMPARE(triggered.takeFirst().first().toString(), u"previousTab"_s);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);
}

void TestNoteEditor::completesFrontMatter()
{
    // Front matter is typed as text in Source; Styled shows it as properties.
    m_settings->setSourceMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *popup = m_editor->findChild<QObject *>(u"frontMatterPopup"_s);
    QVERIFY(popup);
    body->forceActiveFocus();
    body->setProperty("text", u"---\n\n---\nBody\n"_s);
    body->setProperty("cursorPosition", 4);
    const auto text = [body] { return body->property("text").toString(); };
    const auto items = [popup] {
        QStringList found;
        for (const QVariant &item : popup->property("items").toList())
            found.append(item.toMap().value(u"text"_s).toString());
        return found;
    };
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    // Keys Jot reads come first; Tab takes one, with its colon.
    type(u"ta"_s);
    QTRY_COMPARE(items().mid(0, 3), (QStringList{u"tags"_s, u"target"_s, u"tasks"_s}));
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(text(), u"---\ntags: \n---\nBody\n"_s);

    // Then the vault's tags, in a list written on the line.
    type(u"[fo"_s);
    QTRY_COMPARE(items(), QStringList{u"food"_s});
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(text(), u"---\ntags: [food\n---\nBody\n"_s);

    // created offers today and now, and a month to pick another day from.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"created: "_s);
    QTRY_VERIFY(items().contains(u"Pick a date..."_s));
    for (int down = 0; down < items().indexOf(u"Pick a date..."_s); ++down)
        QTest::keyClick(m_window.get(), Qt::Key_Down);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    auto *picker = m_editor->findChild<QObject *>(u"createdPicker"_s);
    auto *calendar = picker->findChild<QObject *>(u"calendar"_s);
    QTRY_VERIFY(calendar->property("opened").toBool());
    QVERIFY(calendar->property("opacity").toReal() > 0.9);
    // Its days take clicks, though the button it opens from does not.
    QVERIFY(calendar->property("enabled").toBool());
    QVERIFY(!picker->property("activeFocusOnTab").toBool());
    QVERIFY(!picker->property("enabled").toBool());
    QVERIFY(QMetaObject::invokeMethod(picker, "picked",
                                      Q_ARG(QDateTime, QDateTime(QDate(2026, 3, 14), QTime()))));
    QVERIFY(text().contains(u"created: 2026-03-14\n"_s));
    // A day typed whole is offered nothing more, so Return is a new line.
    QTest::keyClick(m_window.get(), Qt::Key_Space);
    QTest::keyClick(m_window.get(), Qt::Key_Backspace);
    QTest::qWait(50);
    QVERIFY(items().isEmpty());
    // Remove the line, so what follows starts where it did.
    {
        QString without = text();
        without.remove(u"\ncreated: 2026-03-14"_s);
        body->setProperty("text", without);
        body->setProperty("cursorPosition", int(u"---\ntags: [food"_s.size()));
    }

    // A switch offers off and on, the one a note without it has marked so; Escape puts them
    // away.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    type(u"tasks: "_s);
    QTRY_COMPARE(items(), (QStringList{u"off"_s, u"on"_s}));
    QVERIFY(popup->property("items")
                .toList()
                .at(1)
                .toMap()
                .value(u"detail"_s)
                .toString()
                .contains(u"(default)"_s));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(items().isEmpty());

    // In a list under the key, the item being typed, and only it, is replaced.
    body->setProperty("text", u"---\ntags:\n  - fo\n---\nBody\n"_s);
    body->setProperty("cursorPosition", int(u"---\ntags:\n  - fo"_s.size()));
    type(u"o"_s);
    QTRY_COMPARE(items(), QStringList{u"food"_s});
    QTest::keyClick(m_window.get(), Qt::Key_Tab);
    QCOMPARE(text(), u"---\ntags:\n  - food\n---\nBody\n"_s);
    // After a space, picking adds rather than replacing what was typed.
    type(u" "_s);
    QTRY_VERIFY(!items().isEmpty());
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QVERIFY(text().startsWith(u"---\ntags:\n  - food \n"_s));

    // A note that opens with a rule, and no closing fence, gets nothing, and Return is a new line.
    body->setProperty("text", u"---\n"_s);
    body->setProperty("cursorPosition", 4);
    type(u"ta"_s);
    QTest::qWait(50);
    QVERIFY(items().isEmpty());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(text(), u"---\nta\n"_s);

    // Nothing is offered in the body.
    body->setProperty("cursorPosition", int(text().size()));
    type(u"ta"_s);
    QTest::qWait(50);
    QVERIFY(items().isEmpty());
}

void TestNoteEditor::undoesTitleEdits()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *title = find(u"title"_s);
    title->forceActiveFocus();
    QTRY_VERIFY(title->hasActiveFocus());
    title->setProperty("cursorPosition", title->property("text").toString().size());
    QTest::keyClick(m_window.get(), Qt::Key_X);
    QCOMPARE(title->property("text").toString(), u"Welcomex"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(title->property("text").toString(), u"Welcome"_s);

    // A rename done is taken back by undo, there or in the field, and done again by redo.
    QVERIFY(m_vault->renameCurrent(u"Hello"_s));
    QCOMPARE(m_vault->current(), u"Hello.md"_s);
    QVERIFY(m_vault->undo());
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
    QTRY_COMPARE(title->property("text").toString(), u"Welcome"_s);
    QVERIFY(m_vault->redo());
    QCOMPARE(m_vault->current(), u"Hello.md"_s);
    title->forceActiveFocus();
    QTRY_VERIFY(title->hasActiveFocus());
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(m_vault->current(), u"Welcome.md"_s);

    // A title the file name cannot hold is kept as front matter, and undo takes it out again.
    const QString text = m_vault->currentText();
    QVERIFY(m_vault->renameCurrent(u"Ferry: notes"_s));
    QVERIFY(m_vault->currentText().contains(u"title: "_s));
    QVERIFY(m_vault->undo());
    QCOMPARE(m_vault->current(), u"Welcome.md"_s);
    QCOMPARE(m_vault->currentText(), text);

    // Its old name taken since, it is left as it is.
    QVERIFY(m_vault->renameCurrent(u"Hello"_s));
    QFile taken(m_root + u"/Welcome.md"_s);
    QVERIFY(taken.open(QIODevice::WriteOnly));
    taken.close();
    QVERIFY(!m_vault->undo());
    QCOMPARE(m_vault->current(), u"Hello.md"_s);

    // Ctrl+Z in the title takes back only a rename, not another change.
    QVERIFY(m_vault->setFavorite(u"Hello.md"_s, true));
    title->forceActiveFocus();
    QTRY_VERIFY(title->hasActiveFocus());
    QTest::keyClick(m_window.get(), Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(m_vault->isFavorite(u"Hello.md"_s));
}

void TestNoteEditor::suggestsOnlyWhileTypingInVi()
{
    // Front matter is typed as text in Source; Styled shows it as properties.
    m_settings->setSourceMode(true);
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    auto *popup = m_editor->findChild<QObject *>(u"frontMatterPopup"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"---\ntype: x\nta\n---\nBody\n"_s);
    // Moved onto a key in normal mode, as j does, nothing is offered.
    body->setProperty("cursorPosition", int(u"---\ntype: x\nta"_s.size()));
    QMetaObject::invokeMethod(body, "findSuggestions");
    // What the text set asked to look for is done before the mode changes.
    QTest::qWait(50);
    QCOMPARE(vi->property("mode").toString(), u"normal"_s);
    QVERIFY(popup->property("items").toList().isEmpty());
    // Entering insert mode offers nothing until something is typed; leaving puts it away.
    vi->setProperty("mode", u"insert"_s);
    QTest::qWait(50);
    QVERIFY(popup->property("items").toList().isEmpty());
    // Nor does restyling, as when the spelling dictionary arrives, though the editor hears of it
    // as a change.
    auto *styler = m_editor->findChild<QObject *>(u"styler"_s);
    const bool focus = styler->property("focusMode").toBool();
    styler->setProperty("focusMode", !focus);
    styler->setProperty("focusMode", focus);
    QTest::qWait(50);
    QVERIFY(popup->property("items").toList().isEmpty());
    QTest::keyClick(m_window.get(), Qt::Key_G);
    QTRY_VERIFY(!popup->property("items").toList().isEmpty());
    vi->setProperty("mode", u"normal"_s);
    QTRY_VERIFY(popup->property("items").toList().isEmpty());
    // A change from normal mode into insert mode, as cf does, offers nothing either, though
    // it leaves a key's start before the cursor.
    body->setProperty("text", u"---\ntype: x\ntaXg\n---\nBody\n"_s);
    QTest::qWait(50);
    body->setProperty("cursorPosition", int(u"---\ntype: x\nta"_s.size()));
    QTest::keyClick(m_window.get(), Qt::Key_C);
    QTest::keyClick(m_window.get(), Qt::Key_F);
    QTest::keyClick(m_window.get(), Qt::Key_G);
    QTRY_COMPARE(vi->property("mode").toString(), u"insert"_s);
    QTest::qWait(50);
    QVERIFY(popup->property("items").toList().isEmpty());
}

void TestNoteEditor::fitsTheLineWidthInEachMode()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    auto *editor = qobject_cast<QQuickItem *>(m_editor.get());
    editor->setWidth(2400);
    QQuickItem *body = find(u"body"_s);
    const QFont mono(m_editor->property("monoFamily").toString());
    QFont sized = mono;
    sized.setPixelSize(m_editor->property("noteSize").toInt());
    const qreal character = QFontMetricsF(sized).horizontalAdvance(u'0');
    const auto width = [body] { return body->width(); };

    // Source holds exactly the line width in characters; Styled holds an ordinary line, narrower.
    m_settings->setSourceMode(true);
    QTRY_VERIFY2(qAbs(width() - std::ceil(120 * character)) <= 1,
                 qPrintable(QString::number(width())));
    m_settings->setSourceMode(false);
    QTRY_VERIFY(width() < 120 * character - 50);
    const qreal styled = width();
    // The vault's own width wins, and none fills the window.
    QVERIFY(m_vault->setVaultSetting(u"lineWidth"_s, 80));
    QTRY_VERIFY(width() < styled - 100);
    QVERIFY(m_vault->setVaultSetting(u"lineWidth"_s, u"fill"_s));
    QTRY_VERIFY(width() > 2000);
    QVERIFY(m_vault->setVaultSetting(u"lineWidth"_s, QString()));
    QTRY_COMPARE(width(), styled);
    // A narrow window caps it, so lines wrap there as before.
    editor->setWidth(500);
    QTRY_VERIFY(width() < 500);
    editor->setWidth(900);
}

void TestNoteEditor::hidesTheBlankLineAfterFrontMatter()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    // Where the first word of the body is drawn, with the cursor at the note's end.
    const auto top = [&](const QString &text) {
        body->setProperty("text", text);
        body->setProperty("cursorPosition", int(text.size()));
        QTest::qWait(100);
        QRectF line;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, line),
                                  Q_ARG(int, int(text.indexOf(u"Body"_s))));
        return line.y();
    };
    // Behind the properties, and below a bare fence, the blank line Jot writes after front
    // matter takes no room of its own.
    QCOMPARE(top(u"---\nmood: calm\n---\n\nBody\n"_s), top(u"---\nmood: calm\n---\nBody\n"_s));
    QVERIFY(qAbs(top(u"---\n---\n\nBody\n"_s) - top(u"---\n---\nBody\n"_s)) <= 2);
}

void TestNoteEditor::showsTheClosingFenceWithRoomBelow()
{
    m_vault->setCurrent(u"Recipes/Sourdough.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *fence = find(u"frontMatterFence"_s);
    QVERIFY(fence);
    // Front matter with keys shows as properties, so its fence is not drawn.
    QTRY_VERIFY(find(u"propertiesPanel"_s)->isVisible());
    QVERIFY(!fence->isVisible());
    // Empty front matter has no properties to show, so it shows as text, with its fence.
    body->forceActiveFocus();
    body->setProperty("text", u"---\n---\nBody\n"_s);
    body->setProperty("cursorPosition", int(body->property("text").toString().size()) - 1);
    QTRY_VERIFY2(fence->isVisible(), qPrintable(fence->property("at").toString()));
    // Drawn at the top of its line, which keeps room below it before the note.
    QRectF line;
    QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, line),
                              Q_ARG(int, 4));
    QVERIFY(line.height() > 1.8 * fence->height());
    // On its line, the cursor shows it as written instead.
    body->setProperty("cursorPosition", 4);
    QTRY_VERIFY(!fence->isVisible());
    // Closed with `...`, that is what shows; with no fence opening the note, none.
    body->setProperty("text", u"---\n...\nBody\n"_s);
    body->setProperty("cursorPosition", int(body->property("text").toString().size()) - 1);
    QTRY_VERIFY(fence->isVisible());
    QCOMPARE(fence->property("text").toString(), u"..."_s);
    body->setProperty("text", u" ---\n---\nBody\n"_s);
    QTRY_VERIFY(!fence->isVisible());
}

void TestNoteEditor::savesByHandFromTheBar()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *save = find(u"saveButton"_s);
    QVERIFY(save);
    // Saving as typed, there is no button.
    QVERIFY(!save->isVisible());
    m_settings->setAutosave(false);
    QTRY_VERIFY(save->isVisible());
    QVERIFY(!save->isEnabled());
    m_vault->edit(m_vault->currentText() + u"More.\n"_s);
    QTRY_VERIFY(save->isEnabled());
    QMetaObject::invokeMethod(save, "clicked");
    QVERIFY(!m_vault->unsaved());
    QString error;
    QVERIFY(notefile::read(m_root + u"/Welcome.md"_s, &error)->endsWith(u"More.\n"_s));
    QTRY_VERIFY(!save->isEnabled());
    m_settings->setAutosave(true);
}

void TestNoteEditor::hidesCountsButNotTargets()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *counts = find(u"wordCount"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(counts->property("text").toString().contains(u"words"_s));
    m_settings->setShowCounts(false);
    QTRY_VERIFY(!counts->isVisible());
    // A note's own target shows still.
    body->setProperty("text", u"---\ntarget: 100\n---\nOne two three.\n"_s);
    QTRY_VERIFY(counts->isVisible());
    QVERIFY(counts->property("text").toString().contains(u"of 100"_s));
    QVERIFY(!counts->property("text").toString().contains(u"characters"_s));
    m_settings->setShowCounts(true);
    QTRY_VERIFY(counts->property("text").toString().contains(u"characters"_s));
}

void TestNoteEditor::viStatusLineGivesWayAsItNarrows()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QQuickItem *line = find(u"viStatusLine"_s);
    QQuickItem *folders = find(u"viFolders"_s);
    QQuickItem *name = find(u"viFileName"_s);
    QQuickItem *file = find(u"viFile"_s);
    QQuickItem *cursor = find(u"viCursor"_s, line);
    auto *editor = qobject_cast<QQuickItem *>(m_editor.get());
    const auto clear = [&] {
        // What shows on the left ends before the right-hand side begins.
        const qreal left =
            file->isVisible()
                ? file->mapToItem(line, {file->width(), 0}).x()
                : find(u"viMode"_s)->mapToItem(line, {find(u"viMode"_s)->width(), 0}).x();
        return left <= cursor->mapToItem(line, QPointF()).x();
    };
    editor->setWidth(1000);
    QTRY_VERIFY(folders->isVisible());
    QTRY_VERIFY(clear());
    // Narrower, the folders go and the name is cut short.
    editor->setWidth(420);
    QTRY_VERIFY(!folders->isVisible());
    QTRY_VERIFY(clear());
    // What a command says takes its room from the file too.
    QMetaObject::invokeMethod(line, "say", Q_ARG(QVariant, u"Replaced on 12 lines"_s));
    QTRY_VERIFY(find(u"viMessage"_s, line)->isVisible());
    QTRY_VERIFY(clear());
    const auto messageEnd = [&] {
        QQuickItem *message = find(u"viMessage"_s, line);
        return message->mapToItem(line, {message->width(), 0}).x();
    };
    QTRY_VERIFY(messageEnd() <= cursor->mapToItem(line, QPointF()).x());
    // Narrower still, only the mode and the right-hand side.
    editor->setWidth(250);
    QTRY_VERIFY(!file->isVisible());
    QTRY_VERIFY(clear());
    QVERIFY(name);
    editor->setWidth(1000);
}

void TestNoteEditor::rightClickOffersEditing()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"Plain words here.\n"_s);
    auto *menu = m_editor->findChild<QObject *>(u"editMenu"_s);
    const auto entry = [this](const QString &name) { return m_editor->findChild<QObject *>(name); };
    const auto rightClick = [&](int position) {
        QRectF at;
        QMetaObject::invokeMethod(body, "positionToRectangle", Q_RETURN_ARG(QRectF, at),
                                  Q_ARG(int, position));
        QTest::mouseClick(m_window.get(), Qt::RightButton, {},
                          body->mapToScene(at.center()).toPoint());
        QTRY_VERIFY(menu->property("opened").toBool());
    };
    // With nothing picked, nothing to cut or copy, or format; the cursor goes where clicked.
    rightClick(6);
    QCOMPARE(body->property("cursorPosition").toInt(), 6);
    QVERIFY(!entry(u"editCut"_s)->property("enabled").toBool());
    QVERIFY(!entry(u"editCopy"_s)->property("enabled").toBool());
    QVERIFY(!entry(u"editFormat"_s)->property("enabled").toBool());
    QMetaObject::invokeMethod(menu, "close");
    // Picked, they are, and a right click inside keeps it picked.
    body->setProperty("selectionStart", 0);
    QMetaObject::invokeMethod(body, "select", Q_ARG(int, 0), Q_ARG(int, 5));
    rightClick(2);
    QCOMPARE(body->property("selectedText").toString(), u"Plain"_s);
    QVERIFY(entry(u"editCopy"_s)->property("enabled").toBool());
    QVERIFY(entry(u"editFormat"_s)->property("enabled").toBool());
    QMetaObject::invokeMethod(
        entry(u"editFormat"_s)->findChildren<QObject *>().isEmpty() ? menu : menu, "close");
    // Select all picks the whole note.
    rightClick(3);
    QMetaObject::invokeMethod(entry(u"editSelectAll"_s), "triggered");
    QCOMPARE(body->property("selectedText").toString(), u"Plain words here.\n"_s);
}

void TestNoteEditor::keepsOneCursorAcrossViModes()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTRY_VERIFY(body);
    body->forceActiveFocus();
    const auto cursors = [this] {
        QList<QQuickItem *> shown;
        const std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
            if (item->objectName() == u"blockCursor"_s && item->isVisible())
                shown << item;
            for (QQuickItem *child : item->childItems())
                walk(child);
        };
        walk(m_window->contentItem());
        return shown;
    };
    // The same cursor in each mode, a bar while inserting, so none is left behind.
    QTRY_COMPARE(cursors().size(), 1);
    QPointer<QQuickItem> cursor = cursors().first();
    const qreal block = cursor->width();
    QTest::keyClick(m_window.get(), 'i');
    QTRY_COMPARE(cursor->width(), 2.0);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_COMPARE(cursor->width(), block);
    for (int i = 0; i < 5; ++i) {
        QTest::keyClick(m_window.get(), 'i');
        QTest::keyClick(m_window.get(), Qt::Key_Escape);
        QTest::keyClick(m_window.get(), 'v');
        QTest::keyClick(m_window.get(), Qt::Key_Escape);
    }
    QTRY_COMPARE(cursors().size(), 1);
    QCOMPARE(cursors().first(), cursor.data());
}

void TestNoteEditor::showsWhereViIsAlongTheFoot()
{
    QQuickItem *line = find(u"viStatusLine"_s);
    QVERIFY(line);
    QVERIFY(!line->isVisible());
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Ashfall/Characters/Mara Vey.md"_s);
    QTRY_VERIFY(line->isVisible());
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"alpha\nbeta gamma"_s);
    body->setProperty("cursorPosition", 8);
    // What a part of the line says, all its words together.
    const std::function<QString(QQuickItem *)> words = [&words](QQuickItem *item) {
        if (item->inherits("QQuickText"))
            return item->isVisible() ? item->property("text").toString() : QString();
        QStringList found;
        for (QQuickItem *child : item->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->inherits("QQuickText"))
                found << child->property("text").toString();
            else if (const QString inner = words(child); !inner.isEmpty())
                found << inner;
        }
        return found.join(u' ');
    };
    const auto part = [line](const char *name) {
        return line->findChild<QQuickItem *>(QString::fromLatin1(name));
    };

    QCOMPARE(words(part("viMode")), u"NORMAL"_s);
    QCOMPARE(words(part("viFile")), u"Ashfall / Characters / Mara Vey.md"_s);
    QCOMPARE(words(part("viCursor")), u"2:3"_s);
    body->setProperty("text", u"\nalpha\nbeta gamma"_s);
    body->setProperty("cursorPosition", 0);
    QCOMPARE(words(part("viCursor")), u"1:1"_s);
    // How far through the file the cursor's line is, from 0% on the first to 100% on the last.
    body->setProperty("text", u"a\nb\nc\nd\ne"_s);
    QCOMPARE(words(part("viPlace")), u"0%"_s);
    body->setProperty("cursorPosition", 4);
    QCOMPARE(words(part("viPlace")), u"50%"_s);
    body->setProperty("cursorPosition", 8);
    QCOMPARE(words(part("viPlace")), u"100%"_s);
    body->setProperty("text", u"alpha\nbeta gamma"_s);
    body->setProperty("cursorPosition", 8);
    // The day and time as the locale writes them.
    const auto clock = [] {
        const QDateTime now = QDateTime::currentDateTime();
        const QLocale locale;
        return locale.dayName(now.date().dayOfWeek(), QLocale::ShortFormat) + u' ' +
               locale.toString(now.time(), QLocale::ShortFormat);
    };
    QTRY_COMPARE(words(part("viClock")), clock());
    const QColor normal = part("viMode")->property("fill").value<QColor>();

    // Each mode in its own color; nothing else has a fill, so nothing looks like a button.
    QCOMPARE(part("viClock")->property("fill").value<QColor>().alpha(), 0);
    QCOMPARE(part("viCursor")->property("fill").value<QColor>().alpha(), 0);
    QTest::keyClick(m_window.get(), 'i');
    QCOMPARE(words(part("viMode")), u"INSERT"_s);
    QVERIFY(part("viMode")->property("fill").value<QColor>() != normal);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);

    // Visual counts the lines it picks.
    body->setProperty("cursorPosition", 0);
    QTest::keyClick(m_window.get(), 'v');
    QTest::keyClick(m_window.get(), 'j');
    QCOMPARE(words(part("viMode")), u"VISUAL"_s);
    QVERIFY(part("viMode")->property("fill").value<QColor>() != normal);
    QTRY_COMPARE(words(part("viPicked")), u"2 lines"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);

    m_settings->setViMode(false);
    QTRY_VERIFY(!line->isVisible());
}

void TestNoteEditor::takesTextInputOnlyInInsertMode()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    QVERIFY(vi);
    body->forceActiveFocus();
    const auto takesInput = [body] {
        QInputMethodQueryEvent query(Qt::ImEnabled | Qt::ImCursorRectangle);
        QCoreApplication::sendEvent(body, &query);
        // The editor still says where its cursor is.
        if (!query.value(Qt::ImCursorRectangle).toRectF().isValid())
            return QVariant();
        return query.value(Qt::ImEnabled);
    };

    // A held key repeats in normal and visual mode rather than offering accented letters.
    QCOMPARE(takesInput(), QVariant(false));
    QTest::keyClick(m_window.get(), 'v');
    QCOMPARE(takesInput(), QVariant(false));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTest::keyClick(m_window.get(), 'i');
    QCOMPARE(takesInput(), QVariant(true));
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QCOMPARE(takesInput(), QVariant(false));
    m_settings->setViMode(false);
    QCOMPARE(takesInput(), QVariant(true));
}

void TestNoteEditor::flashesWhatViYanks()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    QTextDocument *doc =
        body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    body->forceActiveFocus();
    body->setProperty("text", u"plain first line\nplain second line\n"_s);
    body->setProperty("cursorPosition", 0);
    QColor tint = greylock::ui::Theme::instance()->accent();
    tint.setAlphaF(0.4f);
    // Whether the text at `position` is painted as a flash.
    const auto flashed = [&](int position) {
        const QTextBlock block = doc->findBlock(position);
        const int at = position - block.position();
        for (const QTextLayout::FormatRange &range : block.layout()->formats()) {
            if (at >= range.start && at < range.start + range.length &&
                range.format.background().color() == tint)
                return true;
        }
        return false;
    };

    // yy flashes the line, and only it, then the flash goes.
    QTest::keyClick(m_window.get(), 'y');
    QTest::keyClick(m_window.get(), 'y');
    QTRY_VERIFY(flashed(3));
    QVERIFY(!flashed(20));
    QTRY_VERIFY_WITH_TIMEOUT(!flashed(3), 2000);

    // So does a selection yanked in visual mode.
    body->setProperty("cursorPosition", 17);
    for (const char key : QByteArrayView("vwy"))
        QTest::keyClick(m_window.get(), key);
    QTRY_VERIFY(flashed(18));
    QVERIFY(!flashed(3));
    QTRY_VERIFY_WITH_TIMEOUT(!flashed(18), 2000);

    // A line deleted above during the flash moves it up with the yanked line, and it still goes.
    body->setProperty("cursorPosition", 17);
    QTest::keyClick(m_window.get(), 'y');
    QTest::keyClick(m_window.get(), 'y');
    QTRY_VERIFY(flashed(20));
    for (const char key : QByteArrayView("ggdd"))
        QTest::keyClick(m_window.get(), key);
    QCOMPARE(doc->toPlainText().indexOf(u"plain second"_s), 0);
    QVERIFY(flashed(3));
    QTRY_VERIFY_WITH_TIMEOUT(!flashed(3), 2000);
    m_settings->setViMode(false);
}

void TestNoteEditor::jumpsToEitherCaseInVi()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"say Bye to bob and BERT"_s);
    body->setProperty("cursorPosition", 0);
    const auto at = [body] { return body->property("cursorPosition").toInt(); };
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1(),
                            c.isUpper() ? Qt::ShiftModifier : Qt::NoModifier);
    };
    const auto matches = [vi] {
        QList<int> found;
        for (const QVariant &match : vi->property("matches").toList())
            found.append(match.toInt());
        return found;
    };
    // fb goes to the next b or B, and every one after it shows as a place to go on to.
    type(u"fb"_s);
    QCOMPARE(at(), 4);
    QCOMPARE(matches(), (QList<int>{11, 13, 19}));
    type(u";"_s);
    QCOMPARE(at(), 11);
    // An operator takes it the same way: dfB deletes to the b after it.
    type(u"dfB"_s);
    QCOMPARE(body->property("text").toString(), u"say Bye to  and BERT"_s);
}

void TestNoteEditor::jumpsToACharacterInVi()
{
    m_settings->setViMode(true);
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    auto *vi = body->findChild<QObject *>(u"vi"_s);
    QVERIFY(vi);
    body->forceActiveFocus();
    body->setProperty("text", u"one, two, three\nfour"_s);
    body->setProperty("cursorPosition", 0);
    const auto text = [body] { return body->property("text").toString(); };
    const auto at = [body] { return body->property("cursorPosition").toInt(); };
    const auto type = [this](const QString &keys) {
        for (const QChar c : keys)
            QTest::keyClick(m_window.get(), c.toLatin1());
    };

    const auto matches = [vi] {
        QList<int> at;
        for (const QVariant &match : vi->property("matches").toList())
            at.append(match.toInt());
        return at;
    };

    // f and t go on to a character, F and T back; ; and , repeat either way.
    type(u"ft"_s);
    QCOMPARE(at(), 5);
    // Where it is found further on shows, as in flash.nvim, and f again steps on to it.
    QCOMPARE(matches(), QList<int>{10});
    QTextDocument *doc =
        body->property("textDocument").value<QQuickTextDocument *>()->textDocument();
    const auto marked = [doc](int position) {
        for (const QTextLayout::FormatRange &range : doc->findBlock(position).layout()->formats()) {
            if (position >= range.start && position < range.start + range.length &&
                range.format.foreground().color() == greylock::ui::Theme::instance()->accent())
                return true;
        }
        return false;
    };
    QTRY_VERIFY(marked(10));
    QVERIFY(!marked(9));
    type(u"f"_s);
    QCOMPARE(at(), 10);
    QVERIFY(matches().isEmpty());
    QTRY_VERIFY(!marked(10));
    type(u"F"_s);
    QCOMPARE(at(), 5);
    type(u";"_s);
    QCOMPARE(at(), 10);
    type(u","_s);
    QCOMPARE(at(), 5);
    type(u";"_s);
    QCOMPARE(at(), 10);
    // Another key ends the matches, so F then finds afresh.
    type(u"$"_s);
    QVERIFY(matches().isEmpty());
    type(u"Fo"_s);
    QCOMPARE(at(), 7);
    type(u"t,"_s);
    QCOMPARE(at(), 7);
    type(u";"_s);
    QCOMPARE(at(), 7);
    type(u"0te"_s);
    QCOMPARE(at(), 1);
    type(u";"_s);
    QCOMPARE(at(), 12);
    // T while t's matches show steps back, stopping beside the earlier e.
    type(u"T"_s);
    QCOMPARE(at(), 3);
    type(u"$Tn"_s);
    QCOMPARE(at(), 2);
    // Nothing to find leaves the cursor where it was; past the line's end, it goes on.
    type(u"fz"_s);
    QCOMPARE(at(), 2);
    type(u"$fr"_s);
    QCOMPARE(at(), 19);
    QCOMPARE(text(), u"one, two, three\nfour"_s);
    type(u"0k"_s);
    QCOMPARE(at(), 0);

    // d and c cut up to it, the character too going forward; c then types.
    type(u"0dt,"_s);
    QCOMPARE(text(), u", two, three\nfour"_s);
    // $ is past the line's last character, so back from there takes all of "three".
    type(u"$dFt"_s);
    QCOMPARE(text(), u", two, \nfour"_s);
    type(u"0cfwnew"_s);
    QCOMPARE(vi->property("mode").toString(), u"insert"_s);
    QCOMPARE(text(), u"newo, \nfour"_s);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);

    // In visual mode, they select as they go.
    type(u"0vf,"_s);
    QCOMPARE(body->property("selectedText").toString(), u"newo"_s);
    type(u"d"_s);
    QCOMPARE(text(), u", \nfour"_s);
    m_settings->setViMode(false);
}

void TestNoteEditor::staysQuickAndStillInALongNote()
{
    // Some 2,400 lines with every kind of Markdown the editor styles.
    QString text = u"# A long note\n\n"_s;
    for (int i = 1; i <= 150; ++i) {
        text += u"## Section %1\n\n"_s.arg(i);
        text += u"A paragraph with **bold**, *italic*, `code`, a [Mara Vey](Mara.md) link and a "
                "[site](https://example.com), long enough to wrap across the editor's width "
                "at least once.\n\n"_s;
        text += u"- An item\n  - A nested item\n- [ ] A to-do @minutes #calls\n\n"_s;
        text +=
            u"```\nint x = %1;\n```\n\n| Name | Value |\n| --- | --- |\n| x | %1 |\n\n"_s.arg(i);
    }
    QFile file(m_root + u"/Long.md"_s);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text.toUtf8());
    file.close();
    QTRY_VERIFY_WITH_TIMEOUT(m_vault->index()->note(u"Long.md"_s), 3000);
    m_vault->setCurrent(u"Long.md"_s);
    QQuickItem *body = find(u"body"_s);
    QQuickItem *scroll = find(u"scroll"_s);
    body->forceActiveFocus();
    const QString marker = u"x = 75;"_s;
    const int at = int(m_vault->currentText().indexOf(marker) + marker.size());
    body->setProperty("cursorPosition", at);
    QTest::qWait(300);
    const qreal top = scroll->property("contentY").toReal();
    QVERIFY(top > 0);

    // Typed in the middle, keys are taken and drawn without a lag one would feel, and the view
    // holds still. The middle key is timed, so one slow moment on a busy machine passes.
    const QString typed = u" // typed in the middle"_s;
    QSignalSpy scrolled(scroll, SIGNAL(contentYChanged()));
    QList<qint64> times;
    QElapsedTimer timer;
    for (const QChar c : typed) {
        timer.start();
        QTest::keyClick(m_window.get(), c.toLatin1());
        QCoreApplication::processEvents();
        times.append(timer.elapsed());
    }
    std::ranges::sort(times);
    QVERIFY2(times.at(times.size() / 2) < 50,
             qPrintable(u"%1 ms a key"_s.arg(times.at(times.size() / 2))));
    QCOMPARE(scrolled.count(), 0);
    QCOMPARE(scroll->property("contentY").toReal(), top);
    QCOMPARE(body->property("cursorPosition").toInt(), at + typed.size());
    QCOMPARE(m_vault->currentText().mid(at - marker.size(), marker.size() + typed.size()),
             marker + typed);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
}

void TestNoteEditor::composesWithAnInputMethod()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("cursorPosition", body->property("length"));
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    for (const char c : {'-', ' '})
        QTest::keyClick(m_window.get(), c);
    const QString before = m_vault->currentText();
    const auto compose = [body](const QString &preedit, const QString &commit = {}) {
        QInputMethodEvent event(preedit, {});
        if (!commit.isEmpty())
            event.setCommitString(commit);
        QCoreApplication::sendEvent(body, &event);
    };

    // While composing, what is shown is not yet the note's.
    compose(u"に"_s);
    compose(u"にほん"_s);
    QVERIFY(body->property("inputMethodComposing").toBool());
    QCOMPARE(body->property("preeditText").toString(), u"にほん"_s);
    QCOMPARE(m_vault->currentText(), before);

    // Committed, it goes in once, and composing again in Hangul adds to it.
    compose({}, u"日本"_s);
    for (const QString &step : {u"ㅎ"_s, u"하"_s, u"한"_s})
        compose(step);
    compose(u"ㄱ"_s, u"한"_s);
    compose(u"그"_s);
    compose(u"글"_s);
    compose({}, u"글"_s);
    QVERIFY(!body->property("inputMethodComposing").toBool());
    QCOMPARE(m_vault->currentText(), before + u"日本한글"_s);
    QCOMPARE(body->property("cursorPosition").toInt(), body->property("length").toInt());

    // The list carries on from the composed item, and the note is saved as typed.
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(m_vault->currentText(), before + u"日本한글\n- "_s);
    QTRY_VERIFY_WITH_TIMEOUT(!m_vault->unsaved(), 2000);
    QString error;
    QVERIFY(notefile::read(m_root + u"/Welcome.md"_s, &error)->contains(u"- 日本한글"_s));
}

void TestNoteEditor::formatsWithTheShortcutsChosen()
{
    m_vault->setCurrent(u"Welcome.md"_s);
    QQuickItem *body = find(u"body"_s);
    body->forceActiveFocus();
    body->setProperty("text", u"ferry\n"_s);
    QMetaObject::invokeMethod(body, "select", Q_ARG(int, 0), Q_ARG(int, 5));

    m_settings->setKeys(u"bold"_s, u"Ctrl+J"_s);
    // The built-in key no longer formats; the one chosen does.
    QTest::keyClick(m_window.get(), Qt::Key_B, Qt::ControlModifier);
    QCOMPARE(body->property("text").toString(), u"ferry\n"_s);
    QTest::keyClick(m_window.get(), Qt::Key_J, Qt::ControlModifier);
    QTRY_COMPARE(body->property("text").toString(), u"**ferry**\n"_s);
    // The format bar's tip says the key chosen.
    QQuickItem *bar = find(u"formatBar"_s);
    QVERIFY(bar);
    QVariant tip;
    QVERIFY(QMetaObject::invokeMethod(bar, "withKey", Q_RETURN_ARG(QVariant, tip),
                                      Q_ARG(QVariant, u"Bold"_s), Q_ARG(QVariant, u"bold"_s)));
    QCOMPARE(tip.toString(), u"Bold (Ctrl+J)"_s);
    m_settings->resetKeys(u"bold"_s);
    QMetaObject::invokeMethod(bar, "withKey", Q_RETURN_ARG(QVariant, tip),
                              Q_ARG(QVariant, u"Bold"_s), Q_ARG(QVariant, u"bold"_s));
    QCOMPARE(tip.toString(), u"Bold (Ctrl+B)"_s);
}

QTEST_MAIN(TestNoteEditor)
#include "tst_noteeditor.moc"
