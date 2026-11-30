#include "jot/ImageSize.h"

#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace jot {

ImageSize readImageSize(const QString &alt)
{
    static const QRegularExpression size(
        uR"(\|\s*(?:(\d{1,5})(?:\s*x\s*(\d{1,5}))?|(\d{1,3})\s*%)\s*$)"_s);
    const QRegularExpressionMatch m = size.match(alt);
    if (!m.hasMatch())
        return {alt};
    ImageSize read{alt.first(m.capturedStart()).trimmed()};
    read.width = m.captured(1).toInt();
    read.height = m.captured(2).toInt();
    read.percent = std::min(m.captured(3).toInt(), 100);
    if (!read.given())
        return {alt};
    return read;
}

QSize shownImageSize(QSize natural, const ImageSize &size, int room, int tallest)
{
    if (!natural.isValid() || natural.isEmpty() || room <= 0)
        return natural;
    if (size.given()) {
        const int width = std::min(size.percent > 0 ? room * size.percent / 100 : size.width, room);
        // Both given are shown as asked, though narrowed to the room, keeping that shape.
        const int height = size.height > 0 ? size.height * width / std::max(size.width, 1)
                                           : natural.height() * width / natural.width();
        return {std::max(width, 1), std::max(height, 1)};
    }
    QSize shown = natural;
    if (shown.width() > room)
        shown = QSize(room, natural.height() * room / natural.width());
    if (tallest > 0 && shown.height() > tallest)
        shown = QSize(shown.width() * tallest / shown.height(), tallest);
    return shown;
}

QString withImageWidth(const QString &alt, int width)
{
    const QString words = readImageSize(alt).alt;
    return words + u'|' + QString::number(std::max(width, 1));
}

} // namespace jot
