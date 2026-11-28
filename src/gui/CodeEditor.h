// CodeEditor.h
// The source editor of the Compiler page (and the read-only viewer of the translated program): a
// plain-text editor
// with a line-number gutter, a highlighted current line, coloured syntax and red/orange marks
// on the lines that have diagnostics. The colouring is done by a tiny hand-written scanner,
// the same idea as the compiler's own lexer, only much more forgiving.
#pragma once

#include "../core/Language.h"

#include <QColor>
#include <QPlainTextEdit>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <map>

class SyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    SyntaxHighlighter(QTextDocument* document, Language language);
    // Changes the keyword lists and comment rules, then colours the whole text again.
    void setLanguage(Language language);

protected:
    void highlightBlock(const QString& text) override;

private:
    // The block state remembers whether a line ends inside a /* comment */, so the next line
    // knows where it starts. That is the only thing a line needs to know about its neighbours.
    enum BlockState { Normal = 0, InsideBlockComment = 1 };

    int highlightBlockComment(const QString& text, int start);
    int highlightQuoted(const QString& text, int start);
    int highlightNumber(const QString& text, int start);
    int highlightWord(const QString& text, int start);

    Language language;
    QTextCharFormat keywordFormat;
    QTextCharFormat typeFormat;
    QTextCharFormat stringFormat;
    QTextCharFormat numberFormat;
    QTextCharFormat commentFormat;
    QTextCharFormat directiveFormat;
};

class CodeEditor : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit CodeEditor(QWidget* parent = nullptr, Language language = Language::Cpp);

    // The language the text is written in: it decides the colours, and in Python, Enter after
    // a line ending with ':' opens an indented block.
    void setLanguage(Language language);
    Language language() const { return codeLanguage; }

    // Marks a 1-based line with a coloured background and a wavy underline (diagnostics).
    // An error mark wins over a warning mark on the same line.
    void markLine(int line, const QColor& colour);
    void clearMarks();

    // Moves the cursor to a 1-based line (and column, when known), scrolls it into view and
    // takes the focus.
    void goToLine(int line, int column = 1);
    // Selects `length` characters from a 1-based line and column, without taking the focus.
    void selectText(int line, int column, int length);

    // Used by the gutter widget, which lives inside the editor's left margin.
    int gutterWidth() const;
    void paintGutter(QPaintEvent* event);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void updateGutterWidth();
    void updateGutter(const QRect& rect, int dy);
    void refreshLineDecorations();
    QList<QTextEdit::ExtraSelection> markSelections() const;
    void insertNewLineWithIndent();
    bool removeOneIndentLevel();
    void onContentsChange(int position, int charsRemoved, int charsAdded);

    QWidget* gutter;
    SyntaxHighlighter* highlighter;
    Language codeLanguage;
    std::map<int, QColor> markedLines;   // 1-based line -> mark colour
};
