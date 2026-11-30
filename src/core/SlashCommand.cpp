#include "jot/SlashCommand.h"

namespace jot {

std::optional<SlashQuery> slashAt(QStringView line, qsizetype position)
{
    if (position < 1 || position > line.size())
        return std::nullopt;
    qsizetype slash = position - 1;
    const auto word = [&line](qsizetype at) {
        return line.at(at).isLetterOrNumber() || line.at(at) == u'-';
    };
    while (slash >= 0 && word(slash))
        --slash;
    // One space back, a callout's type follows the word callout.
    static constexpr QStringView kCallout = u"/callout";
    if (slash >= qsizetype(kCallout.size()) && line.at(slash) == u' ' &&
        line.sliced(slash - kCallout.size(), kCallout.size()) == kCallout)
        slash -= kCallout.size();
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
