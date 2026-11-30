#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <optional>

namespace jot {

/// A footnote marked in a line: `[^label]`, or Pandoc's inline `^[text]`.
struct FootnoteRef
{
    /// Where it starts and ends in the line, its brackets included.
    qsizetype start = 0;
    qsizetype end = 0;
    /// The label, or empty for an inline note.
    QString label;
    /// An inline note's text.
    QString text;

    [[nodiscard]] bool isInline() const { return label.isEmpty(); }
};

/// A footnote's definition, `[^label]: text`, at the start of a line.
struct FootnoteDefinition
{
    QString label;
    QString text;
    /// Where its text starts in the line.
    qsizetype textStart = 0;
};

/// The footnotes marked in `line`, outside code; none in a definition's own label.
[[nodiscard]] QList<FootnoteRef> footnoteRefs(QStringView line);

/// The definition `line` starts, if it does.
[[nodiscard]] std::optional<FootnoteDefinition> readFootnoteDefinition(QStringView line);

/// A label as footnotes match it: case does not count.
[[nodiscard]] QString footnoteKey(QStringView label);

/// The footnote label being typed at `position` in `text`, after a `[^` on its line with no `]`
/// or space since: where the label starts, just after the `[^`, and what is typed of it.
struct FootnoteQuery
{
    qsizetype start = 0;
    QString text;
};
[[nodiscard]] std::optional<FootnoteQuery> footnoteAt(QStringView text, qsizetype position);

/// The text of each footnote defined in `body`, by footnoteKey(): its first line's words and
/// the indented lines that carry it on, joined; the first definition of a label counts.
[[nodiscard]] QHash<QString, QString> footnoteDefinitions(QStringView body);

/// The labels defined in `body`, in order, outside code fences.
[[nodiscard]] QStringList footnoteLabels(QStringView body);

/// `markdown` ready for a Markdown reader that knows no footnotes: each one marked numbered in
/// the order they come, as a link to `jot-footnote:<number>`, and its definition taken from its
/// place into a numbered list under a rule at the end. A mark with no definition stays as
/// written. Definitions are looked up in `whole` when given, as the note `markdown` shows part of.
/// How many footnotes the list has is put in `count`.
[[nodiscard]] QString footnotesForReading(QStringView markdown, QStringView whole = {},
                                          int *count = nullptr);

} // namespace jot
