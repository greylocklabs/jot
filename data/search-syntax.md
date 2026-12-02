A search finds notes and to-dos. Type words, filters, or both; everything typed must match.

## Words

```text
ferry dock
"lamp oil"
ferry OR dock
-draft
```

Each word must start a word in the note, in any case, so `fer` finds "ferry". Words in quotes
must follow one another. `OR` between two terms takes either, and `-` or `NOT` before a term
leaves out what it matches. To search for a word that looks like a filter, as `due:soon`, put
it in quotes.

## Tags and notebooks

```text
#calls
tag:work/clients
in:Projects
title:ferry
type:character
```

A tag also finds the tags nested in it, so `#work` finds `#work/clients`. `in:` takes a notebook
and the notebooks inside it. `title:` matches the start of words in a note's title or one of its
aliases, and for a to-do, its note's. `type:` takes a note type.

## Attachments

```text
has:attachment
has:image
has:pdf
has:.docx
-has:attachment
```

`has:` finds notes that link to or embed an attachment: `attachment` for any, `image`, `audio`,
`video` or `pdf` for one of a kind, or a file ending such as `.docx` or `.csv`. Notes and data
files a note links to are not attachments.

## To-dos

```text
is:open
is:done
is:overdue
p:1
p:<3
p:none
```

`is:` finds to-dos open, done or past their day. Done to-dos are found only when asked for. `p:`
takes a priority from 1, the most urgent, to 4, `none`, a range as `1..2`, or `<3` and `>=2`.

## Days

```text
due:today
due:..friday
due:monday..
due:2026-12
due:<=+7d
created:-1m..
```

`due:` and `created:` take a day, a month as `2026-12`, a year, or a range: `..friday` up to
Friday, `monday..` from Monday, and `a..b` from one to the other. `<`, `<=`, `>` and `>=` work
as well. A day can be `today`, `tomorrow`, a weekday, a date as `2026-12-24`, or counted from
today as `+3d`, `-2w`, `+1m` or `-1y`. A note's due day is its `due` key.

## Front matter

```text
status:draft
-status:done
```

Any key in a note's front matter is a filter, matching its value in any case. A key no note
has is pointed out rather than searched for.

## Order

```text
sort:due
sort:priority
sort:created
sort:title
```

Without `sort:`, the best matches come first. `sort:due` puts the soonest due first,
`sort:priority` the most urgent, `sort:created` the newest, and `sort:title` goes A to Z.
