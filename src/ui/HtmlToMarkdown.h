#pragma once

#include <QString>

namespace jot {

/// `html`, as a web page or a document puts on the clipboard, written as Markdown: headings,
/// lists and to-dos, links, emphasis, code, quotes, rules and tables, with paragraphs on one line
/// each. Empty when it holds nothing a plain text would not, such as text in an editor's own
/// colors, so the plain text is pasted instead.
[[nodiscard]] QString htmlToMarkdown(const QString &html);

/// Whether `text` is one web address and nothing else.
[[nodiscard]] bool isWebAddress(const QString &text);

} // namespace jot
