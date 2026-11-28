// Theme.cpp
#include "Theme.h"

#include <QApplication>
#include <QPalette>
#include <QStringList>

namespace Theme {

namespace {

// First installed family wins, so the same code looks native on Windows and Linux.
const QStringList UI_FAMILIES = {"Segoe UI", "Inter", "Helvetica Neue", "Arial", "sans-serif"};
const QStringList CODE_FAMILIES = {"Cascadia Mono", "Consolas", "JetBrains Mono",
                                   "DejaVu Sans Mono", "monospace"};

QFont makeFont(const QStringList& families, QFont::StyleHint hint)
{
    QFont font;
    font.setFamilies(families);
    font.setStyleHint(hint);
    return font;
}

// Replaces @name placeholders in the style sheet with palette colours, so the sheet below
// reads like a design document instead of a wall of hex codes.
QString fillColours(QString sheet)
{
    const QList<QPair<QString, QColor>> colours = {
        {"@accentDark", accentDark},     {"@accentSoft", accentSoft},
        {"@accentFaint", accentFaint},   {"@accent", accent},
        {"@window", windowBackground},   {"@surface", surface},
        {"@borderStrong", borderStrong}, {"@border", border},
        {"@textPrimary", textPrimary},   {"@textSecondary", textSecondary},
        {"@textMuted", textMuted},       {"@error", error},
        {"@success", success},
    };
    // Longer names first ("@accentDark" before "@accent") so no name eats a prefix of another.
    for (const auto& [name, colour] : colours)
        sheet.replace(name, colour.name());
    return sheet;
}

const char* STYLE_SHEET = R"(
QMainWindow, QDialog { background: @window; }
QWidget { color: @textPrimary; }
QToolTip { background: @textPrimary; color: white; border: none; padding: 4px 6px; }

QTabWidget::pane { border: 1px solid @border; border-radius: 8px; background: @surface; top: -1px; }
QTabBar::tab { background: transparent; color: @textSecondary; padding: 8px 16px;
               border: none; border-bottom: 2px solid transparent; margin-right: 2px; }
QTabBar::tab:hover { color: @textPrimary; }
QTabBar::tab:selected { color: @accent; border-bottom: 2px solid @accent; font-weight: 600; }

QPushButton { background: @accent; color: white; border: none; border-radius: 6px;
              padding: 7px 16px; font-weight: 600; }
QPushButton:hover { background: @accentDark; }
QPushButton:disabled { background: @borderStrong; color: @surface; }
QPushButton[flat="true"] { background: @surface; color: @textPrimary;
                           border: 1px solid @borderStrong; font-weight: normal; }
QPushButton[flat="true"]:hover { border-color: @accent; color: @accent; }
QPushButton[flat="true"]:disabled { color: @textMuted; border-color: @border; }
QPushButton[flat="true"]:checked { background: @accent; color: white; border-color: @accent; }

QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 4px; }
QToolButton:hover { background: @accentFaint; border-color: @accentSoft; }

QLineEdit, QSpinBox { background: @surface; border: 1px solid @borderStrong; border-radius: 6px;
                      padding: 5px 8px;
                      selection-background-color: @accentSoft; selection-color: @textPrimary; }
QLineEdit:focus, QSpinBox:focus { border: 1px solid @accent; }
QComboBox { padding: 5px 8px; }
QComboBox QAbstractItemView { background: @surface; border: 1px solid @border;
                              selection-background-color: @accentSoft; selection-color: @textPrimary; }

QPlainTextEdit, QTextEdit { background: @surface; border: 1px solid @border; border-radius: 8px;
                            selection-background-color: @accentSoft; selection-color: @textPrimary; }
QPlainTextEdit:focus, QTextEdit:focus { border: 1px solid @accent; }

QTableView, QTableWidget, QListView, QListWidget, QTreeView, QTreeWidget {
    background: @surface; alternate-background-color: @window; border: 1px solid @border;
    border-radius: 8px; gridline-color: @border;
    selection-background-color: @accentSoft; selection-color: @textPrimary; }
QHeaderView::section { background: @window; color: @textSecondary; border: none;
                       border-bottom: 1px solid @border; padding: 6px 8px; font-weight: 600; }
QTableCornerButton::section { background: @window; border: none; }

QGraphicsView { background: @surface; border: 1px solid @border; border-radius: 8px; }

QGroupBox { border: 1px solid @border; border-radius: 8px; margin-top: 14px; padding: 12px 8px 8px 8px;
            background: @surface; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: @textSecondary; }

QFrame[role="card"] { background: @surface; border: 1px solid @border; border-radius: 8px; }

QLabel[role="title"] { font-size: 15pt; font-weight: 600; color: @textPrimary; }
QLabel[role="subtitle"] { color: @textSecondary; }
QLabel[role="status"] { color: @textMuted; font-size: 9pt; }
QLabel[role="success"] { color: @success; font-weight: 600; }
QLabel[role="error"] { color: @error; font-weight: 600; }

QSlider::groove:horizontal { height: 4px; background: @border; border-radius: 2px; }
QSlider::sub-page:horizontal { background: @accentSoft; border-radius: 2px; }
QSlider::handle:horizontal { background: @surface; border: 2px solid @accent; width: 10px;
                             margin: -5px 0; border-radius: 7px; }
QSlider::handle:horizontal:hover { background: @accentFaint; }
QSlider::handle:horizontal:disabled { border-color: @borderStrong; }

QSplitter::handle { background: transparent; }
QSplitter::handle:horizontal { width: 8px; }
QSplitter::handle:vertical { height: 8px; }

QStatusBar { background: @surface; border-top: 1px solid @border; color: @textSecondary; }
QStatusBar::item { border: none; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle { background: @borderStrong; border-radius: 3px; }
QScrollBar::handle:vertical { min-height: 24px; }
QScrollBar::handle:horizontal { min-width: 24px; }
QScrollBar::handle:hover { background: @textMuted; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)";

}   // namespace

QFont uiFont(qreal pointSize, QFont::Weight weight)
{
    QFont font = makeFont(UI_FAMILIES, QFont::SansSerif);
    font.setPointSizeF(pointSize);
    font.setWeight(weight);
    return font;
}

QFont codeFont(qreal pointSize)
{
    QFont font = makeFont(CODE_FAMILIES, QFont::Monospace);
    font.setFixedPitch(true);
    font.setPointSizeF(pointSize);
    return font;
}

QFont diagramFont(int pixelSize, QFont::Weight weight)
{
    QFont font = makeFont(UI_FAMILIES, QFont::SansSerif);
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    return font;
}

QFont diagramCodeFont(int pixelSize)
{
    QFont font = makeFont(CODE_FAMILIES, QFont::Monospace);
    font.setFixedPitch(true);
    font.setPixelSize(pixelSize);
    return font;
}

QString styleSheet()
{
    return fillColours(QString::fromUtf8(STYLE_SHEET));
}

void apply(QApplication& app)
{
    // Fusion draws the same on every platform and respects style sheets fully.
    app.setStyle("Fusion");
    app.setFont(uiFont());

    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, windowBackground);
    palette.setColor(QPalette::Base, surface);
    palette.setColor(QPalette::AlternateBase, windowBackground);
    palette.setColor(QPalette::Text, textPrimary);
    palette.setColor(QPalette::WindowText, textPrimary);
    palette.setColor(QPalette::ButtonText, textPrimary);
    // Fusion paints the combo box arrow button with these; light greys keep it unobtrusive.
    palette.setColor(QPalette::Button, surface);
    palette.setColor(QPalette::Light, surface);
    palette.setColor(QPalette::Midlight, windowBackground);
    palette.setColor(QPalette::Mid, border);
    palette.setColor(QPalette::Dark, borderStrong);
    palette.setColor(QPalette::Shadow, borderStrong);
    palette.setColor(QPalette::Highlight, accentSoft);
    palette.setColor(QPalette::HighlightedText, textPrimary);
    palette.setColor(QPalette::PlaceholderText, textMuted);
    app.setPalette(palette);

    app.setStyleSheet(styleSheet());
}

}   // namespace Theme
