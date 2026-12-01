#include "jot/FrontMatter.h"
#include "jot/NoteScan.h"

#include <QLocale>
#include <QTest>
#include <QUrl>

using namespace jot;
using namespace Qt::StringLiterals;

class TestNoteScan : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void takesTagsOutOfWords();
    void cyclesACheckbox();
    void readsCancelledToDos();
    void findsListItemsToFold();
    void tickingARepeatingTaskWritesTheNext();
    void readsAsMarkdownWithLinks();
    void findsHeadingsForAContentsList();
    void foldsAHeadingsSection();
    void readsCriticMarkupWithItsEditsMade();
    void findsMathAsPandocDoes();
    void findsEveryKindOfLink();
    void leavesUrlsAndAnchorsOut();
    void findsReferenceLinksByTheirDefinitions();
    void findsNestedTagsButNotHeadingsOrNumbers();
    void skipsCode();
    void findsTasks();
    void countsLinesFromTheTopOfTheFile();
    void ticksATaskAndNothingElse();
    void findsATaskThatMoved();
    void findsWhereLinesStart();
    void rewritesAToDosWords();
    void findsAToDosWords();
};

void TestNoteScan::findsEveryKindOfLink()
{
    const NoteScan scan = scanNote(uR"(See [Mara](Mara.md) and [her voice](Cast/Mara.md#voice).
![map](map.png) and [the ferry](Places/The%20Ferry.md "title") and ![sketch](Mara.assets/sketch.png)
[odd](<With spaces.md>) and [root](/Ashfall/Soren.md), but [[Mara]] and ![[map.png]] are words
)"_s);
    const QList<NoteScan::Link> expected{
        {u"Mara.md"_s, u"link"_s, 1},
        {u"Cast/Mara.md#voice"_s, u"link"_s, 1},
        {u"map.png"_s, u"embed"_s, 2},
        {u"Places/The%20Ferry.md"_s, u"link"_s, 2},
        {u"Mara.assets/sketch.png"_s, u"embed"_s, 2},
        {u"With spaces.md"_s, u"link"_s, 3},
        {u"/Ashfall/Soren.md"_s, u"link"_s, 3},
    };
    QCOMPARE(scan.links, expected);
}

void TestNoteScan::findsReferenceLinksByTheirDefinitions()
{
    const QString body = u"See [Mara][1] and [the ferry][].\n\n[1]: Mara.md\n"
                         u"  [The Ferry]: <Places/The Ferry.md#dock> \"title\"\n"
                         u"[site]: https://callieapp.org\n[up]: #top\n[^1]: Mara.md\n"_s;
    const QList<NoteScan::Link> expected{
        {u"Mara.md"_s, u"link"_s, 3},
        {u"Places/The Ferry.md#dock"_s, u"link"_s, 4},
    };
    QCOMPARE(scanNote(body).links, expected);
    // A # in a definition's target is no tag, in the index or when read.
    QVERIFY(scanNote(body).tags.isEmpty());
    QCOMPARE(readingMarkdown(u"[up]: #top\n"_s), u"[up]: #top\n"_s);
    QCOMPARE(rewriteLinks(body,
                          [](const QString &raw) -> std::optional<QString> {
                              if (raw == u"Mara.md")
                                  return u"Cast/Mara Vey.md"_s;
                              return std::nullopt;
                          }),
             QString(body).replace(u"[1]: Mara.md"_s, u"[1]: Cast/Mara%20Vey.md"_s));
}

void TestNoteScan::leavesUrlsAndAnchorsOut()
{
    const NoteScan scan = scanNote(
        u"[site](https://callieapp.org) [mail](mailto:a@b.c) [up](#top) <https://x.y>\n"_s);
    QVERIFY(scan.links.isEmpty());
}

void TestNoteScan::findsNestedTagsButNotHeadingsOrNumbers()
{
    const NoteScan scan = scanNote(uR"(# Heading
## Another
Tagged #ashfall and #cast/lead, (#idea), #2026 is a number, #v2 is fine.
Not a tag: a#b, [[#Heading]], issue #12, [link](#anchor)
#Ashfall again
)"_s);
    QCOMPARE(scan.tags, (QStringList{u"ashfall"_s, u"cast/lead"_s, u"idea"_s, u"v2"_s}));
}

void TestNoteScan::skipsCode()
{
    const NoteScan scan = scanNote(uR"(```cpp
#include <x> [no](NotALink.md)
```
~~~
- [ ] not a task
~~~
Inline `#notatag [no](NotALink.md)` but #real and [yes](Real.md).
    indented #code [no](NotALink.md)
)"_s);
    QCOMPARE(scan.tags, QStringList{u"real"_s});
    QCOMPARE(scan.links, (QList<NoteScan::Link>{{u"Real.md"_s, u"link"_s, 7}}));
    QVERIFY(scan.tasks.isEmpty());
}

void TestNoteScan::findsTasks()
{
    const NoteScan scan = scanNote(uR"(- [ ] buy paper
- [x] find shop
  * [X] nested and done
1. [ ] numbered
- [ ] said done @done
- [] not a task
- plain
)"_s);
    // Ticked, or said done in words though not ticked.
    const QList<NoteScan::Task> expected{{1, false, u"buy paper"_s},
                                         {2, true, u"find shop"_s},
                                         {3, true, u"nested and done"_s},
                                         {4, false, u"numbered"_s},
                                         {5, true, u"said done @done"_s}};
    QCOMPARE(scan.tasks, expected);
}

void TestNoteScan::countsLinesFromTheTopOfTheFile()
{
    const QString note = u"---\ntitle: x\n---\nline four [a](A.md)\r\n- [ ] five\r\n"_s;
    const NoteParts parts = splitFrontMatter(note);
    const int first = bodyFirstLine(note, parts.body);
    QCOMPARE(first, 4);
    const NoteScan scan = scanNote(parts.body, first);
    QCOMPARE(scan.links.first().line, 4);
    QCOMPARE(scan.tasks.first().line, 5);
    QCOMPARE(scan.tasks.first().text, u"five"_s);
}

void TestNoteScan::ticksATaskAndNothingElse()
{
    const QString note =
        u"---\na: 1\n---\n- [ ] one\r\n  * [X] two @done 2026-10-01\nplain\n3. [ ] three"_s;
    const QDate today(2026, 10, 28);
    // Ticked, a box says the day; unticked, it no longer does.
    QCOMPARE(setTaskDone(note, 4, true, {}, today),
             std::optional(
                 u"---\na: 1\n---\n- [x] one @done 2026-10-28\r\n  * [X] two @done 2026-10-01\n"
                 "plain\n3. [ ] three"_s));
    QCOMPARE(setTaskDone(note, 5, false, {}, today),
             std::optional(u"---\na: 1\n---\n- [ ] one\r\n  * [ ] two\nplain\n3. [ ] three"_s));
    QCOMPARE(setTaskDone(note, 7, true, {}, today),
             std::optional(u"---\na: 1\n---\n- [ ] one\r\n  * [X] two @done 2026-10-01\nplain\n"
                           "3. [x] three @done 2026-10-28"_s));
    QVERIFY(!setTaskDone(note, 6, true));
    QVERIFY(!setTaskDone(note, 99, true));
}

void TestNoteScan::findsATaskThatMoved()
{
    // Read when "- [ ] buy" was line 1; a line has since gone in above it.
    const QString note = u"new line\n- [ ] buy\n- [ ] sell\n"_s;
    const QDate today(2026, 10, 28);
    QCOMPARE(setTaskDone(note, 1, true, u"buy"_s, today),
             std::optional(u"new line\n- [x] buy @done 2026-10-28\n- [ ] sell\n"_s));
    // The line it names says something else, and nothing says "buy": nothing changes.
    QVERIFY(!setTaskDone(u"- [ ] sell\n"_s, 1, true, u"buy"_s));
    // Two tasks say it, so which one moved cannot be told.
    QVERIFY(!setTaskDone(u"x\n- [ ] buy\n- [ ] buy\n"_s, 1, true, u"buy"_s));
    QCOMPARE(setTaskDone(u"- [ ] buy\n"_s, 1, true, u"buy"_s, today),
             std::optional(u"- [x] buy @done 2026-10-28\n"_s));
}

void TestNoteScan::rewritesAToDosWords()
{
    const QString note = u"# Chores\n- [ ] water @weekly\n- [x] sweep\n"_s;
    QCOMPARE(setTaskText(note, 2, u"water @weekly"_s, u"water @daily"_s),
             std::optional(u"# Chores\n- [ ] water @daily\n- [x] sweep\n"_s));
    // Moved, it is found by its words; another line's words are not taken for it.
    QCOMPARE(setTaskText(u"new\n"_s + note, 2, u"water @weekly"_s, u"water"_s),
             std::optional(u"new\n# Chores\n- [ ] water\n- [x] sweep\n"_s));
    QCOMPARE(setTaskText(note, 2, u"weed"_s, u"water"_s), std::nullopt);

    // A priority in place of any it had, or none.
    QCOMPARE(setTaskPriority(note, 2, u"water @weekly"_s, 1),
             std::optional(u"# Chores\n- [ ] water @weekly @p1\n- [x] sweep\n"_s));
    QCOMPARE(setTaskPriority(u"- [ ] water @p3 @weekly\n"_s, 1, {}, 2),
             std::optional(u"- [ ] water @weekly @p2\n"_s));
    QCOMPARE(setTaskPriority(u"- [ ] water @p3\n"_s, 1, {}, 0), std::optional(u"- [ ] water\n"_s));

    // Taken out with its line, on the last line too.
    QCOMPARE(removeTask(note, 2, u"water @weekly"_s), std::optional(u"# Chores\n- [x] sweep\n"_s));
    QCOMPARE(removeTask(u"a\n- [ ] b"_s, 2, {}), std::optional(u"a"_s));
    QCOMPARE(removeTask(u"- [ ] b"_s, 1, {}), std::optional(QString()));
    QCOMPARE(removeTask(u"a\r\n- [ ] b"_s, 2, {}), std::optional(u"a"_s));
    QCOMPARE(removeTask(u"- [ ] b\r\nc\r\n"_s, 1, {}), std::optional(u"c\r\n"_s));
    QCOMPARE(removeTask(note, 1, {}), std::nullopt);
}

void TestNoteScan::findsAToDosWords()
{
    const QString note = u"# Chores\n  * [x]  water @weekly  \nsweep\n- [ ] "_s;
    const std::optional<TaskWords> water = taskWordsAt(note, note.indexOf(u"weekly"_s));
    QVERIFY(water);
    QCOMPARE(note.sliced(water->start, water->end - water->start), u"water @weekly"_s);
    // Anywhere on the line, even its start.
    QCOMPARE(taskWordsAt(note, note.indexOf(u"  * [x]"_s))->start, water->start);
    QVERIFY(!taskWordsAt(note, note.indexOf(u"sweep"_s)));
    QVERIFY(!taskWordsAt(note, 0));
    // A box with no words yet has them at the end of the line.
    const std::optional<TaskWords> empty = taskWordsAt(note, note.size());
    QVERIFY(empty);
    QCOMPARE(empty->start, note.size());
    QCOMPARE(empty->end, note.size());
}

void TestNoteScan::findsWhereLinesStart()
{
    QCOMPARE(lineStart(u"a\nbb\nccc", 1), 0);
    QCOMPARE(lineStart(u"a\nbb\nccc", 3), 5);
    QCOMPARE(lineStart(u"a\nbb\nccc", 9), 8);
}

void TestNoteScan::readsAsMarkdownWithLinks()
{
    // A to-do's markers are said as a reader would; elsewhere they are words.
    const int year = QDate::currentDate().year();
    QCOMPARE(readingMarkdown(u"- [ ] Water @weekly @due %1-11-02 #home\n- [x] Pay @done %1-11-01\n"
                             u"Sent @due %1-11-02\n"_s.arg(year)),
             u"- [ ] Water 🔁 weekly 📅 %1 [#home](jot-tag:home)\n- [x] Pay ✅ %2\n"
             u"Sent @due %3-11-02\n"_s
                 .arg(QLocale().toString(QDate(year, 11, 2), u"MMM d"_s),
                      QLocale().toString(QDate(year, 11, 1), u"MMM d"_s))
                 .arg(year));
    QCOMPARE(readingMarkdown(u"- [ ] Call @p1\n"_s), u"- [ ] Call 🚩 Urgent\n"_s);
    QCOMPARE(readingMarkdown(u"- [x] Call @done\n"_s), u"- [x] Call ✅\n"_s);
    QCOMPARE(readingMarkdown(u"- [ ] Call @every 2 weeks @due 2000-01-05 14:00\n"_s),
             u"- [ ] Call 🔁 every 2 weeks 📅 %1\n"_s.arg(
                 QLocale().toString(QDate(2000, 1, 5), u"MMM d, yyyy"_s) + u", "_s +
                 QLocale().toString(QTime(14, 0), QLocale::ShortFormat)));
    // A YouTube or Vimeo video is a link the reader draws as a card; another web image is a link.
    const QString card = readingMarkdown(u"![](https://vimeo.com/76979871)\n"_s);
    QVERIFY2(card.startsWith(u"[Vimeo](jot-web-video:"_s), qPrintable(card));
    QCOMPARE(QUrl::fromPercentEncoding(card.section(u"jot-web-video:"_s, 1).chopped(2).toUtf8()),
             u"https://vimeo.com/76979871"_s);
    // Its words are kept, for where no card fits, as in a table.
    QVERIFY(readingMarkdown(u"![The crossing](https://youtu.be/dQw4w9WgXcQ)\n"_s)
                .startsWith(u"[The crossing](jot-web-video:"_s));
    QCOMPARE(readingMarkdown(u"![](https://example.com/a.png)\n"_s),
             u"[](https://example.com/a.png)\n"_s);
    // Wikilinks are words, as other Markdown tools read them.
    QCOMPARE(readingMarkdown(u"See [[Mara Vey]] and ![[map.png]].\n"_s),
             u"See [[Mara Vey]] and ![[map.png]].\n"_s);
    QCOMPARE(readingMarkdown(u"#ferry and #cast/lead, not [x](#heading)\n"_s),
             u"[#ferry](jot-tag:ferry) and [#cast/lead](jot-tag:cast/lead), not [x](#heading)\n"_s);
    // An image from the web is only linked to; one in the vault stays an image.
    QCOMPARE(readingMarkdown(u"![pixel](https://tracker.example/p.png) ![map](map.png)\n"_s),
             u"[pixel](https://tracker.example/p.png) ![map](map.png)\n"_s);
    // A target that is only an opening bracket reads as written.
    QCOMPARE(readingMarkdown(u"[x](<) ![](<)\n"_s), u"[x](<) ![](<)\n"_s);
    // An image without words is named for its file, which Qt needs to draw it.
    QCOMPARE(readingMarkdown(u"![](Note.assets/my%20photo.png) ![kept](map.png)\n"_s),
             u"![my photo.png](Note.assets/my%20photo.png) ![kept](map.png)\n"_s);
    // A sound is a link the reader can play, with its target as written; a link to one is not.
    QCOMPARE(
        readingMarkdown(u"![](Notes.assets/Take%201.ogg) ![Mara](<m 1.mp3>) [plain](m.mp3)\n"_s),
        u"[Take 1.ogg](jot-sound:Notes.assets/Take%25201.ogg) [Mara](jot-sound:m%201.mp3) "
        u"[plain](m.mp3)\n"_s);
    // So is a video.
    QCOMPARE(readingMarkdown(u"![](Notes.assets/clip.mp4) [plain](v.mov)\n"_s),
             u"[clip.mp4](jot-video:Notes.assets/clip.mp4) [plain](v.mov)\n"_s);
    // Code is left as it is.
    const QString code = u"`[x](not.md) #code`\n```\n[x](Mara.md) #tag\n```\n"_s;
    QCOMPARE(readingMarkdown(code), code);
    // A heading's # is not a tag, and lines keep their Windows line breaks.
    QCOMPARE(readingMarkdown(u"# Title\r\nA #tag\r\n"_s),
             u"# Title\r\nA [#tag](jot-tag:tag)\r\n"_s);
}

void TestNoteScan::findsHeadingsForAContentsList()
{
    const QString note =
        u"# Ferry\n${toc}\n## Crossing ##\n```\n# not one\n```\n### [[Mara]] *aboard*\n#tag\n"_s;
    const QList<Heading> found = headingsOf(note);
    QCOMPARE(found.size(), 3);
    QCOMPARE(found.at(0).text, u"Ferry"_s);
    QCOMPARE(found.at(1).level, 2);
    // Closing marks go; the rest stays as written.
    QCOMPARE(found.at(1).text, u"Crossing"_s);
    QCOMPARE(found.at(1).position, note.indexOf(u"## Crossing"_s));
    QCOMPARE(found.at(2).text, u"[[Mara]] *aboard*"_s);

    // Underlined headings count, as Markdown reads them; a rule after a list item does not.
    const QList<Heading> underlined =
        headingsOf(u"Part One\n========\n2026 plans\n---\n- item\n---\n\n> # quoted\n"_s);
    QCOMPARE(underlined.size(), 2);
    QCOMPARE(underlined.at(0).text, u"Part One"_s);
    QCOMPARE(underlined.at(0).level, 1);
    QCOMPARE(underlined.at(1).text, u"2026 plans"_s);
    QCOMPARE(underlined.at(1).level, 2);
    QCOMPARE(underlined.at(1).position, qsizetype(18));
    // In a quote or under a list item, an underline makes a heading the contents leave out.
    const QList<Heading> nested = allHeadingsOf(u"> Quote\n> ===\n\n- Item\n  ---\n\n## Later\n"_s);
    QCOMPARE(nested.size(), 3);
    QCOMPARE(nested.at(0).text, u"Quote"_s);
    QVERIFY(nested.at(0).nested);
    QCOMPARE(nested.at(1).text, u"Item"_s);
    QVERIFY(nested.at(1).nested);
    QVERIFY(!nested.at(2).nested);
    QCOMPARE(headingsOf(u"> Quote\n> ===\n\n- Item\n  ---\n\n## Later\n"_s).size(), 1);
    // A rule under an underline is a rule, not a heading named by the underline.
    const QList<Heading> ruled = headingsOf(u"Title\n===\n---\nA\n---\n---\n"_s);
    QCOMPARE(ruled.size(), 2);
    QCOMPARE(ruled.at(0).text, u"Title"_s);
    QCOMPARE(ruled.at(1).text, u"A"_s);

    QVERIFY(isTocMarker(u"  ${toc} "));
    QVERIFY(!isTocMarker(u"see ${toc}"));

    // Read as nested links to each heading by number, its brackets kept as text.
    QCOMPARE(
        readingMarkdown(note),
        u"# Ferry\n\n- [Ferry](jot-heading:0)\n  - [Crossing](jot-heading:1)\n"
        "    - [\\[\\[Mara\\]\\] *aboard*](jot-heading:2)\n\n## Crossing ##\n```\n# not one\n```\n"
        "### [[Mara]] *aboard*\n[#tag](jot-tag:tag)\n"_s);
    // Without headings there is nothing to list, and a marker in code stays.
    QCOMPARE(readingMarkdown(u"${toc}\nText\n"_s), u"\nText\n"_s);
    QCOMPARE(readingMarkdown(u"`${toc}`\n"_s), u"`${toc}`\n"_s);
}

void TestNoteScan::readsCriticMarkupWithItsEditsMade()
{
    QCOMPARE(readingMarkdown(u"A {++new++} and {--old--} {~~cat~>dog~~} {==bright==}"
                             "{>> check this <<}\n"_s),
             u"A new and ~~old~~ ~~cat~~ dog bright *(check this)*\n"_s);
    // A tag inside an addition is still a tag; code keeps the marks as written.
    QCOMPARE(readingMarkdown(u"{++see #mara++} `{--x--}`\n"_s),
             u"see [#mara](jot-tag:mara) `{--x--}`\n"_s);
}

void TestNoteScan::findsMathAsPandocDoes()
{
    const auto spans = [](const QString &line) {
        QStringList found;
        for (const auto &[start, end] : inlineMath(line))
            found << line.mid(start, end - start);
        return found;
    };
    QCOMPARE(spans(u"Area $\\pi r^2$ and $a$."_s), (QStringList{u"$\\pi r^2$"_s, u"$a$"_s}));
    // Prices, an escaped dollar, a space inside the signs and code are not math.
    QCOMPARE(spans(u"$5 and $10, \\$x\\$, $ x $, `$y$`"_s), QStringList());
    QCOMPARE(spans(u"$$x$$"_s), QStringList());

    QString math;
    QVERIFY(isMathFence(u"  $$ "));
    QVERIFY(isMathFence(u"$$x^2$$", &math));
    QCOMPARE(math, u"x^2"_s);
    QVERIFY(!isMathFence(u"$$ x"));

    const auto drawn = [](const QString &tex, bool display) {
        return u"file:///m/%1%2.png"_s.arg(display ? u"d-"_s : QString()).arg(tex.size());
    };
    QCOMPARE(
        readingMarkdown(u"So $a+b$ is.\n$$\nx\ny\n$$\n```\n$c$\n```\n"_s, drawn),
        u"So ![a+b](<file:///m/3.png>) is.\n\n![x y](<file:///m/d-3.png>)\n\n```\n$c$\n```\n"_s);
    // Without a way to draw it, math stays as written.
    QCOMPARE(readingMarkdown(u"So $a$.\n"_s), u"So $a$.\n"_s);
}

void TestNoteScan::tickingARepeatingTaskWritesTheNext()
{
    const QString note = u"# Chores\n\n- [ ] Water @weekly @due 2026-10-28\n- [ ] Sweep\n"_s;
    const std::optional<QString> ticked = setTaskDone(note, 3, true, {}, QDate(2026, 10, 28));
    QVERIFY(ticked);
    QCOMPARE(*ticked, u"# Chores\n\n- [ ] Water @weekly @due 2026-11-04\n"
                      "- [x] Water @weekly @due 2026-10-28 @done 2026-10-28\n- [ ] Sweep\n"_s);
    // The editor's edit for the same: the line's stretch, and what replaces it.
    const TickEdit edit = tickedLineAt(note, note.indexOf(u"[ ] Water"_s) + 1, QDate(2026, 10, 28));
    QCOMPARE(edit.start, note.indexOf(u"- [ ] Water"_s));
    QCOMPARE(edit.end, note.indexOf(u"\n- [ ] Sweep"_s));
    QVERIFY(edit.text.startsWith(u"- [ ] Water @weekly @due 2026-11-04\n- [x] Water"_s));
    // Unticking only unticks, and takes away the day it was done.
    QCOMPARE(*setTaskDone(*ticked, 4, false, {}, QDate(2026, 10, 28)),
             u"# Chores\n\n- [ ] Water @weekly @due 2026-11-04\n"
             "- [ ] Water @weekly @due 2026-10-28\n- [ ] Sweep\n"_s);
}

void TestNoteScan::cyclesACheckbox()
{
    const QDate today(2026, 11, 30);
    const auto cycled = [&today](const QString &note) {
        const std::optional<TickEdit> edit = cycledLineAt(note, 3, today);
        return edit ? QString(note).replace(edit->start, edit->end - edit->start, edit->text)
                    : QString();
    };
    QCOMPARE(cycled(u"- [ ] Rope\n"_s), u"- [x] Rope @done 2026-11-30\n"_s);
    QCOMPARE(cycled(u"- [x] Rope @done 2026-11-29\n"_s), u"- [-] Rope @cancelled 2026-11-30\n"_s);
    QCOMPARE(cycled(u"- [-] Rope @cancelled 2026-11-29\n"_s), u"- [ ] Rope\n"_s);
    // Cancelled in words, it is cancelled whatever its box says, and opens.
    QCOMPARE(cycled(u"- [ ] Rope @cancelled 2026-11-29\n"_s), u"- [ ] Rope\n"_s);
    QCOMPARE(cycled(u"- [x] Rope @cancelled 2026-11-29\n"_s), u"- [ ] Rope\n"_s);
    QVERIFY(cycled(u"Just words\n"_s).isEmpty());
    QCOMPARE(setTaskCycled(u"# Hi\n- [ ] Rope\n"_s, 2, u"Rope"_s, today),
             std::optional(u"# Hi\n- [x] Rope @done 2026-11-30\n"_s));
}

void TestNoteScan::foldsAHeadingsSection()
{
    const QString body = u"# One\nIntro.\n\n## Sub\nUnder sub.\n\n# Two\nUnder two.\n\n"
                         "## Empty\n\n## Notes\nText.\n\nPart\n----\nPart text.\n\n# Notes\n"_s;
    const QList<Heading> headings = headingsOf(body);
    QCOMPARE(headingKeys(headings), (QStringList{u"One"_s, u"Sub"_s, u"Two"_s, u"Empty"_s,
                                                 u"Notes"_s, u"Part"_s, u"Notes (2)"_s}));
    const auto hidden = [&](qsizetype index) {
        const auto [start, end] = sectionOf(body, headings, index);
        return body.sliced(start, end - start);
    };
    // To the next heading at its level or above, its own subheadings included.
    QCOMPARE(hidden(0), u"Intro.\n\n## Sub\nUnder sub.\n"_s);
    QCOMPARE(hidden(1), u"Under sub.\n"_s);
    QCOMPARE(hidden(2).left(11), u"Under two.\n"_s);
    QVERIFY(hidden(2).endsWith(u"Part text.\n"_s));
    // Blank lines alone fold nothing; an underlined heading keeps its underline; the last runs
    // to the end.
    QCOMPARE(hidden(3), QString());
    QCOMPARE(hidden(5), u"Part text.\n"_s);
    QCOMPARE(hidden(6), QString());
}

void TestNoteScan::findsListItemsToFold()
{
    const QString body = u"- [ ] Plan the trip\n    - [ ] book train\n\n    - [x] pack\n\n"
                         u"- Ideas\n  more about it\n- [ ] Call Soren\n1. First\n   1. Sub\n"
                         u"```\n- [ ] in code\n    - not a list\n```\n- Plan the trip\n  again\n"_s;
    const QList<ListFold> folds = listFolds(body);
    QStringList keys;
    for (const ListFold &fold : folds)
        keys.append(fold.key);
    QCOMPARE(keys, (QStringList{u"- Plan the trip"_s, u"- Ideas"_s, u"- First"_s,
                                u"- Plan the trip (2)"_s}));
    // Its lines under it, blank ones between taken in, the blank one after left.
    const ListFold &trip = folds.first();
    QCOMPARE(trip.position, 0);
    QCOMPARE(body.mid(trip.start, trip.end - trip.start),
             u"    - [ ] book train\n\n    - [x] pack\n"_s);
    QCOMPARE(body.mid(folds.at(1).start, folds.at(1).end - folds.at(1).start),
             u"  more about it\n"_s);
    QVERIFY(listFolds(u"- one\n- two\n"_s).isEmpty());
    // A heading's key is never an item's too.
    const QList<ListFold> beside =
        listFolds(u"- draft\n  under it\n"_s, {u"- draft"_s, u"- draft (2)"_s});
    QCOMPARE(beside.size(), 1);
    QCOMPARE(beside.first().key, u"- draft (3)"_s);
}

void TestNoteScan::readsCancelledToDos()
{
    const NoteScan scan =
        scanNote(u"- [-] Fair\n- [ ] Rope @cancelled 2026-11-29\n- [x] Lamp\n- [ ] Oil\n"_s);
    QCOMPARE(scan.tasks.size(), 4);
    QVERIFY(scan.tasks.at(0).cancelled && !scan.tasks.at(0).done);
    QVERIFY(scan.tasks.at(1).cancelled && !scan.tasks.at(1).done);
    QVERIFY(!scan.tasks.at(2).cancelled && scan.tasks.at(2).done);
    QVERIFY(!scan.tasks.at(3).cancelled && !scan.tasks.at(3).done);
    // Read, a cancelled one is its words struck through, after a mark the reader draws as its box.
    QCOMPARE(readingMarkdown(u"- [-] Fair @cancelled 2026-11-29\n"_s),
             u"- \\[-\\] ~~Fair 🚫 Nov 29~~\n"_s);
    // Said cancelled in words, it is drawn as cancelled too.
    QCOMPARE(readingMarkdown(u"- [ ] Rope @cancelled 2026-11-29\n"_s),
             u"- \\[-\\] ~~Rope 🚫 Nov 29~~\n"_s);
    // A marker in a code span counts for both, as the scan reads the line as written.
    const QString coded = u"- [ ] Explain `@cancelled 2026-11-29` here\n"_s;
    QCOMPARE(scanNote(coded).tasks.first().cancelled,
             readingMarkdown(coded).startsWith(u"- \\[-\\] ~~"_s));
    const QString ending = u"- [ ] Document `mark @cancelled 2026-11-29`\n"_s;
    QCOMPARE(scanNote(ending).tasks.first().cancelled,
             readingMarkdown(ending).startsWith(u"- \\[-\\] ~~"_s));
}

void TestNoteScan::takesTagsOutOfWords()
{
    QCOMPARE(withoutTags(u"Fares for act two #ashfall/act-two #money"_s), u"Fares for act two"_s);
    QCOMPARE(withoutTags(u"#calls Call #cast/lead Soren"_s), u"Call Soren"_s);
    QCOMPARE(withoutTags(u"Tidy #notes/ up"_s), u"Tidy up"_s);
    QCOMPARE(withoutTags(u"Use #/ as the separator"_s), u"Use #/ as the separator"_s);
    // A link's heading and a code span are words, as the scan reads them.
    QCOMPARE(withoutTags(u"Read [spec](#overview) #docs"_s), u"Read [spec](#overview)"_s);
    QCOMPARE(withoutTags(u"Fix `#include` order"_s), u"Fix `#include` order"_s);
}

QTEST_GUILESS_MAIN(TestNoteScan)
#include "tst_notescan.moc"
