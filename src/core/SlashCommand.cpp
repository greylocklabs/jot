#include "jot/SlashCommand.h"

namespace jot {

std::optional<SlashQuery> slashAt(QStringView line, qsizetype position)
{
    if (position < 1 || position > line.size())
        return std::nullopt;
    qsizetype slash = position - 1;
    while (slash >= 0 && (line.at(slash).isLetterOrNumber() || line.at(slash) == u'-'))
        --slash;
    if (slash < 0 || line.at(slash) != u'/')
        return std::nullopt;
    if (slash > 0 && line.at(slash - 1) != u' ' && line.at(slash - 1) != u'\t')
        return std::nullopt;
    // Inside a code span, with an odd count of backticks before it, it is code.
    if (line.first(slash).count(u'`') % 2 == 1)
        return std::nullopt;
    return SlashQuery{slash, line.sliced(slash + 1, position - slash - 1).toString()};
}

} // namespace jot
