#include "HtmlToMarkdown.h"

#include <QFontInfo>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextList>
#include <QTextTable>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace jot {

namespace {

/// Text as Markdown would otherwise read as marks.
QString escaped(QString text)
{
    static const QRegularExpression marks(uR"(([\\`*\[\]]))"_s);
    return text.replace(marks, uR"(\\1)"_s);
}

bool isCode(const QTextCharFormat &format)
{
    if (format.fontFixedPitch())
        return true;
    // Qt gives <code> the system's fixed font by name; a page may name its own.
    const QStringList families = format.fontFamilies().toStringList();
    static const QRegularExpression mono(u"mono|courier|consol"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    return !families.isEmpty() &&
           (QFontInfo(format.font()).fixedPitch() || mono.match(families.join(u',')).hasMatch());
}

/// `text` between `mark`s, the spaces at its ends kept outside, as emphasis must hug words.
/// A hard break while a block is written, as Qt reads <br>, so emphasis stays clear of it and
/// one at the block's end can be dropped. QChar::isSpace() counts it.
constexpr QChar kBreak = QChar::LineSeparator;

bool isOuter(QChar c)
{
    return c.isSpace();
}

QString wrapped(const QString &text, const QString &mark)
{
    qsizetype first = 0;
    while (first < text.size() && isOuter(text.at(first)))
        ++first;
    qsizetype last = text.size();
    while (last > first && isOuter(text.at(last - 1)))
        --last;
    if (first == last)
        return text;
    return text.first(first) + mark + text.sliced(first, last - first) + mark + text.mid(last);
}

/// A block's words as Markdown, with its emphasis, code and links; a heading's or a table
/// header's own boldness left out with `heading`.
QString inlineMarkdown(const QTextBlock &block, bool inTable, bool heading = false)
{
    QString out;
    QString href;
    QString link;
    const auto closeLink = [&] {
        if (!href.isEmpty())
            out += u"[%1](%2)"_s.arg(link, href);
        href.clear();
        link.clear();
    };
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment fragment = it.fragment();
        const QTextCharFormat format = fragment.charFormat();
        QString piece;
        if (format.isImageFormat()) {
            const QString source = format.toImageFormat().name();
            if (source.startsWith(u"http://") || source.startsWith(u"https://"))
                piece = u"![](%1)"_s.arg(source);
        } else {
            QString text = fragment.text();
            text.replace(QChar::Nbsp, u' ');
            if (isCode(format)) {
                piece = wrapped(text.replace(QChar::LineSeparator, u' '), u"`"_s);
                // GFM reads a pipe as a cell's end even in code.
                if (inTable)
                    piece.replace(u'|', u"\\|"_s);
            } else {
                piece = escaped(text);
                // A line break within a block is a hard break in Markdown, but a space in a
                // table's cell or a heading, which must stay on one line.
                if (inTable || heading)
                    piece.replace(kBreak, u' ');
                if (inTable)
                    piece.replace(u'|', u"\\|"_s);
                if (format.fontStrikeOut())
                    piece = wrapped(piece, u"~~"_s);
                if (format.fontItalic())
                    piece = wrapped(piece, u"*"_s);
                if (!heading && format.fontWeight() >= QFont::DemiBold)
                    piece = wrapped(piece, u"**"_s);
            }
        }
        const QString target = format.anchorHref();
        if (target != href)
            closeLink();
        if (!target.isEmpty() && !target.startsWith(u'#')) {
            href = target;
            link += piece;
        } else {
            out += piece;
        }
    }
    closeLink();
    // Breaks at the block's ends break nothing.
    while (!out.isEmpty() && isOuter(out.back()))
        out.chop(1);
    while (!out.isEmpty() && isOuter(out.front()))
        out.remove(0, 1);
    return out.replace(kBreak, u"\\\n"_s);
}

QString tableMarkdown(QTextTable *table)
{
    QStringList rows;
    for (int row = 0; row < table->rows(); ++row) {
        QStringList cells;
        for (int column = 0; column < table->columns(); ++column) {
            const QTextTableCell cell = table->cellAt(row, column);
            QStringList lines;
            for (auto it = cell.begin(); !it.atEnd(); ++it) {
                // A header cell's own boldness is the header's.
                if (const QTextBlock block = it.currentBlock(); block.isValid())
                    lines.append(inlineMarkdown(block, true, row == 0).trimmed());
            }
            cells.append(lines.join(u' ').trimmed());
        }
        rows.append(u"| "_s + cells.join(u" | "_s) + u" |"_s);
        if (row == 0)
            rows.append(u"|"_s + QStringList(table->columns(), u" --- "_s).join(u'|') + u"|"_s);
    }
    return rows.join(u'\n');
}

} // namespace

bool isWebAddress(const QString &text)
{
    static const QRegularExpression address(uR"(^https?://\S+$)"_s);
    return address.match(text.trimmed()).hasMatch();
}

QString htmlToMarkdown(const QString &html)
{
    // An editor's own copy, or text in its colors only, is better pasted as the plain text.
    static const QRegularExpression structure(
        uR"(<(h[1-6]|li|a\s|strong|b|em|i|table|blockquote|pre|code|del|s|strike|hr)[\s>/])"_s,
        QRegularExpression::CaseInsensitiveOption);
    if (html.contains(u"qrichtext"_s) || !structure.match(html).hasMatch())
        return {};
    // Older Qt reads only <s> as struck through.
    static const QRegularExpression struck(uR"(<(/?)(?:del|strike)\b)"_s,
                                           QRegularExpression::CaseInsensitiveOption);
    QTextDocument document;
    document.setHtml(QString(html).replace(struck, u"<\\1s"_s));

    QStringList blocks;
    bool inCode = false;
    bool lastWasItem = false;
    const QTextList *outerList = nullptr;
    const auto add = [&](const QString &text, const QTextList *list = nullptr) {
        // Items of one list stay together, with those nested in them; anything else, and
        // another list, gets a blank line before it.
        const bool outer = list && list->format().indent() <= 1;
        const bool together = list && lastWasItem && (!outer || list == outerList);
        if (!blocks.isEmpty() && !together)
            blocks.append(QString());
        blocks.append(text);
        lastWasItem = list;
        if (outer)
            outerList = list;
    };
    QTextFrame *root = document.rootFrame();
    for (auto it = root->begin(); !it.atEnd(); ++it) {
        if (auto *table = qobject_cast<QTextTable *>(it.currentFrame())) {
            if (inCode) {
                blocks.append(u"```"_s);
                inCode = false;
            }
            add(tableMarkdown(table));
            continue;
        }
        const QTextBlock block = it.currentBlock();
        if (!block.isValid())
            continue;
        const QTextBlockFormat format = block.blockFormat();
        // Preformatted lines, as <pre> makes, are a code block.
        if (format.nonBreakableLines()) {
            if (!inCode) {
                add(u"```"_s);
                inCode = true;
            }
            blocks.append(block.text());
            continue;
        }
        if (inCode) {
            blocks.append(u"```"_s);
            inCode = false;
        }
        if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            add(u"---"_s);
            continue;
        }
        const int level = format.headingLevel();
        const QString text = inlineMarkdown(block, false, level > 0).trimmed();
        if (text.isEmpty())
            continue;
        QString prefix;
        QTextList *list = level > 0 ? nullptr : block.textList();
        if (level > 0) {
            prefix = QString(level, u'#') + u' ';
        } else if (list) {
            const QTextListFormat listFormat = list->format();
            prefix = QString(2 * std::max(0, listFormat.indent() - 1), u' ');
            const auto style = listFormat.style();
            const bool numbered = style == QTextListFormat::ListDecimal ||
                                  style == QTextListFormat::ListLowerAlpha ||
                                  style == QTextListFormat::ListUpperAlpha ||
                                  style == QTextListFormat::ListLowerRoman ||
                                  style == QTextListFormat::ListUpperRoman;
            prefix += numbered ? u"%1. "_s.arg(list->itemNumber(block) + 1) : u"- "_s;
            if (format.marker() == QTextBlockFormat::MarkerType::Checked)
                prefix += u"[x] "_s;
            else if (format.marker() == QTextBlockFormat::MarkerType::Unchecked)
                prefix += u"[ ] "_s;
        }
        if (const int quote = format.intProperty(QTextFormat::BlockQuoteLevel); quote > 0)
            prefix = QString(quote, u'>') + u' ' + prefix;
        add(prefix + text, list);
    }
    if (inCode)
        blocks.append(u"```"_s);
    return blocks.join(u'\n').trimmed();
}

} // namespace jot
