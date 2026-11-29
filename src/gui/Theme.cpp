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
        {"@success", success},           {"@cardBorder", cardBorder},
        {"@controlBorder", controlBorder}, {"@focusRing", focusRing},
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

QLabel[role="cardTitle"] { color: #6B7280; font-size: 9pt; font-weight: 600; }
QLabel[role="verdictOk"] { color: #15803D; background: #F0FDF4; border: 1px solid #BBF7D0;
                           border-radius: 6px; padding: 6px 8px; font-weight: 600; }
QLabel[role="verdictBad"] { color: #B91C1C; background: #FEF2F2; border: 1px solid #FECACA;
                            border-radius: 6px; padding: 6px 8px; font-weight: 600; }

/* Automata Lab only (scoped by the page's object name, so the Compiler page is unaffected).
   TransitionTable and the "TEST A WORD" card (#simulationCard) style themselves. */
QWidget#automataLab { background: @window; }
#automataLab QFrame[role="card"], #automataLab QFrame#canvasCard {
    background: @surface; border: 1px solid @cardBorder; border-radius: 10px; }
#automataLab QGraphicsView { border: none; border-radius: 10px; }
#automataLab QWidget#playbackBar { background: @surface; border-top: 1px solid @cardBorder;
                                   border-bottom-left-radius: 10px; border-bottom-right-radius: 10px; }
#automataLab QScrollArea[role="trace"] { background: #F9FAFB; border: 1px solid @cardBorder; border-radius: 6px; }
#automataLab QLabel[role="trace"] { background: #F9FAFB; padding: 4px 8px; border-radius: 6px; }

#automataLab QLabel[role="labTitle"] { font-size: 16pt; font-weight: 600; color: #0F172A; }
#automataLab QLabel[role="cardTitle"] { color: #64748B; font-size: 9pt; font-weight: 600; }
#automataLab QLabel[role="subtitle"] { color: #64748B; }
#automataLab QLabel[role="status"] { color: #64748B; font-size: 9pt; }
#automataLab QLabel[role="caption"] { background: #CC0F172A; color: white; border-radius: 8px; font-size: 11pt; }
#automataLab QLabel[role="canvasHint"] { color: #94A3B8; font-size: 12pt; background: transparent; }

/* Buttons: white outlines; the accent only for Build, Run, Play and the active segment. */
#automataLab QPushButton, #automataLab QToolButton[iconButton="true"], #automataLab QToolButton[menuButton="true"] {
    background: @surface; color: #334155; border: 1px solid @controlBorder;
    border-radius: 8px; padding: 0 14px; min-height: 30px; font-weight: normal; }
#automataLab QToolButton[iconButton="true"] { padding: 0; font-size: 11pt; }
#automataLab QToolButton[menuButton="true"]::menu-indicator { image: none; width: 0; }
#automataLab QToolButton[iconButton="true"]::menu-indicator { image: none; width: 0; }
#automataLab QPushButton:hover, #automataLab QToolButton[iconButton="true"]:hover,
#automataLab QToolButton[menuButton="true"]:hover { background: #F1F5F9; color: #0F172A; }
#automataLab QPushButton:pressed, #automataLab QToolButton[iconButton="true"]:pressed,
#automataLab QToolButton[menuButton="true"]:pressed { background: #E2E8F0; }
#automataLab QToolButton[iconButton="true"]:checked { background: @surface; color: #334155; }
#automataLab QPushButton:disabled, #automataLab QToolButton[iconButton="true"]:disabled {
    background: @surface; color: #CBD5E1; border-color: #EEF2F6; }
#automataLab QPushButton:focus, #automataLab QToolButton[iconButton="true"]:focus { border: 1px solid @focusRing; }
#automataLab QToolButton[overlay="true"] { background: rgba(255, 255, 255, 230); }

#automataLab QPushButton[segment="first"], #automataLab QPushButton[segment="middle"],
#automataLab QPushButton[segment="last"] { border-radius: 0; padding: 0 12px; margin: 0; }
#automataLab QPushButton[segment="first"] { border-top-left-radius: 8px; border-bottom-left-radius: 8px; }
#automataLab QPushButton[segment="middle"] { border-left: none; }
#automataLab QPushButton[segment="last"] { border-left: none; border-top-right-radius: 8px; border-bottom-right-radius: 8px; }

#automataLab QPushButton[primary="true"], #automataLab QToolButton[primary="true"],
#automataLab QPushButton[segment="first"]:checked, #automataLab QPushButton[segment="middle"]:checked, #automataLab QPushButton[segment="last"]:checked {
    background: @accent; color: white; border: 1px solid @accent; font-weight: 600; }
#automataLab QPushButton[primary="true"]:hover, #automataLab QToolButton[primary="true"]:hover,
#automataLab QPushButton[segment="first"]:checked:hover, #automataLab QPushButton[segment="middle"]:checked:hover, #automataLab QPushButton[segment="last"]:checked:hover { background: @accentDark; border-color: @accentDark; color: white; }
#automataLab QPushButton[primary="true"]:pressed, #automataLab QToolButton[primary="true"]:pressed,
#automataLab QPushButton[segment="first"]:checked:pressed, #automataLab QPushButton[segment="middle"]:checked:pressed, #automataLab QPushButton[segment="last"]:checked:pressed { background: #1E40AF; border-color: #1E40AF; }
#automataLab QPushButton[primary="true"]:disabled, #automataLab QToolButton[primary="true"]:disabled {
    background: #BFDBFE; border-color: #BFDBFE; color: white; }

#automataLab QToolButton[role="sectionHeader"] { background: transparent; border: none; color: #64748B;
                                                 font-weight: 600; padding: 4px 2px; text-align: left; }
#automataLab QToolButton[role="sectionHeader"]:hover { color: #0F172A; }

#automataLab QLineEdit { border: 1px solid @controlBorder; border-radius: 8px; padding: 4px 10px; }
#automataLab QLineEdit:focus { border: 1px solid @accent; }
#automataLab QLineEdit[invalid="true"] { border: 1px solid @error; }

#automataLab QListWidget[role="history"] { border: 1px solid @cardBorder; border-radius: 8px; background: @surface;
                                           font-size: 9pt; padding: 2px; }
#automataLab QListWidget[role="history"]::item { padding: 3px 6px; border-radius: 4px; }
#automataLab QListWidget[role="history"]::item:selected { background: @accentFaint; color: #0F172A; }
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
