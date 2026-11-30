#include "HtmlToMarkdown.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestHtmlToMarkdown : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void writesAPageAsMarkdown();
    void writesTablesAndCode();
    void keepsPrivateUseCharacters();
    void leavesPlainTextToBePastedAsItIs();
    void knowsWebAddresses();
};

void TestHtmlToMarkdown::writesAPageAsMarkdown()
{
    const QString html =
        u"<h2>Packing<br><b>list</b></h2><p>Bring <b>rope</b>, <i>a lamp</i> and "
        u"<a href=\"https://example.org/oil\">some <b>oil</b></a>; not <code>gas*</code> or "
        u"<del>fuel</del>.</p><ul><li>one</li><li>two<ul><li>nested</li></ul></li></ul>"
        u"<ol><li>first</li><li>second</li></ol><blockquote><p>Said so.</p></blockquote>"
        u"<hr><p>A [bracket] and *star*.</p><p>one<br>two</p><p><b>bold<br></b> end<br></p>"_s;
    QCOMPARE(htmlToMarkdown(html),
             u"## Packing list\n\n"
             u"Bring **rope**, *a lamp* and [some **oil**](https://example.org/oil); not `gas*` "
             u"or ~~fuel~~.\n\n"
             u"- one\n- two\n  - nested\n\n1. first\n2. second\n\n> Said so.\n\n---\n\n"
             u"A \\[bracket\\] and \\*star\\*.\n\none\\\ntwo\n\n**bold**\\\nend"_s);
}

void TestHtmlToMarkdown::writesTablesAndCode()
{
    const QString html = u"<table><tr><th>Name</th><th>Note</th></tr>"
                         u"<tr><td>Mara</td><td>a | b<br>c <code>x|y</code></td></tr></table>"
                         u"<pre>int x = 1;\nreturn *x;</pre>"_s;
    QCOMPARE(htmlToMarkdown(html),
             u"| Name | Note |\n| --- | --- |\n| Mara | a \\| b c `x\\|y` |\n\n"
             u"```\nint x = 1;\nreturn *x;\n```"_s);
}

void TestHtmlToMarkdown::keepsPrivateUseCharacters()
{
    // An icon font's character is text, not a line break.
    const QString icon(QChar(0xE000));
    QCOMPARE(htmlToMarkdown(u"<p><b>Star</b> %1 here</p>"_s.arg(icon)),
             u"**Star** %1 here"_s.arg(icon));
}

void TestHtmlToMarkdown::leavesPlainTextToBePastedAsItIs()
{
    // An editor's text in its own colors, and Qt's own copies, are pasted as plain text.
    QVERIFY(htmlToMarkdown(u"<div><span style=\"color:#f00\">**bold**</span></div>"_s).isEmpty());
    QVERIFY(
        htmlToMarkdown(u"<meta name=\"qrichtext\" content=\"1\" /><p><b>x</b></p>"_s).isEmpty());
}

void TestHtmlToMarkdown::knowsWebAddresses()
{
    QVERIFY(isWebAddress(u"https://example.org/a?b=c "_s));
    QVERIFY(!isWebAddress(u"see https://example.org"_s));
    QVERIFY(!isWebAddress(u"example.org"_s));
}

QTEST_MAIN(TestHtmlToMarkdown)
#include "tst_htmltomarkdown.moc"
