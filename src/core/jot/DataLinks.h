#pragma once

#include <QList>
#include <QString>

#include <functional>
#include <optional>

namespace jot {

/// A link to a note in a data file: a value that is one `[[...]]` link and nothing else, as a
/// note's link properties are written, such as `note: "[[Mara Vey]]"`.
struct DataLink
{
    /// The target as written, without the brackets or a `|` label: "Mara Vey",
    /// "../Characters/Mara Vey".
    QString raw;
    /// Counted from 1, in the whole file.
    int line = 0;

    bool operator==(const DataLink &) const = default;
};

/// The link `value` is, as its target without the brackets or a `|` label, or nothing when it is
/// not one `[[...]]` link alone.
[[nodiscard]] std::optional<QString> wholeLinkTarget(const QString &value);

/// What `value` shows in a table for a link: its label after `|`, else its target's last part.
[[nodiscard]] QString linkLabel(const QString &value);

/// The links in the data file `text`, read as `kind`, in the order written. Text that only looks
/// like a link inside a longer value is not one.
[[nodiscard]] QList<DataLink> dataLinks(const QString &kind, const QString &text);

/// `text` with each link `rewrite` gives a new target for written with it in place, keeping its
/// label and everything around it. `rewrite` gets the target as written.
[[nodiscard]] QString
rewriteDataLinks(const QString &kind, const QString &text,
                 const std::function<std::optional<QString>(const QString &raw)> &rewrite);

} // namespace jot
