#include "jot/Export.h"

#include "jot/FrontMatter.h"
#include "jot/NoteScan.h"

#include <QDir>
#include <QObject>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace jot {

QList<ExportFormat> exportFormats()
{
    return {{u"docx"_s, QObject::tr("Word document (.docx)"), u"docx"_s},
            {u"odt"_s, QObject::tr("OpenDocument text (.odt)"), u"odt"_s},
            {u"pdf"_s, QObject::tr("PDF"), u"pdf"_s},
            {u"epub"_s, QObject::tr("ePub book"), u"epub"_s},
            {u"html"_s, QObject::tr("Web page (.html)"), u"html"_s}};
}

QString exportMarkdown(QStringView note, const std::function<QString(const QString &)> &embedPath,
                       bool *toc)
{
    static const QRegularExpression image(
        uR"(!\[([^\]]*)\]\(\s*(<[^>]*>|[^\s)]+)(?:\s+(?:"[^"]*"|'[^']*'|\([^)]*\)))?\s*\))"_s);
    // A reference's definition, but not a footnote's, whose label starts with ^.
    static const QRegularExpression reference(
        uR"(^( {0,3}\[(?!\^)[^\]]+\]:\s*)(<[^>]*>|\S+)(.*)$)"_s);
    static const QRegularExpression scheme(uR"(^[A-Za-z][A-Za-z0-9+.-]*:)"_s);
    const auto bare = [](const QString &target) {
        return target.startsWith(u'<') ? target.mid(1, target.size() - 2) : target;
    };
    static const QRegularExpression critic(
        uR"(\{\+\+(.+?)\+\+\}|\{--(.+?)--\}|\{~~(.*?)~>(.*?)~~\}|\{==(.+?)==\}|\{>>(.*?)<<\})"_s);
    const QString body = splitFrontMatter(note).body.toString();
    *toc = false;
    QStringList lines;
    // Code is left as written: a fence closes only with its own mark, at least as long, and a
    // line four spaces or a tab in is code unless it is part of a list.
    QString openFence;
    static const QRegularExpression fence(uR"(^\s{0,3}(```+|~~~+))"_s);
    static const QRegularExpression indented(uR"(^(?: {4}|\t)(?!\s*(?:[-*+]|\d+[.)])\s))"_s);
    for (const QString &line : body.split(u'\n')) {
        const QRegularExpressionMatch mark = fence.match(line);
        if (!openFence.isEmpty()) {
            if (mark.hasMatch() && mark.captured(1).front() == openFence.front() &&
                mark.captured(1).size() >= openFence.size())
                openFence.clear();
            lines << line;
            continue;
        }
        if (mark.hasMatch()) {
            openFence = mark.captured(1);
            lines << line;
            continue;
        }
        if (indented.match(line).hasMatch()) {
            lines << line;
            continue;
        }
        if (isTocMarker(line)) {
            *toc = true;
            continue;
        }
        // A reference's path on this computer, outside the vault, is no target for Pandoc.
        if (const QRegularExpressionMatch m = reference.match(line); m.hasMatch()) {
            const QString target = bare(m.captured(2));
            if (!scheme.match(target).hasMatch() && !target.startsWith(u'#')) {
                const QString path = embedPath(target);
                lines << m.captured(1) + (path.isEmpty() ? u"#"_s : u"<%1>"_s.arg(path)) +
                             m.captured(3);
                continue;
            }
        }
        // Code spans keep what is in them, so matches are found with them blanked.
        QString text = line;
        for (const QRegularExpression *pattern : {&critic, &image}) {
            static const QRegularExpression span(uR"((`+)(.+?)\1)"_s);
            QString prose = text;
            for (const QRegularExpressionMatch &m : span.globalMatch(text))
                prose.replace(m.capturedStart(), m.capturedLength(),
                              QString(m.capturedLength(), u' '));
            // Between the pictures read, anything else written as one, which the pattern could
            // not read, becomes a plain link, whose target Pandoc never opens.
            const auto between = [&](qsizetype from, qsizetype to) {
                QString kept = text.mid(from, to - from);
                if (pattern != &image)
                    return kept;
                for (qsizetype i = to - 2; i >= from; --i) {
                    if (prose.at(i) == u'!' && prose.at(i + 1) == u'[')
                        kept.remove(i - from, 1);
                }
                return kept;
            };
            QString out;
            qsizetype at = 0;
            for (const QRegularExpressionMatch &m : pattern->globalMatch(prose)) {
                const auto part = [&](int n) {
                    return text.mid(m.capturedStart(n), m.capturedLength(n));
                };
                out += between(at, m.capturedStart());
                if (pattern == &critic) {
                    // Edits made: what was added or put in, never what went or a comment.
                    out += part(1) + part(4) + part(5);
                } else {
                    const QString target = bare(part(2));
                    const QString path =
                        scheme.match(target).hasMatch() ? QString() : embedPath(target);
                    out += path.isEmpty() ? part(1) : u"![%1](<%2>)"_s.arg(part(1), path);
                }
                at = m.capturedEnd();
            }
            text = out + between(at, text.size());
        }
        lines << text;
    }
    return lines.join(u'\n');
}

QStringList pdfEngines()
{
    return {u"pdflatex"_s, u"xelatex"_s, u"lualatex"_s, u"typst"_s, u"weasyprint"_s};
}

bool isLatexEngine(QStringView engine)
{
    return engine.endsWith(u"latex");
}

QString missingTexFile(QStringView said)
{
    static const QRegularExpression missing(uR"(File `([^']+)' not found)"_s);
    return missing.matchView(said).captured(1);
}

QStringList pandocArguments(const QString &format, const QString &preset, const QString &input,
                            const QString &output, const QString &title, bool toc,
                            const QString &resources, const QString &presets, const QString &engine)
{
    const bool pdf = format == u"pdf"_s;
    // A note's raw TeX or HTML could have Pandoc read any file it can, so neither is let in.
    QStringList arguments{u"--from=markdown-raw_tex-raw_html-raw_attribute"_s,
                          u"--to=%1"_s.arg(format), u"--output=%1"_s.arg(output),
                          u"--resource-path=%1"_s.arg(resources),
                          u"--metadata=title:%1"_s.arg(title)};
    if (format == u"html"_s || pdf)
        arguments << u"--standalone"_s;
    if (format == u"html"_s)
        arguments << u"--embed-resources"_s;
    if (toc)
        arguments << u"--toc"_s;
    if (pdf && !engine.isEmpty())
        arguments << u"--pdf-engine=%1"_s.arg(engine);
    const bool typst = pdf && engine == u"typst"_s;
    if (typst) {
        // Typst reads only below its root, and Pandoc's file for it is not where the pictures are.
        // A note can name no file in it, as exportMarkdown() keeps pictures to the vault's.
        arguments << u"--pdf-engine-opt=--root=/"_s;
        // Typst stops on Pandoc's template without a font; this one comes with Typst.
        if (preset != u"manuscript"_s)
            arguments << u"--variable=mainfont:Libertinus Serif"_s;
    }
    if (preset == u"manuscript"_s) {
        const QDir files(presets);
        if (format == u"docx"_s || format == u"odt"_s)
            arguments << u"--reference-doc=%1"_s.arg(files.filePath(u"manuscript."_s + format));
        else if (typst)
            arguments << u"--metadata-file=%1"_s.arg(files.filePath(u"manuscript.yaml"_s))
                      << u"--variable=include-before:#set par(leading: 1.6em, spacing: 1.6em, "
                         "first-line-indent: 0.5in)"_s;
        else if (pdf && engine != u"weasyprint"_s)
            arguments << u"--variable=fontfamily:courier"_s << u"--variable=fontsize:12pt"_s
                      << u"--variable=linestretch:2"_s << u"--variable=geometry:margin=1in"_s;
        else
            arguments << u"--css=%1"_s.arg(files.filePath(u"manuscript.css"_s));
    }
    arguments << input;
    return arguments;
}

QStringList pandocEnvironment()
{
    return {u"openin_any=p"_s, u"openout_any=p"_s};
}

} // namespace jot
