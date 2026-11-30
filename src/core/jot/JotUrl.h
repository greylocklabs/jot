#pragma once

#include <QString>

#include <optional>

namespace jot {

/// What a `jot://` link asks for: `jot://open?vault=<folder>&note=<path or title>` opens a note,
/// and `jot://capture?title=&url=&text=` adds to the inbox, as quick add does.
struct JotUrl
{
    enum Kind { Open, Capture };
    Kind kind = Open;
    QString vault;
    QString note;
    QString title;
    QString url;
    QString text;

    /// What quick add starts with for a capture: the page's title linked to its address, then
    /// the words chosen on it.
    [[nodiscard]] QString captured() const;
};

/// The link `link` is, if it is a `jot://` link Jot reads.
[[nodiscard]] std::optional<JotUrl> readJotUrl(const QString &link);

} // namespace jot
