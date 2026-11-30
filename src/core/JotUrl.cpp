#include "jot/JotUrl.h"

#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace jot {

QString JotUrl::captured() const
{
    QStringList parts;
    const QString name = title.simplified();
    if (!name.isEmpty() && !url.isEmpty())
        parts.append(u"[%1](%2)"_s.arg(
            QString(name).replace(u'[', u"\\["_s).replace(u']', u"\\]"_s), url.trimmed()));
    else if (!name.isEmpty() || !url.isEmpty())
        parts.append(name.isEmpty() ? url.trimmed() : name);
    if (const QString words = text.simplified(); !words.isEmpty())
        parts.append(words);
    return parts.join(u' ');
}

std::optional<JotUrl> readJotUrl(const QString &link)
{
    const QUrl url(link.trimmed());
    if (!url.isValid() || url.scheme() != u"jot")
        return std::nullopt;
    const QUrlQuery query(url);
    const auto value = [&query](const QString &key) {
        return query.queryItemValue(key, QUrl::FullyDecoded);
    };
    // jot://open reads as host "open"; jot:open as path "open".
    const QString action = (url.host().isEmpty() ? url.path() : url.host()).toLower();
    JotUrl read;
    if (action == u"open") {
        read.kind = JotUrl::Open;
        read.vault = value(u"vault"_s);
        read.note = value(u"note"_s);
        if (read.note.isEmpty() && read.vault.isEmpty())
            return std::nullopt;
    } else if (action == u"capture") {
        read.kind = JotUrl::Capture;
        read.title = value(u"title"_s);
        read.url = value(u"url"_s);
        read.text = value(u"text"_s);
    } else {
        return std::nullopt;
    }
    return read;
}

} // namespace jot
