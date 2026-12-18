#pragma once

#include "greylock/ThemeSpec.h"
#include "greylock/ui/Theme.h"
#include "jot/Diagram.h"

#include <QColor>
#include <QFont>
#include <QObject>
#include <QQmlEngine>

namespace jot {

/// The `AppTheme` singleton: Jot's own visual values, beside the `Theme` the apps share from
/// core. It reads the same theme file, so it changes when `Theme` does.
class AppTheme : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(AppTheme)
    QML_SINGLETON

    /// The font notes are written in: the theme's [editor] family, or its usual one.
    Q_PROPERTY(QString editorFontFamily READ editorFontFamily NOTIFY changed)
    /// An emoji beside a row's name: a little larger than the name, as at the name's size Qt's
    /// scaling of color emoji drops an edge of some at fractional scales.
    Q_PROPERTY(int emojiSize READ emojiSize NOTIFY textScaleChanged)
    /// The room an emoji at emojiSize is given, so names after different ones line up.
    Q_PROPERTY(int emojiBox READ emojiBox NOTIFY textScaleChanged)
    /// Vi's Insert and Visual modes, as stickers in the theme's calendar colors: green and amber.
    Q_PROPERTY(QColor insertMode READ insertMode NOTIFY changed)
    Q_PROPERTY(QColor insertModeText READ insertModeText NOTIFY changed)
    Q_PROPERTY(QColor visualMode READ visualMode NOTIFY changed)
    Q_PROPERTY(QColor visualModeText READ visualModeText NOTIFY changed)

    /// Vi's block cursor, faint enough to read the character under it.
    Q_PROPERTY(qreal blockCursorOpacity READ blockCursorOpacity CONSTANT)
    /// The title bar, which is also the toolbar.
    Q_PROPERTY(int titleBarHeight READ titleBarHeight CONSTANT)
    /// The middle column of notes, between the sidebar and the note.
    Q_PROPERTY(int noteListWidth READ noteListWidth CONSTANT)
    /// The narrowest the note gets, however wide the columns beside it were dragged.
    Q_PROPERTY(int editorMinWidth READ editorMinWidth CONSTANT)
    /// The room the note keeps before the columns beside it put themselves away.
    Q_PROPERTY(int noteRoomWidth READ noteRoomWidth CONSTANT)
    /// The widest a note's text runs, so lines stay easy to read on a wide window.
    Q_PROPERTY(int editorWidth READ editorWidth CONSTANT)
    /// The tallest an image shows inline in a note.
    Q_PROPERTY(int imageHeight READ imageHeight CONSTANT)
    /// The corner handle a picture is resized by, the room around it that takes a press, and
    /// the narrowest a picture can be dragged to.
    Q_PROPERTY(int resizeHandle READ resizeHandle CONSTANT)
    Q_PROPERTY(int resizeHandleSlop READ resizeHandleSlop CONSTANT)
    Q_PROPERTY(int imageMinWidth READ imageMinWidth CONSTANT)
    /// How far each notebook steps in from the one holding it.
    Q_PROPERTY(int treeIndent READ treeIndent CONSTANT)
    /// A row of a compact form, such as a note's properties.
    Q_PROPERTY(int compactRowHeight READ compactRowHeight CONSTANT)
    /// A compact form's labels, and the narrowest of its pickers.
    Q_PROPERTY(int formLabelWidth READ formLabelWidth CONSTANT)
    Q_PROPERTY(int formPickerWidth READ formPickerWidth CONSTANT)
    /// A two-way switch such as the format row's Formatted and Source.
    Q_PROPERTY(int switchHeight READ switchHeight CONSTANT)

public:
    /// The process-wide instance, which QML also receives.
    static AppTheme *instance();
    static AppTheme *create(QQmlEngine *, QJSEngine *);

    /// The font notes are written in for a Settings choice: "mono" is the theme's mono
    /// family, "serif" its display one, and anything else its editor one. A theme that
    /// leaves a family empty gets the system's monospace or serif font for it.
    Q_INVOKABLE QString noteFontFamily(const QString &choice) const;
    /// What a to-do's priority is flagged in: red for 1, urgent, then the theme's own orange and
    /// blue for 2 and 3, and muted text for 4, low. Clear for none.
    Q_INVOKABLE QColor priorityColor(int priority) const;
    /// The color callouts of `kind`, as "tip", are drawn in.
    Q_INVOKABLE QColor calloutColor(const QString &kind) const;
    /// What a note type's `color` is drawn in: a named hue at the accent's own lightness, so it
    /// suits the theme, a `#rrggbb` color as it is, or muted text for none.
    Q_INVOKABLE QColor typeColor(const QString &color) const;
    /// The icon a suggestion shows for its note's `type`, as `{name, color}` for a Glyph, or null
    /// when it has none the vault knows. Called with `Vault.typeLooks`, so the binding follows it.
    Q_INVOKABLE QVariant typeIcon(const QVariantMap &looks, const QVariantMap &item) const;
    /// The widest stretch of `text` in `font` that a line cannot break inside, by the same
    /// rules text wraps by: a word, or a single character of text written without spaces.
    Q_INVOKABLE qreal widestUnbreakable(const QString &text, const QFont &font) const;
    /// How wide a column of text is to hold lines of `characters` in `font`: exactly that many of
    /// its characters when `exact`, as for monospace, else an ordinary line of prose that long,
    /// with a little to spare. No limit for 0.
    Q_INVOKABLE qreal columnWidth(int characters, const QFont &font, bool exact) const;
    /// The pixel size, from `font`'s own down to `smallest`, at which no unbreakable stretch of
    /// `text` is wider than `width`; `smallest` when none is small enough.
    Q_INVOKABLE int fittingPixelSize(const QString &text, const QFont &font, qreal width,
                                     int smallest) const;

    QString editorFontFamily() const
    {
        return spec().editor.family.isEmpty() ? spec().type.family : spec().editor.family;
    }
    int emojiSize() const { return theme().scaled(16); }
    int emojiBox() const { return theme().scaled(20); }
    QColor insertMode() const { return sticker(kInsertHue, Part::Fill); }
    QColor insertModeText() const { return sticker(kInsertHue, Part::Ink); }
    QColor visualMode() const { return sticker(kVisualHue, Part::Fill); }
    QColor visualModeText() const { return sticker(kVisualHue, Part::Ink); }

    qreal blockCursorOpacity() const { return 0.45; }
    int titleBarHeight() const { return 58; }
    int noteListWidth() const { return 320; }
    int editorMinWidth() const { return 240; }
    int noteRoomWidth() const { return 480; }
    int editorWidth() const { return 760; }
    int imageHeight() const { return 360; }
    int resizeHandle() const { return 14; }
    int resizeHandleSlop() const { return 4; }
    int imageMinWidth() const { return 32; }
    int treeIndent() const { return 14; }
    int compactRowHeight() const { return 24; }
    int formLabelWidth() const { return 92; }
    int formPickerWidth() const { return 140; }
    int switchHeight() const { return 26; }

    /// The theme as diagrams in notes are drawn, in the note's own font and size.
    [[nodiscard]] DiagramStyle diagramStyle(const QString &family, int pixelSize) const;

Q_SIGNALS:
    void changed();
    void textScaleChanged();

private:
    explicit AppTheme(QObject *parent = nullptr);
    [[nodiscard]] static greylock::ui::Theme &theme() { return *greylock::ui::Theme::instance(); }
    [[nodiscard]] static const greylock::ThemeSpec &spec() { return theme().spec(); }
    static constexpr double kInsertHue = 155;
    static constexpr double kVisualHue = 75;
    enum class Part { Fill, Ink, Edge };
    [[nodiscard]] QColor sticker(double hue, Part part) const;
    [[nodiscard]] DiagramStyle diagramColors() const;
};

} // namespace jot
