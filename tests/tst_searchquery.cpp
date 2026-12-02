#include "jot/SearchQuery.h"

#include <QTest>

using namespace jot;
using namespace Qt::StringLiterals;

class TestSearchQuery : public QObject
{
    Q_OBJECT

private slots:
    void findsTheWordAtTheCursor();
    void readsWordsAndPhrases();
    void joinsWithOrAndLeavesOutWithNot();
    void readsFilters();
    void readsDaysAndRanges();
    void readsPriorities();
    void pointsOutWhatItCannotRead();
    void readsDays();
    void suggestsKeysAndValues();

private:
    const QDate m_today{2026, 11, 25}; // a Wednesday
};

namespace {

QStringList kinds(const SearchQuery &query)
{
    QStringList found;
    for (const QList<SearchTerm> &group : query.groups) {
        QStringList terms;
        for (const SearchTerm &term : group) {
            const QString kind =
                QStringList{u"words"_s, u"tag"_s, u"in"_s,      u"type"_s, u"title"_s, u"is"_s,
                            u"has"_s,   u"due"_s, u"created"_s, u"p"_s,    u"key"_s}
                    .at(int(term.kind));
            terms << (term.negated ? u"-"_s : QString()) + kind + u'=' + term.value;
        }
        found << terms.join(u" | "_s);
    }
    return found;
}

} // namespace

void TestSearchQuery::readsWordsAndPhrases()
{
    const SearchQuery query = parseSearch(u"ferry \"the old dock\" OR"_s, m_today);
    QCOMPARE(kinds(query), (QStringList{u"words=ferry"_s, u"words=the old dock"_s, u"words=OR"_s}));
    QVERIFY(query.problems.isEmpty());
    // Where each was typed, quotes and all, to point it out.
    QCOMPARE(query.groups.at(1).first().start, 6);
    QCOMPARE(query.groups.at(1).first().length, 14);
    // Quoted, a key is words.
    QCOMPARE(kinds(parseSearch(u"\"tag:x\""_s, m_today)), QStringList{u"words=tag:x"_s});
    QVERIFY(parseSearch(u"  "_s, m_today).isEmpty());
    // An empty quote, as while one is typed, is nothing.
    QCOMPARE(kinds(parseSearch(u"ferry \""_s, m_today)), QStringList{u"words=ferry"_s});
    QCOMPARE(kinds(parseSearch(u"ferry \"\""_s, m_today)), QStringList{u"words=ferry"_s});
}

void TestSearchQuery::joinsWithOrAndLeavesOutWithNot()
{
    QCOMPARE(kinds(parseSearch(u"a OR b c"_s, m_today)),
             (QStringList{u"words=a | words=b"_s, u"words=c"_s}));
    QCOMPARE(kinds(parseSearch(u"a OR b OR c"_s, m_today)),
             QStringList{u"words=a | words=b | words=c"_s});
    QCOMPARE(kinds(parseSearch(u"NOT a -b -#c"_s, m_today)),
             (QStringList{u"-words=a"_s, u"-words=b"_s, u"-tag=c"_s}));
    // In lower case, or with nothing to join, they are words.
    QCOMPARE(kinds(parseSearch(u"a or b"_s, m_today)),
             (QStringList{u"words=a"_s, u"words=or"_s, u"words=b"_s}));
    QCOMPARE(kinds(parseSearch(u"OR a NOT"_s, m_today)),
             (QStringList{u"words=OR"_s, u"words=a"_s, u"words=NOT"_s}));
    QCOMPARE(kinds(parseSearch(u"-"_s, m_today)), QStringList{u"words=-"_s});
}

void TestSearchQuery::readsFilters()
{
    const SearchQuery query = parseSearch(
        u"tag:#calls #home/money in:Ashfall type:Character is:Done Status:draft sort:Due"_s,
        m_today, {u"status"_s});
    QCOMPARE(kinds(query), (QStringList{u"tag=calls"_s, u"tag=home/money"_s, u"in=Ashfall"_s,
                                        u"type=Character"_s, u"is=done"_s, u"key=draft"_s}));
    QCOMPARE(query.groups.last().first().key, u"status"_s);
    // has: takes any attachment, a kind, or a file ending, in any case.
    QCOMPARE(kinds(parseSearch(u"has:Attachment has:pdf -has:.DOCX"_s, m_today)),
             (QStringList{u"has=attachment"_s, u"has=pdf"_s, u"-has=.docx"_s}));
    const SearchQuery stray = parseSearch(u"has:spreadsheet has:."_s, m_today);
    QVERIFY(stray.groups.isEmpty());
    QCOMPARE(stray.problems.size(), 2);
    QVERIFY(stray.problems.first().message.contains(u".docx"_s));
    QVERIFY(searchKeys().contains(u"has"_s));
    QCOMPARE(searchValues(u"has"_s).first(), u"attachment"_s);
    // title: is a filter of its own, not a front matter key, so it needs none.
    QCOMPARE(kinds(parseSearch(u"title:\"the ferry\""_s, m_today)),
             QStringList{u"title=the ferry"_s});
    QCOMPARE(query.sort, u"due"_s);
    QVERIFY(query.wantsDone());
    QVERIFY(!parseSearch(u"-is:done"_s, m_today).wantsDone());
    QVERIFY(query.problems.isEmpty());
}

void TestSearchQuery::readsDaysAndRanges()
{
    const auto range = [this](const QString &text) {
        const SearchQuery query = parseSearch(text, m_today);
        if (query.groups.isEmpty())
            return std::pair<QDate, QDate>();
        const SearchTerm &term = query.groups.first().first();
        return std::pair(term.from.value_or(QDate()), term.to.value_or(QDate()));
    };
    QCOMPARE(range(u"due:today"_s), std::pair(m_today, m_today));
    QCOMPARE(range(u"due:..today"_s), std::pair(QDate(), m_today));
    QCOMPARE(range(u"due:<=today"_s), std::pair(QDate(), m_today));
    QCOMPARE(range(u"due:<today"_s), std::pair(QDate(), m_today.addDays(-1)));
    QCOMPARE(range(u"due:>today"_s), std::pair(m_today.addDays(1), QDate()));
    QCOMPARE(range(u"due:today..+7d"_s), std::pair(m_today, m_today.addDays(7)));
    QCOMPARE(range(u"created:2026-03"_s), std::pair(QDate(2026, 3, 1), QDate(2026, 3, 31)));
    QCOMPARE(range(u"created:2025"_s), std::pair(QDate(2025, 1, 1), QDate(2025, 12, 31)));
    QCOMPARE(range(u"created:>=2026-06"_s), std::pair(QDate(2026, 6, 1), QDate()));
    QCOMPARE(range(u"created:<2026-06"_s), std::pair(QDate(), QDate(2026, 5, 31)));

    SearchTerm term;
    term.from = QDate(2026, 1, 1);
    QVERIFY(term.takes(QDate(2026, 1, 1)));
    QVERIFY(!term.takes(QDate(2025, 12, 31)));
    QVERIFY(!term.takes(QDate()));
}

void TestSearchQuery::readsPriorities()
{
    const auto levels = [this](const QString &text) {
        const SearchQuery query = parseSearch(text, m_today);
        if (query.groups.isEmpty())
            return std::pair(-1, -1);
        const SearchTerm &term = query.groups.first().first();
        return std::pair(term.lowest, term.highest);
    };
    QCOMPARE(levels(u"p:1"_s), std::pair(1, 1));
    QCOMPARE(levels(u"priority:p2"_s), std::pair(2, 2));
    QCOMPARE(levels(u"p:none"_s), std::pair(0, 0));
    QCOMPARE(levels(u"p:1..2"_s), std::pair(1, 2));
    QCOMPARE(levels(u"p:..2"_s), std::pair(1, 2));
    // 1 is the most urgent, so less than 3 is 1 and 2.
    QCOMPARE(levels(u"p:<3"_s), std::pair(1, 2));
    QCOMPARE(levels(u"p:>=3"_s), std::pair(3, 4));
}

void TestSearchQuery::pointsOutWhatItCannotRead()
{
    const SearchQuery query =
        parseSearch(u"ferry mood:happy is:maybe due:someday p:9 sort:size"_s, m_today);
    QCOMPARE(kinds(query), QStringList{u"words=ferry"_s});
    QCOMPARE(query.problems.size(), 5);
    QCOMPARE(query.problems.first().start, 6);
    QCOMPARE(query.problems.first().length, 10);
    QVERIFY(query.problems.first().message.contains(u"mood"_s));
}

void TestSearchQuery::readsDays()
{
    QCOMPARE(searchDay(u"tomorrow"_s, m_today), m_today.addDays(1));
    QCOMPARE(searchDay(u"friday"_s, m_today), QDate(2026, 11, 27));
    QCOMPARE(searchDay(u"-2w"_s, m_today), m_today.addDays(-14));
    QCOMPARE(searchDay(u"+1m"_s, m_today), QDate(2026, 12, 25));
    QCOMPARE(searchDay(u"2026-02"_s, m_today, true), QDate(2026, 2, 28));
    QCOMPARE(searchDay(u"2026-10-05"_s, m_today), QDate(2026, 10, 5));
    QVERIFY(!searchDay(u"2026-13"_s, m_today));
    QVERIFY(!searchDay(u"someday"_s, m_today));
    QVERIFY(searchKeys().contains(u"is"_s));
    QCOMPARE(searchValues(u"is"_s), (QStringList{u"open"_s, u"done"_s, u"overdue"_s}));
}

void TestSearchQuery::suggestsKeysAndValues()
{
    SearchVocabulary words;
    words.keys = {u"status"_s, u"type"_s};
    words.tags = {u"ashfall"_s, u"ashfall/act-two"_s, u"food"_s};
    words.notebooks = {u"Ashfall"_s, u"My Recipes"_s};
    words.types = {u"Character"_s};
    words.values = [](const QString &key) {
        return key == u"status" ? QStringList{u"draft"_s, u"done"_s} : QStringList();
    };
    const auto texts = [&](const QString &text, qsizetype cursor = -1) {
        QStringList found;
        for (const SearchSuggestion &each :
             searchSuggestions(text, cursor < 0 ? text.size() : cursor, words))
            found << each.text;
        return found;
    };
    // Keys as one is begun, Jot's own before the notes'; a key both have is offered once.
    QCOMPARE(texts(u"ferry s"_s), (QStringList{u"sort:"_s, u"status:"_s}));
    QCOMPARE(texts(u"ty"_s), QStringList{u"type:"_s});
    // After the colon, its values; left out with -, still offered.
    QCOMPARE(texts(u"status:d"_s), (QStringList{u"status:draft"_s, u"status:done"_s}));
    QCOMPARE(texts(u"-is:o"_s), (QStringList{u"is:open"_s, u"is:overdue"_s}));
    QCOMPARE(texts(u"in:my"_s), QStringList{u"in:\"My Recipes\""_s});
    QCOMPARE(texts(u"#ash"_s), (QStringList{u"#ashfall"_s, u"#ashfall/act-two"_s}));
    QCOMPARE(texts(u"tag:f"_s), QStringList{u"tag:food"_s});
    // What is finished, or nothing yet, offers nothing.
    QVERIFY(texts(u"#food"_s).isEmpty());
    QVERIFY(texts(u"ferry "_s).isEmpty());
    // Each says what it takes the place of: the word at the cursor, after its -.
    const QList<SearchSuggestion> one = searchSuggestions(u"a -is:d b"_s, 7, words);
    QCOMPARE(one.size(), 1);
    QCOMPARE(one.first().text, u"is:done"_s);
    QCOMPARE(one.first().start, 3);
    QCOMPARE(one.first().length, 4);
    QCOMPARE(one.first().appliedTo(u"a -is:d b"_s), u"a -is:done b"_s);
    QCOMPARE(one.first().cursorAfter(), 10);
    // Inside quotes it is words, so nothing is offered.
    QVERIFY(texts(u"\"my st"_s).isEmpty());
    QVERIFY(texts(u"in:\"My R"_s).isEmpty());
    QCOMPARE(texts(u"\"my\" st"_s), QStringList{u"status:"_s});
}

void TestSearchQuery::findsTheWordAtTheCursor()
{
    const QString search = u"lamp -due:..friday \"in: words\" #calls Status:draft priority:1"_s;
    const auto at = [&search](const QString &word) {
        return searchWordAt(search, search.indexOf(word) + 1);
    };
    QCOMPARE(at(u"lamp"_s).key, QString());
    QCOMPARE(at(u"due"_s).key, u"due"_s);
    QCOMPARE(at(u"due"_s).typed, u"due:"_s);
    // The - is part of the word.
    QCOMPARE(at(u"-due"_s).start, search.indexOf(u"-due"_s));
    QCOMPARE(at(u"-due"_s).end, search.indexOf(u" \""_s));
    // A quoted phrase is words, whatever it says.
    QCOMPARE(at(u"in:"_s).key, QString());
    QCOMPARE(at(u"#calls"_s).key, u"tag"_s);
    QCOMPARE(at(u"Status"_s).key, u"property"_s);
    QCOMPARE(at(u"Status"_s).typed, u"Status:"_s);
    QCOMPARE(at(u"priority"_s).key, u"p"_s);
    // Between words, there is none.
    const SearchWordAt gap = searchWordAt(u"a  b"_s, 2);
    QCOMPARE(gap.key, QString());
    QCOMPARE(gap.start, 2);
    QCOMPARE(gap.end, 2);
}

QTEST_GUILESS_MAIN(TestSearchQuery)
#include "tst_searchquery.moc"
