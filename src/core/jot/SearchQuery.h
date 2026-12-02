#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

namespace jot {

/// One thing a search asks for: words, or a filter such as `tag:calls` or `due:..today`.
struct SearchTerm
{
    enum class Kind {
        /// Words that must start words in the text, or in a quoted phrase, follow one another.
        Words,
        Tag,
        /// A notebook, and the notebooks in it.
        In,
        Type,
        /// Words at the start of words in a note's title or one of its aliases; for a to-do, its
        /// note's.
        Title,
        /// `is:open`, `is:done` or `is:overdue`.
        Is,
        /// `has:attachment`, a kind as `has:pdf`, or a file ending as `has:.docx`: what a note
        /// links to or embeds.
        Has,
        Due,
        Created,
        Priority,
        /// Any other front matter key, as `status:draft`.
        Key,
    };
    Kind kind = Kind::Words;
    /// The words, or the filter's value: a tag, a notebook, a type, a state or a key's value.
    QString value;
    /// For Key, the front matter key.
    QString key;
    /// For Due and Created, the first and last days it takes; either may be open.
    std::optional<QDate> from;
    std::optional<QDate> to;
    /// For Priority, from 1, urgent, to 4, and 0 for none.
    int lowest = 0;
    int highest = 4;
    /// NOT or `-` before it.
    bool negated = false;
    /// Where it is in the text, to point it out.
    qsizetype start = 0;
    qsizetype length = 0;

    /// Whether `day` is in a Due or Created term's range; never for an invalid one.
    [[nodiscard]] bool takes(const QDate &day) const
    {
        return day.isValid() && (!from || day >= *from) && (!to || day <= *to);
    }
};

/// A word or value the search could not read, and where it is.
struct SearchProblem
{
    qsizetype start = 0;
    qsizetype length = 0;
    QString message;
};

/// A search as typed: every group must match, and a group matches when any of its terms does,
/// as `OR` joins the terms on either side of it.
struct SearchQuery
{
    QList<QList<SearchTerm>> groups;
    /// `sort:` due, priority, created or title; empty for the best matches first.
    QString sort;
    QList<SearchProblem> problems;

    [[nodiscard]] bool isEmpty() const { return groups.isEmpty(); }
    /// Whether it asks for to-dos that are done, so those are looked at too.
    [[nodiscard]] bool wantsDone() const;
};

/// Whether `tags` has `tag`, or a tag nested in it as `tag/more`, in any case.
[[nodiscard]] bool hasTag(const QStringList &tags, const QString &tag);
/// Whether `words` start a word in `text`, in any case, as a search's words match.
[[nodiscard]] bool startsAWord(const QString &text, const QString &words);

/// The keys a search reads besides front matter keys, for completion: tag, in, title, type, is,
/// has, due, created, p and sort.
[[nodiscard]] QStringList searchKeys();
/// The values a key takes, for completion: is's states, has's kinds and sort's orders, and some
/// days and priorities.
[[nodiscard]] QStringList searchValues(const QString &key);

/// `text` as a search, on `today`. Each operator has a form that works unquoted in a shell and a
/// shortcut: `due:..today` or `due:<=today`, `NOT tag:x` or `-tag:x`, `tag:x` or `#x`, and `OR`.
/// A key not among searchKeys() and `frontMatterKeys` is a problem rather than words; in quotes
/// it is words.
[[nodiscard]] SearchQuery parseSearch(const QString &text, const QDate &today,
                                      const QStringList &frontMatterKeys = {});

/// The word a cursor is in, and the filter it is, for a guide to that filter.
struct SearchWordAt
{
    /// "tag" for a `#tag`, one of searchKeys() (`priority:` as "p"), "property" for a front
    /// matter key, or empty for words.
    QString key;
    /// The key as typed, as `due:` or `#`.
    QString typed;
    /// Where the word is, a quoted phrase being one; both the cursor between words.
    qsizetype start = 0;
    qsizetype end = 0;
};

/// The word at `cursor` in `text`, a search being typed.
[[nodiscard]] SearchWordAt searchWordAt(const QString &text, qsizetype cursor);

/// Something a search could say at the cursor, put in place of `length` characters from `start`.
struct SearchSuggestion
{
    QString text;
    /// What it is: a filter, a front matter key, or empty for a value.
    QString detail;
    qsizetype start = 0;
    qsizetype length = 0;

    /// `search` with this in its place.
    [[nodiscard]] QString appliedTo(const QString &search) const
    {
        return search.left(start) + text + search.mid(start + length);
    }
    /// Where the cursor goes once it is in place: just after it.
    [[nodiscard]] qsizetype cursorAfter() const { return start + text.size(); }

    bool operator==(const SearchSuggestion &) const = default;
};

/// What a vault gives a search to suggest: its front matter keys, tags, notebooks and types, and
/// the values a front matter key takes.
struct SearchVocabulary
{
    QStringList keys;
    QStringList tags;
    QStringList notebooks;
    QStringList types;
    std::function<QStringList(const QString &key)> values;
};

/// What to offer for the word at `cursor` in `text`: keys as one is begun, a key's values after
/// its colon, tags after `#`; at most `limit` of them, none for an empty word or inside quotes,
/// which are words whatever they say.
[[nodiscard]] QList<SearchSuggestion> searchSuggestions(const QString &text, qsizetype cursor,
                                                        const SearchVocabulary &words,
                                                        int limit = 8);

/// The day `text` names, as quick add reads one, `2026-11`'s first day, or today with an offset
/// such as `+7d`, `-2w` or `+1m`; with `last`, a month's or a bare year's last day instead.
[[nodiscard]] std::optional<QDate> searchDay(const QString &text, const QDate &today,
                                             bool last = false);

} // namespace jot
