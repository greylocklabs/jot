#pragma once

#include <QColor>
#include <QList>
#include <QString>
#include <QStringView>

#include <optional>

namespace greylock {
struct ThemeSpec;
}

namespace jot {

/// GitHub's five kinds of callout, which Obsidian's other types are drawn as.
enum class CalloutKind { Note, Tip, Important, Warning, Caution };

/// A quote's first line that makes it a callout, as GitHub and Obsidian write it:
/// `> [!TIP]`, or with Obsidian's title and folding, `> [!tip]- Packing`.
struct Callout
{
    CalloutKind kind = CalloutKind::Note;
    /// The type as written, as `faq`.
    QString type;
    /// The title written after it, or empty.
    QString title;
    /// `-` folded until opened, `+` open but foldable, else none.
    QChar fold;
    /// How many `>` deep the quote is.
    int depth = 1;
    /// Where in the line `[!` starts and where the marker, with its fold sign, ends.
    qsizetype markerStart = 0;
    qsizetype markerEnd = 0;
    /// Where the title starts, or the line's end without one.
    qsizetype titleStart = 0;

    /// The title to show: the one written, else the type with a capital, as `Faq`.
    [[nodiscard]] QString shownTitle() const;
};

/// The callout `line` opens, if it is a quote's line starting with `[!type]`.
[[nodiscard]] std::optional<Callout> readCallout(QStringView line);

/// `markdown` ready for a Markdown reader to draw its callouts: each one's first line a paragraph
/// of its own, as a quoted empty line after it makes it, so the lines under it do not run into
/// its title; and a quote straight after one kept apart from it by a paragraph holding only
/// kCalloutEnd, which a reader would otherwise draw as one quote with it.
[[nodiscard]] QString calloutsForReading(QStringView markdown);

/// What the paragraph after a callout holds, a zero-width space.
inline constexpr QChar kCalloutEnd = QChar(0x200B);

/// A callout Obsidian lets fold, its type followed by `-` or `+`.
struct CalloutFold
{
    /// What remembers it: "> " and its title as shown, " (2)" and on for later ones with the
    /// same. A callout folded until opened is remembered when open instead.
    QString key;
    /// Where its first line starts in the body.
    qsizetype position = 0;
    /// What folding it hides: the quote's lines after its first, as `[start, end)`.
    qsizetype start = 0;
    qsizetype end = 0;
    /// Folded until opened, as `-` asks.
    bool closed = false;

    bool operator==(const CalloutFold &) const = default;
};

/// The callouts in `body` that fold, in order, their keys apart from those in `taken`.
[[nodiscard]] QList<CalloutFold> calloutFolds(QStringView body, const QStringList &taken = {});

/// How many `>` deep `line` is quoted, 0 for none.
[[nodiscard]] int quoteDepth(QStringView line);

/// The name of `kind` as Jot keeps it: note, tip, important, warning or caution.
[[nodiscard]] QString calloutKindName(CalloutKind kind);

/// The color a callout of `kind` is drawn in: the theme's danger color for a caution, else a
/// blue, green, purple or amber at the accent's lightness, so they suit the theme.
[[nodiscard]] QColor calloutColor(const greylock::ThemeSpec &theme, CalloutKind kind);

} // namespace jot
