#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <functional>

namespace jot {

/// A file type Pandoc writes a note out as.
struct ExportFormat
{
    QString id;
    QString label;
    QString extension;
};

/// DOCX, ODT, PDF, ePub and HTML.
[[nodiscard]] QList<ExportFormat> exportFormats();

/// A note's text as Pandoc should read it: front matter left out, and CriticMarkup with its
/// edits made and its comments left out. Pictures are at the path in the vault `embedPath` gives
/// for their target, and are their words where it gives none, so Pandoc reads no other file and
/// fetches nothing from the web; a reference's local path outside the vault goes too.
/// A table of contents marker goes, and `toc` says whether there was one. Code is left alone.
[[nodiscard]] QString exportMarkdown(QStringView note,
                                     const std::function<QString(const QString &)> &embedPath,
                                     bool *toc);

/// The programs Pandoc can make a PDF with, in the order Jot tries them: LaTeX's, then Typst and
/// WeasyPrint, which need no TeX packages.
[[nodiscard]] QStringList pdfEngines();

/// Whether `engine`, one of pdfEngines(), is LaTeX's.
[[nodiscard]] bool isLatexEngine(QStringView engine);

/// The file TeX could not find, such as "xcolor.sty", as Pandoc's `said` reports it, or nothing.
[[nodiscard]] QString missingTexFile(QStringView said);

/// What to run Pandoc with to write `input`, a file of exportMarkdown(), to `output` as
/// `format`, a PDF with `engine`. `preset` is "standard" or "manuscript", standard manuscript
/// format (Shunn), whose files are in `presets`. `resources` is where relative image paths are
/// found.
[[nodiscard]] QStringList pandocArguments(const QString &format, const QString &preset,
                                          const QString &input, const QString &output,
                                          const QString &title, bool toc, const QString &resources,
                                          const QString &presets, const QString &engine = {});

/// What Pandoc runs with besides the desktop's environment: TeX's paranoid setting, so making a
/// PDF reads and writes no file outside the folder it runs in, nor a hidden one, whatever a
/// note's math asks for. Pandoc is to run in a folder of the export's own.
[[nodiscard]] QStringList pandocEnvironment();

} // namespace jot
