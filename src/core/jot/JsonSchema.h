#pragma once

#include "jot/DataCheck.h"

#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace jot {

/// A value that breaks a schema: where it is, as the keys and indexes leading to it from the
/// top ("3", "name"), and why.
struct SchemaProblem
{
    QStringList path;
    QString message;

    bool operator==(const SchemaProblem &) const = default;
};

/// Checks `data` against `schema`, JSON Schema draft 2020-12: types, enum and const, numbers'
/// and strings' bounds and patterns, arrays' items, objects' properties and required keys,
/// the allOf, anyOf, oneOf and not combinations, if/then/else, and $ref within the schema.
/// Of `format`, only "date" is checked; the draft leaves the rest to annotate.
[[nodiscard]] QList<SchemaProblem> checkSchema(const QJsonValue &schema, const QJsonValue &data);

/// Whether `text` is a date as a schema's "date" format writes it, a real day as 2026-03-14.
[[nodiscard]] bool isSchemaDate(const QString &text);

/// What `ref`, "#" or a JSON pointer such as "#/$defs/person", leads to within `schema`, or
/// nothing when it leads nowhere there.
[[nodiscard]] std::optional<QJsonValue> resolveSchemaRef(const QJsonValue &schema,
                                                         const QString &ref);

/// A value as JSON writes it, strings in quotes, all on one line.
[[nodiscard]] QString jsonText(const QJsonValue &value);

/// A data file's text as JSON values, to check: JSON as it is, YAML through its core schema,
/// and CSV or TSV as one object per row, a number or true or false read as one and empty
/// fields left out.
[[nodiscard]] std::optional<QJsonValue> dataAsJson(const QString &kind, const QString &text,
                                                   QString *error = nullptr);

/// A schema that the data file `text`, read as `kind`, keeps to, as the start of the user's own:
/// JSON Schema draft 2020-12 text with, for one list of records, an array of objects with a
/// property for each column in order, typed from its values, and for lists under keys, an object
/// with such an array under each key. Nothing for a file of no records or of several YAML
/// documents, which are not checked.
[[nodiscard]] std::optional<QString> schemaTextFor(const QString &kind, const QString &text);

/// The schema file for the data file at `path`: what `$schema` at its top names, when that is
/// a file beside it, else `<name>.schema.json` beside it. Empty when it has none. Only files on
/// disk are read; a schema on the web is never fetched.
[[nodiscard]] QString schemaPathFor(const QString &path, const QJsonValue &data);

/// What is wrong with the note type file at `path` holding `text`, read with the other types
/// beside it, each on its line.
[[nodiscard]] QList<DataProblem> checkNoteTypeFile(const QString &path, const QString &text);

/// Everything wrong with the data file at `path` holding `text`: where it stops reading, or
/// what in it breaks its schema, each at its line and column.
[[nodiscard]] QList<DataProblem> checkDataFile(const QString &path, const QString &text);

} // namespace jot
