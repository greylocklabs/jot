#include "MarkdownStyler.h"
#include "MathRenderer.h"

#include "jot/Callout.h"
#include "jot/Footnote.h"
#include "jot/ImageSize.h"
#include "jot/SlashCommand.h"
#include "jot/TaskLine.h"

#include "AppTheme.h"
#include "MarkdownHighlighter.h"
#include "VaultController.h"
#include "greylock/ui/Theme.h"

#include "jot/FrontMatter.h"
#include "jot/MarkdownEdit.h"
#include "jot/NoteTypes.h"
#include "jot/TextFind.h"
#include "jot/WritingStats.h"

#include <Sonnet/Speller>
#include <climits>

#include <QDateTime>
#include <QTextCursor>

#include <QTextBlock>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace jot {

MarkdownStyler::MarkdownStyler(QObject *parent)
    : QObject(parent), m_widthSettle(new QTimer(this)), m_flashEnd(new QTimer(this))
{
    m_flashEnd->setSingleShot(true);
    m_flashEnd->setInterval(500);
    connect(m_flashEnd, &QTimer::timeout, this, [this] {
        if (m_highlighter)
            m_highlighter->setFlash(-1, -1);
    });
    m_widthSettle->setSingleShot(true);
    m_widthSettle->setInterval(150);
    connect(m_widthSettle, &QTimer::timeout, this, &MarkdownStyler::applyLook);
    if (VaultController *vault = VaultController::instance()) {
        // What a type allows changes with the types, and what a link leads to with the notes.
        const auto checkAgain = [this] {
            m_typeCheckedHead.clear();
            m_typeProblems.clear();
            readFrontMatter();
        };
        connect(vault, &VaultController::typesChanged, this, checkAgain);
        connect(vault, &VaultController::notesChanged, this, checkAgain);
    }
    connect(greylock::ui::Theme::instance(), &greylock::ui::Theme::changed, this,
            &MarkdownStyler::applyLook);
}

MarkdownStyler::~MarkdownStyler() = default;

void MarkdownStyler::setSpellcheck(bool on)
{
    if (m_spellcheck == on)
        return;
    m_spellcheck = on;
    applySpelling();
    Q_EMIT spellingChanged();
}

void MarkdownStyler::setLanguage(const QString &language)
{
    if (m_language == language)
        return;
    m_language = language;
    applySpelling();
    Q_EMIT spellingChanged();
}

void MarkdownStyler::applySpelling()
{
    if (m_spellcheck && !m_speller)
        m_speller = std::make_unique<Sonnet::Speller>();
    if (m_speller) {
        // A language with no dictionary here falls back to the desktop's.
        const QString wanted = QString(m_language).replace(u'-', u'_');
        m_speller->setLanguage(!wanted.isEmpty() && m_speller->availableLanguages().contains(wanted)
                                   ? wanted
                                   : m_speller->defaultLanguage());
    }
    if (m_highlighter)
        m_highlighter->setSpeller(
            m_spellcheck && m_speller && m_speller->isValid() ? m_speller.get() : nullptr);
}

QVariantMap MarkdownStyler::misspelledAt(int position) const
{
    if (!m_highlighter || !m_spellcheck || !m_speller)
        return {};
    const auto [start, end] = m_highlighter->misspelledAt(position);
    if (start < 0)
        return {};
    const QString word = m_document->textDocument()->toPlainText().mid(start, end - start);
    return {{u"start"_s, start},
            {u"end"_s, end},
            {u"word"_s, word},
            {u"suggestions"_s, m_speller->suggest(word).mid(0, 6)}};
}

void MarkdownStyler::acceptWord(const QString &word, bool forNow)
{
    if (!m_speller)
        return;
    if (forNow)
        m_speller->addToSession(word);
    else
        m_speller->addToPersonal(word);
    if (m_highlighter)
        m_highlighter->rehighlight();
}

void MarkdownStyler::setDocument(QQuickTextDocument *document)
{
    if (m_document == document)
        return;
    delete m_highlighter;
    m_highlighter = nullptr;
    m_document = document;
    if (document && document->textDocument()) {
        m_highlighter = new MarkdownHighlighter(document->textDocument());
        m_highlighter->setResolver([](const QString &target) {
            VaultController *vault = VaultController::instance();
            return vault ? vault->attachmentPath(target) : QString();
        });
        m_highlighter->setAmbiguity([](const QString &target) {
            VaultController *vault = VaultController::instance();
            return vault && !vault->ambiguousTargets(target).isEmpty();
        });
        applyLook();
        m_highlighter->setSourceMode(m_sourceMode);
        m_highlighter->setCursorPosition(m_cursorPosition);
        m_highlighter->setCursorLineDrawn(m_cursorLineDrawn);
        m_highlighter->setEmbedOpen(m_embedOpen);
        m_highlighter->setFocusMode(m_focusMode);
        m_highlighter->setFoldComments(m_foldComments);
        m_highlighter->setAttachmentShows(m_attachmentShows);
        applySpelling();
        connect(document->textDocument(), &QTextDocument::contentsChanged, this,
                &MarkdownStyler::scheduleImages);
        connect(document->textDocument(), &QTextDocument::contentsChanged, this,
                &MarkdownStyler::readFrontMatter);
        // Swapping a note in can leave the TextEdit's record of what it drew wrong, so that it
        // draws little or none of the new text; it starts that record over once the swap is done.
        redrawAll();
    }
    // Said at once, or a note with nothing to fold would keep the last note's arrows.
    const bool hadFolds = !m_folds.isEmpty();
    m_folds.clear();
    m_foldRanges.clear();
    m_typeCheckedHead.clear();
    m_typeProblems.clear();
    Q_EMIT documentChanged();
    if (hadFolds)
        Q_EMIT foldsChanged();
    // At once rather than scheduled: the images' places belong to the old text, and asking
    // the new text for them, as the editor would before the update came, reaches past it.
    Q_EMIT imagesChanged();
    scheduleImages();
    readFrontMatter();
}

void MarkdownStyler::readFrontMatter()
{
    findClosingFence();
    QVariantMap keys;
    QVariantList problems;
    if (m_document && m_document->textDocument()) {
        const QString text = m_document->textDocument()->toPlainText();
        const NoteParts parts = splitFrontMatter(text);
        if (parts.hasFrontMatter)
            keys = jot::readFrontMatter(parts.frontMatter);
        QList<FrontMatterProblem> found = jot::frontMatterProblems(text);
        // Checking a type asks the index about each link, so it is done again only when the
        // front matter changes, not on every edit to the body below it.
        const QString head = text.first(parts.body.data() - text.data());
        if (head != m_typeCheckedHead) {
            m_typeCheckedHead = head;
            m_typeProblems.clear();
            if (const VaultController *vault = VaultController::instance();
                vault && parts.hasFrontMatter) {
                m_typeProblems =
                    noteTypeProblems(head, vault->types(), [vault](const QString &target) {
                        return vault->typeOfLink(target);
                    });
            }
        }
        found += m_typeProblems;
        std::ranges::stable_sort(found, {}, &FrontMatterProblem::line);
        for (const FrontMatterProblem &problem : std::as_const(found))
            problems.append(
                QVariantMap{{u"line"_s, problem.line}, {u"message"_s, problem.message}});
    }
    QVariantList properties;
    int bodyStart = 0;
    if (m_document && m_document->textDocument()) {
        const QString text = m_document->textDocument()->toPlainText();
        const NoteParts parts = splitFrontMatter(text);
        bodyStart = int(parts.body.data() - text.data());
        // The blank line Jot writes after front matter goes with it, out of sight behind the
        // properties.
        if (parts.hasFrontMatter && parts.body.startsWith(u'\n'))
            bodyStart += 1;
        else if (parts.hasFrontMatter && parts.body.startsWith(u"\r\n"))
            bodyStart += 2;
        const VaultController *vault = VaultController::instance();
        for (const PropertyRow &row : propertyRows(text, vault ? vault->types() : NoteTypes()))
            properties.append(propertyMap(row));
    }
    if (keys == m_frontMatter && problems == m_frontMatterProblems && properties == m_properties &&
        bodyStart == m_bodyStart)
        return;
    const bool moved = bodyStart != m_bodyStart;
    m_frontMatter = keys;
    m_frontMatterProblems = problems;
    m_properties = properties;
    m_bodyStart = bodyStart;
    Q_EMIT frontMatterChanged();
    if (moved && m_hideFrontMatter)
        applyFolds();
}

QVariantMap MarkdownStyler::propertyMap(const PropertyRow &row) const
{
    const auto shown = [&row](const QString &item) {
        // A link with a comma keeps its brackets, so the list's commas stay apart from it.
        if (row.property && row.property->kind == TypeProperty::Kind::Link && !item.contains(u','))
            return linkValueText(item);
        return item;
    };
    // What is wrong with the value, as the warnings above the note say it.
    QString problem;
    for (const FrontMatterProblem &each : m_typeProblems) {
        if (row.line > 0 && each.line == row.line)
            problem = each.message;
    }
    QString kind = u"text"_s;
    QString value;
    if (row.value.typeId() == QMetaType::QStringList) {
        QStringList items;
        for (const QString &item : row.value.toStringList())
            items.append(shown(item));
        value = listText(items);
        kind = u"list"_s;
    } else {
        // A value on the lines below its key, kept as written with its indent, is nested.
        const QString raw = row.value.toString();
        value = shown(raw);
        if (raw.contains(u'\n') || (!raw.isEmpty() && raw.front().isSpace()))
            kind = u"nested"_s;
    }
    if (row.key == u"type")
        kind = u"type"_s;
    else if (row.property && kind != u"nested")
        kind = kindName(row.property->kind);
    return {{u"key"_s, row.key},
            {u"kind"_s, kind},
            {u"typed"_s, row.property.has_value()},
            {u"present"_s, row.value.isValid()},
            {u"list"_s, row.property ? row.property->list : kind == u"list"},
            {u"choices"_s, row.property ? row.property->choices : QStringList()},
            {u"linkType"_s, row.property ? row.property->linkType : QString()},
            {u"value"_s, value},
            {u"problem"_s, problem}};
}

void MarkdownStyler::redrawAll()
{
    QObject *edit = m_document ? m_document->parent() : nullptr;
    if (edit && edit->metaObject()->indexOfMethod("q_invalidate()") >= 0)
        QMetaObject::invokeMethod(edit, "q_invalidate", Qt::QueuedConnection);
}

void MarkdownStyler::setHideFrontMatter(bool hide)
{
    if (m_hideFrontMatter == hide)
        return;
    m_hideFrontMatter = hide;
    applyFolds();
    // Once the lines are hidden, so what follows it, as the line numbers, sees them as they are.
    Q_EMIT hideFrontMatterChanged();
    // The lines below moved, and the pictures drawn over them with them.
    Q_EMIT imagesChanged();
}

void MarkdownStyler::flash(int start, int end)
{
    if (!m_highlighter)
        return;
    m_highlighter->setFlash(start, end);
    m_flashEnd->start();
}

void MarkdownStyler::setMatches(const QVariantList &positions)
{
    if (!m_highlighter)
        return;
    QList<int> at;
    at.reserve(positions.size());
    for (const QVariant &position : positions)
        at.append(position.toInt());
    m_highlighter->setMatches(at);
}

QVariantList MarkdownStyler::findAll(const QString &needle, bool matchCase, bool wholeWords) const
{
    QVariantList starts;
    if (!m_document || !m_document->textDocument())
        return starts;
    const QString text = m_document->textDocument()->toPlainText();
    for (const qsizetype start : jot::findAll(text, needle, matchCase, wholeWords))
        starts.append(int(start));
    return starts;
}

void MarkdownStyler::setFound(const QVariantList &starts, int length, int current)
{
    if (!m_highlighter)
        return;
    QList<int> at;
    at.reserve(starts.size());
    for (const QVariant &start : starts)
        at.append(start.toInt());
    m_highlighter->setFound(at, length, current);
}

int MarkdownStyler::replaceAll(const QVariantList &starts, int length, const QString &text)
{
    if (!m_document || !m_document->textDocument() || starts.isEmpty())
        return 0;
    QList<int> at;
    for (const QVariant &start : starts)
        at.append(start.toInt());
    std::ranges::sort(at, std::greater<>());
    QTextCursor cursor(m_document->textDocument());
    cursor.beginEditBlock();
    // From the end, so each start is still where it was found.
    for (const int start : std::as_const(at)) {
        cursor.setPosition(start);
        cursor.setPosition(start + length, QTextCursor::KeepAnchor);
        cursor.insertText(text);
    }
    cursor.endEditBlock();
    return int(at.size());
}

void MarkdownStyler::replace(int start, int end, const QString &text)
{
    if (!m_document || !m_document->textDocument())
        return;
    QTextCursor cursor(m_document->textDocument());
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    cursor.insertText(text);
}

bool MarkdownStyler::resizeImage(int position, int width)
{
    if (!m_document || !m_document->textDocument() || width <= 0)
        return false;
    static const QRegularExpression picture(uR"(^\s*!\[([^\]]*)\]\()"_s);
    const QTextBlock block = m_document->textDocument()->findBlock(position);
    const QRegularExpressionMatch m = picture.match(block.text());
    if (!m.hasMatch())
        return false;
    const int start = block.position() + int(m.capturedStart(1));
    replace(start, start + int(m.capturedLength(1)), withImageWidth(m.captured(1), width));
    return true;
}

int MarkdownStyler::retargetLinks(const QString &target, const QString &to)
{
    if (!m_document || !m_document->textDocument())
        return 0;
    QTextDocument *document = m_document->textDocument();
    // As links are rewritten anywhere: in prose only, never in code or front matter.
    const QString text = document->toPlainText();
    const QStringView body = splitFrontMatter(text).body;
    int count = 0;
    const QString rewritten = rewriteLinks(body, [&](const QString &raw) -> std::optional<QString> {
        if (raw != target)
            return std::nullopt;
        ++count;
        return to;
    });
    if (count == 0)
        return 0;
    const markdownedit::Edit edit =
        markdownedit::difference(text, text.first(body.data() - text.data()) + rewritten, 0, 0);
    QTextCursor cursor(document);
    cursor.beginEditBlock();
    cursor.setPosition(int(edit.start));
    cursor.setPosition(int(edit.end), QTextCursor::KeepAnchor);
    cursor.insertText(edit.text);
    cursor.endEditBlock();
    return count;
}

void MarkdownStyler::findClosingFence()
{
    int found = -1;
    QString mark;
    if (m_document && m_document->textDocument()) {
        const QTextDocument *document = m_document->textDocument();
        const QTextBlock first = document->firstBlock();
        // Opened as the highlighter reads it: a first line of `---` alone, a byte order mark
        // before it aside.
        const bool opens = first.text() == u"---" || first.text() == u"\uFEFF---";
        for (QTextBlock block = first.next(); opens && block.isValid(); block = block.next()) {
            const QString line = block.text().trimmed();
            if (line != u"---" && line != u"...")
                continue;
            if (!block.contains(m_cursorPosition)) {
                found = block.position() + int(block.text().indexOf(line));
                mark = line;
            }
            break;
        }
    }
    if (found == m_closingFence && mark == m_closingFenceMark)
        return;
    m_closingFence = found;
    m_closingFenceMark = mark;
    Q_EMIT closingFenceChanged();
}

int MarkdownStyler::lineAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return -1;
    return m_document->textDocument()->findBlock(position).blockNumber();
}

int MarkdownStyler::lineStart(int line) const
{
    if (!m_document || !m_document->textDocument())
        return 0;
    const QTextDocument *text = m_document->textDocument();
    const QTextBlock block = text->findBlockByNumber(line);
    return block.isValid() ? block.position() : text->characterCount() - 1;
}

bool MarkdownStyler::tidyTaskLine(int line)
{
    QTextDocument *document = m_document ? m_document->textDocument() : nullptr;
    const QTextBlock block = document ? document->findBlockByNumber(line) : QTextBlock();
    // Code and front matter are kept as written, a to-do shown there as an example too.
    if (!block.isValid() ||
        MarkdownHighlighter::kindOf(block.userState()) != MarkdownHighlighter::Normal)
        return false;
    const std::optional<QString> tidied = tidiedTaskLine(block.text(), QDate::currentDate());
    if (!tidied)
        return false;
    QTextCursor cursor(block);
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    cursor.insertText(*tidied);
    return true;
}

QVariantMap MarkdownStyler::linkTargetAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const std::optional<markdownedit::LinkTargetQuery> query =
        markdownedit::linkTargetAt(m_document->textDocument()->toPlainText(), position);
    if (!query)
        return {};
    return {{u"start"_s, int(query->start)}, {u"text"_s, query->text}};
}

QVariantMap MarkdownStyler::emojiAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const std::optional<markdownedit::EmojiQuery> query =
        markdownedit::emojiAt(m_document->textDocument()->toPlainText(), position);
    if (!query)
        return {};
    return {{u"start"_s, int(query->start)}, {u"text"_s, query->text}};
}

QVariantMap MarkdownStyler::markerAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const std::optional<markdownedit::EmojiQuery> query =
        markdownedit::markerAt(m_document->textDocument()->toPlainText(), position);
    if (!query)
        return {};
    return {{u"start"_s, int(query->start)}, {u"text"_s, query->text}};
}

QVariantMap MarkdownStyler::footnoteAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const QTextBlock block = m_document->textDocument()->findBlock(position);
    const std::optional<FootnoteQuery> query =
        jot::footnoteAt(block.text(), position - block.position());
    if (!query)
        return {};
    return {{u"start"_s, block.position() + int(query->start)}, {u"text"_s, query->text}};
}

QVariantMap MarkdownStyler::slashAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const QTextBlock block = m_document->textDocument()->findBlock(position);
    // Code, math and front matter keep their slashes.
    if (!block.isValid() || position < m_bodyStart ||
        MarkdownHighlighter::kindOf(block.userState()) != MarkdownHighlighter::Normal)
        return {};
    const std::optional<SlashQuery> query = jot::slashAt(block.text(), position - block.position());
    if (!query)
        return {};
    // Nor inside math within a line.
    for (const auto &[start, end] : inlineMath(block.text())) {
        if (query->start >= start && query->start < end)
            return {};
    }
    return {{u"start"_s, block.position() + int(query->start)}, {u"text"_s, query->text}};
}

QVariantList MarkdownStyler::footnoteSuggestions(const QString &typed) const
{
    QVariantList suggestions;
    if (!m_document || !m_document->textDocument())
        return suggestions;
    QStringList seen;
    bool fenced = false;
    const QHash<QString, QString> texts =
        footnoteDefinitions(m_document->textDocument()->toPlainText());
    for (QTextBlock block = m_document->textDocument()->begin(); block.isValid();
         block = block.next()) {
        const QString text = block.text();
        if (text.trimmed().startsWith(u"```") || text.trimmed().startsWith(u"~~~"))
            fenced = !fenced;
        const std::optional<FootnoteDefinition> note =
            fenced ? std::nullopt : readFootnoteDefinition(text);
        if (!note || !note->label.startsWith(typed, Qt::CaseInsensitive) ||
            seen.contains(footnoteKey(note->label)))
            continue;
        seen.append(footnoteKey(note->label));
        suggestions.append(QVariantMap{{u"label"_s, note->label},
                                       {u"text"_s, texts.value(footnoteKey(note->label))}});
    }
    return suggestions;
}

QVariantMap MarkdownStyler::frontMatterAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const QTextDocument *document = m_document->textDocument();
    const QTextBlock first = document->firstBlock();
    if (first.text().trimmed() != u"---")
        return {};
    const QTextBlock here = document->findBlock(position);
    if (here.blockNumber() == 0)
        return {};
    // Within the fences only: a note that opens with a `---` rule and none after is all body.
    bool closed = false;
    for (QTextBlock block = first.next(); block.isValid(); block = block.next()) {
        const QString line = block.text().trimmed();
        if (line == u"---" || line == u"...") {
            if (block.blockNumber() <= here.blockNumber())
                return {};
            closed = true;
            break;
        }
    }
    if (!closed)
        return {};
    const QString before = here.text().left(position - here.position());
    // What was typed of a value ends at the cursor, so after a space nothing is being typed.
    const auto value = [&](const QString &key, QString typed) {
        while (!typed.isEmpty() && typed.front().isSpace())
            typed.remove(0, 1);
        if (!typed.isEmpty() && typed.back().isSpace())
            typed.clear();
        return QVariantMap{{u"kind"_s, u"value"_s},
                           {u"key"_s, key},
                           {u"text"_s, typed},
                           {u"start"_s, position - int(typed.size())}};
    };
    const qsizetype colon = before.indexOf(u':');
    if (colon < 0) {
        const QString trimmed = before.trimmed();
        // A list item: the value of the key above it.
        if (trimmed.startsWith(u'-') && (trimmed.size() == 1 || trimmed.at(1) == u' ')) {
            for (QTextBlock block = here.previous(); block.isValid() && block != first;
                 block = block.previous()) {
                const QString line = block.text();
                if (line.isEmpty() || line.front().isSpace() || line.startsWith(u'-'))
                    continue;
                const qsizetype at = line.indexOf(u':');
                if (at <= 0)
                    break;
                return value(line.left(at).trimmed(), before.mid(before.indexOf(u'-') + 1));
            }
            return {};
        }
        if (before.isEmpty() || before.front().isSpace() || before.contains(u' ') ||
            before.startsWith(u'#'))
            return {};
        return {{u"kind"_s, u"key"_s}, {u"text"_s, before}, {u"start"_s, int(here.position())}};
    }
    if (before.front().isSpace() || colon + 1 >= before.size() || before.at(colon + 1) != u' ')
        return {};
    const QString key = before.left(colon).trimmed();
    QString rest = before.mid(colon + 1);
    // In a list written on the line, the item after the last comma.
    if (rest.trimmed().startsWith(u'['))
        rest = rest.mid(qMax(rest.lastIndexOf(u','), rest.lastIndexOf(u'[')) + 1);
    return value(key, rest);
}

QStringList MarkdownStyler::languages() const
{
    // Spelling off has no speller to ask, so one is made for the question, once.
    if (m_speller)
        return m_speller->availableLanguages();
    static const QStringList installed = Sonnet::Speller().availableLanguages();
    return installed;
}

QVariantList MarkdownStyler::markerSuggestions(const QString &typed)
{
    QVariantList out;
    for (const MarkerSuggestion &each : jot::markerSuggestions(typed, QDate::currentDate()))
        out.append(QVariantMap{
            {u"text"_s, each.text}, {u"shown"_s, each.shown}, {u"detail"_s, each.detail}});
    return out;
}

QVariantMap MarkdownStyler::format(const QString &action, int from, int to, const QString &argument)
{
    using namespace markdownedit;
    if (!m_document || !m_document->textDocument())
        return {};
    QTextDocument *document = m_document->textDocument();
    const QString text = document->toPlainText();

    // Steps on the note as a whole run one after another, then land as one change.
    QString working = text;
    qsizetype start = from, end = to;
    const auto step = [&](const Edit &edit) {
        working.replace(edit.start, edit.end - edit.start, edit.text);
        start = edit.selectionStart;
        end = edit.selectionEnd;
    };
    static const QHash<QString, QString> markers{
        {u"bold"_s, u"**"_s}, {u"italic"_s, u"*"_s}, {u"strike"_s, u"~~"_s}, {u"code"_s, u"`"_s}};
    static const QHash<QString, LineStyle> styles{
        {u"bullet"_s, LineStyle::Bullet}, {u"numbered"_s, LineStyle::Numbered},
        {u"task"_s, LineStyle::Task},     {u"quote"_s, LineStyle::Quote},
        {u"h1"_s, LineStyle::Heading1},   {u"h2"_s, LineStyle::Heading2},
        {u"h3"_s, LineStyle::Heading3}};
    if (markers.contains(action)) {
        step(wrap(working, from, to, markers.value(action)));
    } else if (styles.contains(action)) {
        step(styleLines(working, from, to, styles.value(action)));
    } else if (action == u"newline" || action == u"indent" || action == u"outdent") {
        // A table takes the key first, then a list.
        const bool outdent = action == u"outdent";
        std::optional<Edit> edit =
            action == u"newline" ? newTableRow(working, from) : moveInTable(working, from, outdent);
        if (!edit)
            edit = action == u"newline" ? continueList(working, from, to)
                                        : indentList(working, from, to, outdent);
        // Then any lines: Tab indents a selection of them, Shift+Tab takes an indent off.
        if (!edit && action != u"newline")
            edit = indentLines(working, from, to, outdent, m_indentUnit, false);
        // On one line, Tab puts the indent in at the cursor, as typing it would.
        if (!edit && action == u"indent") {
            const QString typed = working.left(from) + m_indentUnit + working.mid(to);
            edit =
                difference(working, typed, from + m_indentUnit.size(), from + m_indentUnit.size());
        }
        if (!edit)
            return {};
        step(*edit);
    } else if (action == u"shiftRight" || action == u"shiftLeft") {
        // Vi's >> and <<: a list item nests, any other line takes or loses an indent.
        const bool outdent = action == u"shiftLeft";
        std::optional<Edit> edit = indentList(working, from, to, outdent);
        if (!edit)
            edit = indentLines(working, from, to, outdent, m_indentUnit, true);
        step(*edit);
    } else if (action == u"linkTarget") {
        const std::optional<Edit> edit = completeLinkTarget(
            working, from, argument.section(u'\n', 0, 0), argument.section(u'\n', 1));
        if (!edit)
            return {};
        step(*edit);
    } else if (action == u"table") {
        // In a table, however much of it is selected, the button lines it up.
        const std::optional<Edit> lined = formatTable(working, from, to);
        step(lined ? *lined : insertTable(working, from, to));
    } else if (action == u"link") {
        step(link(working, from, to));
    } else if (action == u"codeblock") {
        step(codeBlock(working, from, to));
    } else if (action == u"callout") {
        step(callout(working, from, to, argument.trimmed().isEmpty() ? u"NOTE"_s : argument));
    } else if (action == u"moveUp" || action == u"moveDown") {
        const std::optional<Edit> edit = moveBlock(working, from, to, action == u"moveUp");
        if (!edit)
            return {};
        step(*edit);
    } else if (action == u"raiseHeading" || action == u"lowerHeading") {
        const std::optional<Edit> edit = shiftHeading(working, from, action == u"raiseHeading");
        if (!edit)
            return {};
        step(*edit);
    } else {
        return {};
    }

    const Edit edit = difference(text, working, start, end);
    if (edit.start != edit.end || !edit.text.isEmpty()) {
        QTextCursor cursor(document);
        cursor.beginEditBlock();
        cursor.setPosition(int(edit.start));
        cursor.setPosition(int(edit.end), QTextCursor::KeepAnchor);
        cursor.insertText(edit.text);
        cursor.endEditBlock();
    }
    return {{u"start"_s, int(start)}, {u"end"_s, int(end)}};
}

void MarkdownStyler::setSourceMode(bool source)
{
    if (m_sourceMode == source)
        return;
    m_sourceMode = source;
    if (m_highlighter)
        m_highlighter->setSourceMode(source);
    Q_EMIT sourceModeChanged();
    applyFolds();
    // Images come and go with the styling.
    scheduleImages();
}

void MarkdownStyler::setAttachmentShows(const QVariantMap &shows)
{
    if (m_attachmentShows == shows)
        return;
    m_attachmentShows = shows;
    if (m_highlighter)
        m_highlighter->setAttachmentShows(shows);
    Q_EMIT attachmentShowsChanged();
    scheduleImages();
}

void MarkdownStyler::setFoldComments(bool fold)
{
    if (m_foldComments == fold)
        return;
    m_foldComments = fold;
    if (m_highlighter)
        m_highlighter->setFoldComments(fold);
    Q_EMIT foldCommentsChanged();
    scheduleImages();
}

QVariantList MarkdownStyler::comments() const
{
    QVariantList comments;
    if (!m_document || !m_document->textDocument())
        return comments;
    for (QTextBlock block = m_document->textDocument()->begin(); block.isValid();
         block = block.next()) {
        const auto *found = dynamic_cast<const MarkdownHighlighter::Inlines *>(block.userData());
        if (!found)
            continue;
        for (const auto &[at, text] : found->comments)
            comments.append(QVariantMap{{u"position"_s, block.position() + at}, {u"text"_s, text}});
    }
    return comments;
}

void MarkdownStyler::setFocusMode(bool focus)
{
    if (m_focusMode == focus)
        return;
    m_focusMode = focus;
    if (m_highlighter)
        m_highlighter->setFocusMode(focus);
    Q_EMIT focusModeChanged();
}

void MarkdownStyler::setEmbedOpen(bool open)
{
    if (m_embedOpen == open)
        return;
    m_embedOpen = open;
    if (m_highlighter)
        m_highlighter->setEmbedOpen(open);
    Q_EMIT embedOpenChanged();
    scheduleImages();
}

void MarkdownStyler::setCursorLineDrawn(bool drawn)
{
    if (m_cursorLineDrawn == drawn)
        return;
    m_cursorLineDrawn = drawn;
    if (m_highlighter)
        m_highlighter->setCursorLineDrawn(drawn);
    Q_EMIT cursorLineDrawnChanged();
    scheduleImages();
}

void MarkdownStyler::setCursorPosition(int position)
{
    if (m_cursorPosition == position)
        return;
    m_cursorPosition = position;
    if (m_highlighter)
        m_highlighter->setCursorPosition(position);
    Q_EMIT cursorPositionChanged();
    findClosingFence();
    scheduleImages();
}

void MarkdownStyler::setFontFamily(const QString &family)
{
    if (m_fontFamily == family)
        return;
    m_fontFamily = family;
    applyLook();
    Q_EMIT fontFamilyChanged();
}

qreal MarkdownStyler::pixelRatio() const
{
    return m_pixelRatio > 0 ? m_pixelRatio : MathRenderer::pixelRatioOf(m_document);
}

void MarkdownStyler::setPixelRatio(qreal ratio)
{
    if (qFuzzyCompare(m_pixelRatio, ratio))
        return;
    m_pixelRatio = ratio;
    // Math drawn for another screen's ratio is drawn again for this one.
    applyLook();
    Q_EMIT pixelRatioChanged();
}

qreal MarkdownStyler::onPixel(qreal at) const
{
    const qreal ratio = pixelRatio();
    return ratio > 0 ? std::round(at * ratio) / ratio : at;
}

void MarkdownStyler::setPixelSize(int size)
{
    if (m_pixelSize == size)
        return;
    m_pixelSize = size;
    applyLook();
    Q_EMIT pixelSizeChanged();
}

void MarkdownStyler::setWidth(int width)
{
    if (m_width == width)
        return;
    m_width = width;
    m_widthSettle->start();
    Q_EMIT widthChanged();
}

void MarkdownStyler::scheduleImages()
{
    if (m_imagesPending)
        return;
    m_imagesPending = true;
    QTimer::singleShot(0, this, [this] {
        m_imagesPending = false;
        if (m_highlighter)
            m_highlighter->refreshFocus();
        // A heading changed elsewhere in the note redraws each table of contents.
        if (m_highlighter && m_document && m_document->textDocument()) {
            const QString text = m_document->textDocument()->toPlainText();
            QList<std::pair<int, QString>> headings;
            if (text.contains(u"${toc}"_s)) {
                for (const Heading &heading : headingsOf(splitFrontMatter(text).body))
                    headings.append({heading.level, heading.text});
            }
            if (headings != m_headings) {
                m_headings = headings;
                m_highlighter->refreshContents();
            }
        }
        applyFolds();
        Q_EMIT imagesChanged();
    });
}

void MarkdownStyler::setFolded(const QStringList &folded)
{
    if (m_folded == folded)
        return;
    m_folded = folded;
    applyFolds();
}

void MarkdownStyler::applyFolds()
{
    QTextDocument *doc = m_document ? m_document->textDocument() : nullptr;
    QVariantList folds;
    QList<std::tuple<QString, int, int>> ranges;
    QVariantMap focus;
    if (doc && m_highlighter) {
        const QString note = doc->toPlainText();
        const QStringView body = splitFrontMatter(note).body;
        const int offset = int(body.data() - note.data());
        // Headings' sections and list items' lines, in the order they come.
        struct Foldable
        {
            QString key;
            int line;
            int start;
            int end;
            bool list;
            bool callout = false;
            bool closed = false;
        };
        QList<Foldable> foldables;
        const QList<Heading> headings = headingsOf(body);
        const QStringList keys = headingKeys(headings);
        for (qsizetype i = 0; i < headings.size(); ++i) {
            const auto [start, end] = sectionOf(body, headings, i);
            if (start != end)
                foldables.append({keys.at(i), offset + int(headings.at(i).position),
                                  offset + int(start), offset + int(end), false});
        }
        QStringList taken = keys;
        for (const ListFold &list : listFolds(body, keys)) {
            foldables.append({list.key, offset + int(list.position), offset + int(list.start),
                              offset + int(list.end), true});
            taken.append(list.key);
        }
        m_closedCallouts.clear();
        for (const CalloutFold &callout : calloutFolds(body, taken)) {
            foldables.append({callout.key, offset + int(callout.position),
                              offset + int(callout.start), offset + int(callout.end), false, true,
                              callout.closed});
            if (callout.closed)
                m_closedCallouts.append(callout.key);
        }
        std::ranges::stable_sort(foldables, {}, &Foldable::line);
        // The section or list item focused on, shown as if it were the whole note, with the
        // headings it sits under for the bar above it.
        if (!m_focused.isEmpty() && !m_sourceMode) {
            auto found = std::ranges::find(foldables, m_focused, &Foldable::key);
            // Its own words edited, it is known by the line it is on, which edits move along.
            if (found == foldables.end() && !m_focusAnchor.isNull()) {
                const int line = m_focusAnchor.block().position();
                found = std::ranges::find(foldables, line, &Foldable::line);
                if (found != foldables.end())
                    m_focused = found->key;
            }
            if (found != foldables.end()) {
                QStringList trail;
                int below = 7;
                for (qsizetype i = headings.size() - 1; i >= 0; --i) {
                    const Heading &heading = headings.at(i);
                    if (offset + heading.position >= found->line || heading.nested ||
                        heading.level >= below)
                        continue;
                    trail.prepend(heading.text);
                    below = heading.level;
                }
                const QString own = found->list ? found->key.mid(2) : found->key;
                trail.append(own);
                focus = {{u"key"_s, found->key},
                         {u"start"_s, found->line},
                         {u"end"_s, found->end},
                         {u"trail"_s, trail}};
                m_focusAnchor = QTextCursor(doc);
                m_focusAnchor.setPosition(found->line);
                m_focusEnd = QTextCursor(doc);
                m_focusEnd.setPosition(std::min(found->end, doc->characterCount() - 1));
            }
        }
        const int focusStart = focus.isEmpty() ? 0 : focus.value(u"start"_s).toInt();
        const int focusEnd = focus.isEmpty() ? INT_MAX : focus.value(u"end"_s).toInt();
        for (const Foldable &each : std::as_const(foldables)) {
            // One folded away with another has no arrow of its own, as the reader draws.
            if (!ranges.isEmpty() && each.line < std::get<2>(ranges.last()))
                continue;
            // Nor has one outside what is focused on.
            if (each.line < focusStart || each.line >= focusEnd)
                continue;
            // A callout folded until opened is remembered when open.
            const bool folded = !m_sourceMode && m_folded.contains(each.key) != each.closed;
            folds.append(QVariantMap{{u"key"_s, each.key},
                                     {u"position"_s, each.line},
                                     {u"end"_s, doc->findBlock(each.line).position() +
                                                    doc->findBlock(each.line).length() - 1},
                                     {u"until"_s, each.end},
                                     {u"list"_s, each.list},
                                     {u"callout"_s, each.callout},
                                     {u"closed"_s, each.closed},
                                     {u"folded"_s, folded}});
            // A folded section inside one folded further out is hidden already.
            if (folded && (ranges.isEmpty() || each.start >= std::get<2>(ranges.last())))
                ranges.append({each.key, each.start, each.end});
        }
        // Whole lines go, so a section's last line break stays with the line after it.
        QList<QTextBlock> changed;
        for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
            // The front matter, while the properties show it, is hidden as a fold is, and so is
            // everything outside what is focused on.
            const bool hidden = (m_hideFrontMatter && block.position() < m_bodyStart) ||
                                block.position() < focusStart || block.position() >= focusEnd ||
                                std::ranges::any_of(
                                    ranges,
                                    [&](const auto &range) {
                                        return block.position() >= std::get<1>(range) &&
                                               block.position() < std::get<2>(range);
                                    });
            if (block.isVisible() == hidden) {
                block.setVisible(!hidden);
                changed.append(block);
            }
        }
        for (const QTextBlock &block : std::as_const(changed))
            m_highlighter->rehighlightBlock(block);
        // The lines below those hidden or shown move, which the TextEdit only redraws whole.
        if (!changed.isEmpty())
            redrawAll();
    }
    if (focus != m_focus) {
        m_focus = focus;
        // What was focused on is gone, as when its heading was deleted.
        if (focus.isEmpty()) {
            m_focused.clear();
            m_focusAnchor = QTextCursor();
            m_focusEnd = QTextCursor();
        }
        Q_EMIT focusChanged();
    }
    if (folds == m_folds && ranges == m_foldRanges)
        return;
    m_folds = folds;
    m_foldRanges = ranges;
    Q_EMIT foldsChanged();
}

bool MarkdownStyler::inFocus(int position) const
{
    if (m_focusAnchor.isNull() || m_focusEnd.isNull() || !m_document || !m_document->textDocument())
        return true;
    // The anchors move with edits, so text typed at the section's end, before the restyle that
    // follows, is still in it; its end is the next hidden line's start, unless it is the note's.
    const int end = m_focusEnd.position();
    return position >= m_focusAnchor.block().position() &&
           (position < end || end >= m_document->textDocument()->characterCount() - 1);
}

void MarkdownStyler::setFocused(const QString &key)
{
    if (m_focused == key)
        return;
    m_focused = key;
    m_focusAnchor = QTextCursor();
    m_focusEnd = QTextCursor();
    applyFolds();
    // Lines shown or hidden move what is drawn over them.
    Q_EMIT imagesChanged();
}

QVariantMap MarkdownStyler::sectionAt(int position) const
{
    if (!m_document || !m_document->textDocument())
        return {};
    const QString note = m_document->textDocument()->toPlainText();
    const QStringView body = splitFrontMatter(note).body;
    const int offset = int(body.data() - note.data());
    const QList<Heading> headings = headingsOf(body);
    qsizetype under = -1;
    for (qsizetype i = 0; i < headings.size(); ++i) {
        if (offset + headings.at(i).position > position)
            break;
        if (!headings.at(i).nested)
            under = i;
    }
    if (under < 0)
        return {};
    const qsizetype end = sectionOf(body, headings, under).second;
    return {{u"start"_s, offset + int(headings.at(under).position)}, {u"end"_s, offset + int(end)}};
}

QString MarkdownStyler::foldAt(int position) const
{
    for (const auto &[key, start, end] : m_foldRanges) {
        if (position >= start && position < end)
            return key;
    }
    return {};
}

int MarkdownStyler::headingAt(const QVariantList &headings, int position)
{
    int under = -1;
    for (int i = 0; i < headings.size(); ++i) {
        if (headings.at(i).toMap().value(u"position"_s).toInt() > position)
            break;
        under = i;
    }
    return under;
}

QVariantMap MarkdownStyler::countOf(const QString &text)
{
    const TextCount count = countText(text);
    return {{u"words"_s, count.words}, {u"characters"_s, count.characters}};
}

QVariantMap MarkdownStyler::count() const
{
    if (!m_document || !m_document->textDocument())
        return countOf({});
    const QString note = m_document->textDocument()->toPlainText();
    return countOf(splitFrontMatter(note).body.toString());
}

QVariantList MarkdownStyler::headings() const
{
    QVariantList headings;
    if (!m_document || !m_document->textDocument())
        return headings;
    const QString note = m_document->textDocument()->toPlainText();
    const QStringView body = splitFrontMatter(note).body;
    const QList<Heading> found = headingsOf(body);
    const int top = found.isEmpty() ? 1 : std::ranges::min(found, {}, &Heading::level).level;
    for (const Heading &heading : found)
        headings.append(
            QVariantMap{{u"text"_s, heading.text},
                        {u"level"_s, heading.level - top + 1},
                        {u"position"_s, int(heading.position + (body.data() - note.data()))}});
    return headings;
}

QVariantList MarkdownStyler::contents() const
{
    QVariantList contents;
    if (!m_document || !m_document->textDocument())
        return contents;
    QVariantList headings;
    bool read = false;
    for (QTextBlock block = m_document->textDocument()->begin(); block.isValid();
         block = block.next()) {
        const auto *toc = dynamic_cast<const MarkdownHighlighter::Toc *>(block.userData());
        if (!toc)
            continue;
        if (!read) {
            read = true;
            headings = this->headings();
        }
        contents.append(QVariantMap{{u"position"_s, block.position()},
                                    {u"rowHeight"_s, toc->rowHeight},
                                    {u"headings"_s, headings}});
    }
    return contents;
}

int MarkdownStyler::lineAtPosition(int position) const
{
    if (!m_document || !m_document->textDocument())
        return 1;
    const QTextDocument *doc = m_document->textDocument();
    return doc->findBlock(std::clamp(position, 0, doc->characterCount() - 1)).blockNumber() + 1;
}

int MarkdownStyler::positionOfLine(int line) const
{
    if (!m_document || !m_document->textDocument())
        return 0;
    const QTextDocument *doc = m_document->textDocument();
    const QTextBlock block = doc->findBlockByNumber(line - 1);
    return block.isValid() ? block.position() : doc->characterCount() - 1;
}

QVariantList MarkdownStyler::images() const
{
    QVariantList images;
    if (!m_document || !m_document->textDocument())
        return images;
    for (QTextBlock block = m_document->textDocument()->begin(); block.isValid();
         block = block.next()) {
        if (const auto *image = dynamic_cast<const MarkdownHighlighter::Image *>(block.userData());
            image && image->web) {
            images.append(QVariantMap{{u"position"_s, block.position()},
                                      {u"width"_s, image->size.width()},
                                      {u"height"_s, image->size.height()},
                                      {u"web"_s, true},
                                      {u"ratio"_s, pixelRatio()},
                                      {u"math"_s, false},
                                      {u"site"_s, image->web->site},
                                      {u"link"_s, image->web->link},
                                      {u"embed"_s, image->web->embed}});
        } else if (image && image->card) {
            QVariantMap card = VaultController::attachmentCard(image->path);
            card.insert({{u"position"_s, block.position()},
                         {u"width"_s, image->size.width()},
                         {u"height"_s, image->size.height()},
                         {u"card"_s, true},
                         {u"path"_s, image->path},
                         {u"kind"_s, image->kind}});
            images.append(card);
        } else if (image) {
            images.append(
                QVariantMap{{u"position"_s, block.position()},
                            {u"source"_s, QUrl::fromLocalFile(image->path)},
                            {u"ratio"_s, MathRenderer::instance().ratioOf(image->path)},
                            {u"math"_s, image->path.startsWith(MathRenderer::folder() + u'/')},
                            {u"width"_s, image->size.width()},
                            {u"height"_s, image->size.height()},
                            {u"audio"_s, image->audio},
                            {u"video"_s, image->video},
                            {u"resizable"_s, image->resizable}});
        }
        if (const auto *line =
                dynamic_cast<const MarkdownHighlighter::Inlines *>(block.userData())) {
            for (const MarkdownHighlighter::Math &math : line->math)
                images.append(QVariantMap{{u"position"_s, block.position() + math.at},
                                          {u"source"_s, QUrl::fromLocalFile(math.path)},
                                          {u"width"_s, math.size.width()},
                                          {u"height"_s, math.size.height()},
                                          {u"ratio"_s, MathRenderer::instance().ratioOf(math.path)},
                                          {u"math"_s, true},
                                          {u"inline"_s, true}});
        }
    }
    return images;
}

QVariantList MarkdownStyler::callouts() const
{
    QVariantList callouts;
    if (!m_document || !m_document->textDocument() || !m_highlighter)
        return callouts;
    for (QTextBlock block = m_document->textDocument()->begin(); block.isValid();
         block = block.next()) {
        if (!block.isVisible() || !MarkdownHighlighter::calloutOf(block.userState()))
            continue;
        if (const std::optional<Callout> callout = readCallout(block.text()))
            callouts.append(QVariantMap{
                {u"position"_s, block.position() + int(callout->markerStart)},
                {u"line"_s, block.position()},
                {u"end"_s, block.position() + block.length() - 1},
                {u"kind"_s, calloutKindName(callout->kind)},
                {u"color"_s, calloutColor(greylock::ui::Theme::instance()->spec(), callout->kind)},
                {u"room"_s, MarkdownHighlighter::calloutIconRoom(m_pixelSize)},
                {u"size"_s, MarkdownHighlighter::calloutIconSize(m_pixelSize)}});
    }
    return callouts;
}

void MarkdownStyler::applyLook()
{
    if (!m_highlighter)
        return;
    const greylock::ui::Theme &theme = *greylock::ui::Theme::instance();
    MarkdownHighlighter::Look look;
    look.text = theme.text();
    look.muted = theme.textMuted();
    look.faint = theme.textFaint();
    look.accent = theme.accent();
    look.danger = theme.danger();
    look.codeBackground = theme.surfaceAlt();
    look.code = codeColors(theme.spec());
    look.family = m_fontFamily.isEmpty() ? theme.fontFamily() : m_fontFamily;
    look.monoFamily = theme.monoFontFamily();
    look.displayFamily = theme.displayFontFamily();
    look.pixelSize = m_pixelSize;
    look.pixelRatio = pixelRatio();
    look.strongWeight = theme.weightStrong();
    look.boldWeight = theme.weightBold();
    look.imageWidth = m_width;
    look.imageHeight = AppTheme::instance()->imageHeight();
    look.diagram = AppTheme::instance()->diagramStyle(look.family, m_pixelSize);
    for (int kind = 0; kind < int(look.callouts.size()); ++kind)
        look.callouts.at(size_t(kind)) = calloutColor(theme.spec(), CalloutKind(kind));
    m_highlighter->setLook(look);
    scheduleImages();
}

QVariantMap MarkdownStyler::hitAt(int position) const
{
    if (!m_highlighter)
        return {};
    const MarkdownHighlighter::Hit hit = m_highlighter->hitAt(position);
    static const char *kinds[] = {"", "link", "url", "task", "footnote"};
    return {{u"kind"_s, QLatin1String(kinds[hit.kind])},
            {u"target"_s, hit.target},
            {u"position"_s, hit.position}};
}

} // namespace jot
