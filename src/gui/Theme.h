// Theme.h
// The visual identity of CompilerStudio in one place: the colour palette, the two fonts
// (interface + code) and the application style sheet. Every page uses these values instead of
// hard-coding colours, so the whole app stays consistent (light theme, one blue accent).
#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;

namespace Theme {

// Palette. One accent colour; everything else is a neutral slate grey.
inline const QColor accent("#2563EB");          // buttons, selection, highlighted states
inline const QColor accentDark("#1D4ED8");      // pressed / hover accent, text on soft accent
inline const QColor accentSoft("#DBEAFE");      // light accent fill (selected rows, terminals)
inline const QColor accentFaint("#EFF6FF");     // very light accent background
inline const QColor windowBackground("#F8FAFC");
inline const QColor surface("#FFFFFF");         // cards, editors, tables, diagrams
inline const QColor border("#E2E8F0");
inline const QColor borderStrong("#CBD5E1");
inline const QColor textPrimary("#0F172A");
inline const QColor textSecondary("#475569");
inline const QColor textMuted("#94A3B8");
inline const QColor diagramLine("#64748B");     // edges and arrows of the diagrams
inline const QColor error("#DC2626");
inline const QColor warning("#D97706");
inline const QColor success("#16A34A");
// Automata Lab controls: card borders, grey outline buttons and the keyboard focus ring.
inline const QColor cardBorder("#E5E7EB");
inline const QColor controlBorder("#D1D5DB");
inline const QColor focusRing("#60A5FA");

// Interface font (Segoe UI on Windows, Inter or the system sans-serif elsewhere).
QFont uiFont(qreal pointSize = 10, QFont::Weight weight = QFont::Normal);

// Monospace font for the code editor, the Java output and token lexemes.
QFont codeFont(qreal pointSize = 10);

// Same fonts sized in pixels, for QGraphicsScene drawings: a scene is measured in pixels,
// so pixel sizes keep the diagrams identical on every screen DPI.
QFont diagramFont(int pixelSize, QFont::Weight weight = QFont::Normal);
QFont diagramCodeFont(int pixelSize);

// The Qt style sheet of the whole application. Widgets can opt into variants with
// dynamic properties:
//   QPushButton  property "flat" = true      -> secondary (outlined) button
//   QLabel       property "role" = "title"   -> page title
//                property "role" = "subtitle"-> muted helper text
//                property "role" = "status"  -> small status text
//                property "role" = "success" / "error" -> coloured verdict text
//                property "role" = "cardTitle" -> small grey upper-case card title
//                property "role" = "verdictOk" / "verdictBad" -> boxed green / red result
//   QFrame       property "role" = "card"    -> white rounded panel with a border
// Inside the Automata Lab (object name "automataLab") buttons are white outlines; the
// property "primary" = true makes a blue main action, "segment" = first/middle/last a joined
// segmented-control button (blue when checked), "iconButton" = true a 32x32 QToolButton,
// "overlay" = true one floating on the canvas; QLabel roles "labTitle", "caption" and
// "canvasHint"; QLineEdit "invalid" = true a red border.
QString styleSheet();

// Sets the default font, palette and style sheet on the application.
void apply(QApplication& app);

}   // namespace Theme
