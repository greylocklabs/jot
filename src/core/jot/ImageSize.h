#pragma once

#include <QSize>
#include <QString>

namespace jot {

/// The size an image's alt text asks for after a `|`, as Obsidian and SilverBullet write it:
/// `|300` for a width, `|300x200` for both, or `|30%` for a share of the note's width.
struct ImageSize
{
    /// The alt text without the size.
    QString alt;
    int width = 0;
    int height = 0;
    int percent = 0;

    [[nodiscard]] bool given() const { return width > 0 || percent > 0; }
};

/// The size at the end of `alt`, if it gives one.
[[nodiscard]] ImageSize readImageSize(const QString &alt);

/// How large to show an image of `natural` size for `size`, no wider than `room`: as asked when
/// it gives a size, keeping its shape when it gives only a width or a share; else `natural`, made
/// to fit `room` and `tallest`.
[[nodiscard]] QSize shownImageSize(QSize natural, const ImageSize &size, int room, int tallest);

/// `alt` with its size, if any, put in place of by `|width`.
[[nodiscard]] QString withImageWidth(const QString &alt, int width);

} // namespace jot
