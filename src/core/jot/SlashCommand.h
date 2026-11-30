#pragma once

#include <QString>
#include <QStringView>

#include <optional>

namespace jot {

/// A slash command being typed: where its `/` is in the line, and the letters after it.
struct SlashQuery
{
    qsizetype start = 0;
    QString text;
};

/// The slash command being typed at `position` in `line`: a `/` at the line's start or after a
/// space, followed by letters, digits or hyphens up to `position`, or `callout` and a space and
/// a type, as `/callout tip`. A `/` inside a word, a path or code stays a slash.
[[nodiscard]] std::optional<SlashQuery> slashAt(QStringView line, qsizetype position);

} // namespace jot
