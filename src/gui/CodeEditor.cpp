// CodeEditor.cpp
#include "CodeEditor.h"

#include "Theme.h"

#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QSet>
#include <QTextBlock>

namespace {

const int INDENT_WIDTH = 4;
const int GUTTER_PADDING = 12;   // space on both sides of the line numbers

// Syntax colours. They sit next to the theme's slate greys: saturated enough to tell the
// categories apart, dark enough to stay readable on white.
const QColor KEYWORD_COLOUR("#1D4ED8");
const QColor TYPE_COLOUR("#0E7490");
const QColor STRING_COLOUR("#15803D");
const QColor NUMBER_COLOUR("#C2410C");
const QColor COMMENT_COLOUR("#94A3B8");
const QColor DIRECTIVE_COLOUR("#7C3AED");
const QColor CURRENT_LINE_COLOUR("#F1F5F9");

// Keywords and type names of each language. The lists cover both the Mini subsets (the
// source editor) and what the generators write (the output viewer), so the helper classes of the
// translated programs (Scanner, CultureInfo, ...) are coloured as types too.
struct WordLists {
    QSet<QString> keywords;
    QSet<QString> types;
};

const WordLists& wordsFor(Language language)
{
    static const WordLists cpp = {
        {"if", "else", "while", "for", "return", "cout", "cin", "endl", "true", "false", "using",
         "namespace", "std", "main", "static", "const", "auto", "void"},
        {"int", "float", "double", "char", "bool", "string", "long", "size_t"}};
    static const WordLists java = {
        {"if", "else", "while", "for", "return", "true", "false", "public", "private", "static",
         "class", "import", "new", "void", "final", "throws", "try", "catch", "null"},
        {"int", "float", "double", "char", "boolean", "String", "long", "Scanner", "System",
         "Integer", "Double", "Float", "Math", "Locale", "BigDecimal", "MathContext",
         "RoundingMode", "StringBuilder"}};
    static const WordLists csharp = {
        {"if", "else", "while", "for", "return", "true", "false", "public", "private", "static",
         "class", "using", "new", "void", "readonly", "null", "out"},
        {"int", "float", "double", "char", "bool", "string", "long", "var", "Console",
         "Convert", "Environment", "CultureInfo", "Math", "StringBuilder"}};
    static const WordLists python = {
        {"if", "elif", "else", "while", "for", "in", "and", "or", "not", "True", "False", "pass",
         "import", "def", "return", "global", "None", "is", "from"},
        {"print", "input", "int", "float", "str", "range", "exit", "sys", "len", "abs", "struct",
         "math"}};
    switch (language) {
    case Language::Java:   return java;
    case Language::CSharp: return csharp;
    case Language::Python: return python;
    default:               return cpp;
    }
}

QTextCharFormat makeFormat(const QColor& colour, bool bold = false, bool italic = false)
{
    QTextCharFormat format;
    format.setForeground(colour);
    if (bold)
        format.setFontWeight(QFont::DemiBold);
    format.setFontItalic(italic);
    return format;
}

bool isWordStart(QChar c)
{
    return c.isLetter() || c == '_';
}

bool isWordPart(QChar c)
{
    return c.isLetterOrNumber() || c == '_';
}

// The narrow strip on the left of the editor that shows line numbers. All the drawing is
// done by the editor itself, which knows where every line is.
class Gutter : public QWidget {
public:
    explicit Gutter(CodeEditor* owner) : QWidget(owner), editor(owner) {}

    QSize sizeHint() const override { return QSize(editor->gutterWidth(), 0); }

protected:
    void paintEvent(QPaintEvent* event) override { editor->paintGutter(event); }

private:
    CodeEditor* editor;
};

}   // namespace

SyntaxHighlighter::SyntaxHighlighter(QTextDocument* document, Language language)
    : QSyntaxHighlighter(document), language(language)
{
    keywordFormat = makeFormat(KEYWORD_COLOUR, true);
    typeFormat = makeFormat(TYPE_COLOUR);
    stringFormat = makeFormat(STRING_COLOUR);
    numberFormat = makeFormat(NUMBER_COLOUR);
    commentFormat = makeFormat(COMMENT_COLOUR, false, true);
    directiveFormat = makeFormat(DIRECTIVE_COLOUR);
}

void SyntaxHighlighter::setLanguage(Language newLanguage)
{
    if (newLanguage == language)
        return;
    language = newLanguage;
    rehighlight();
}

// Scans one line from left to right, like a lexer: at each position decide what kind of
// lexeme starts here, colour it, and continue right after it.
void SyntaxHighlighter::highlightBlock(const QString& text)
{
    setCurrentBlockState(Normal);
    // Python has only '#' comments, and '//' is its floor division; the C family has // and
    // /* */ comments, and '#' starts a preprocessor line in C++.
    const bool python = language == Language::Python;
    int position = 0;
    if (!python && previousBlockState() == InsideBlockComment)
        position = highlightBlockComment(text, 0);

    while (position < text.length()) {
        const QChar c = text[position];
        const QString twoChars = text.mid(position, 2);
        if ((!python && twoChars == "//") || (python && c == '#')) {
            setFormat(position, text.length() - position, commentFormat);
            return;
        }
        if (!python && twoChars == "/*")
            position = highlightBlockComment(text, position);
        else if (c == '"' || c == '\'')
            position = highlightQuoted(text, position);
        else if (c.isDigit())
            position = highlightNumber(text, position);
        else if (isWordStart(c))
            position = highlightWord(text, position);
        else if (c == '#' && language == Language::Cpp) {
            setFormat(position, text.length() - position, directiveFormat);
            return;
        } else
            ++position;
    }
}

// Colours from `start` up to the closing */ and returns the position after it. If the comment
// does not close on this line, the block state carries it over to the next line.
int SyntaxHighlighter::highlightBlockComment(const QString& text, int start)
{
    const int searchFrom = text.mid(start, 2) == "/*" ? start + 2 : start;
    const int close = text.indexOf("*/", searchFrom);
    if (close < 0) {
        setFormat(start, text.length() - start, commentFormat);
        setCurrentBlockState(InsideBlockComment);
        return text.length();
    }
    const int end = close + 2;
    setFormat(start, end - start, commentFormat);
    return end;
}

// A string or char literal: runs to the matching quote, skipping escaped characters.
int SyntaxHighlighter::highlightQuoted(const QString& text, int start)
{
    const QChar quote = text[start];
    int end = start + 1;
    while (end < text.length() && text[end] != quote)
        end += (text[end] == '\\') ? 2 : 1;
    end = qMin(end + 1, int(text.length()));
    setFormat(start, end - start, stringFormat);
    return end;
}

int SyntaxHighlighter::highlightNumber(const QString& text, int start)
{
    int end = start;
    while (end < text.length() && (text[end].isDigit() || text[end] == '.'))
        ++end;
    // Exponents (1e-05, 1.5E+10) and the float suffix of the C family (2.5f) belong to the
    // number too.
    if (end < text.length() && (text[end] == 'e' || text[end] == 'E')) {
        int exponent = end + 1;
        if (exponent < text.length() && (text[exponent] == '+' || text[exponent] == '-'))
            ++exponent;
        if (exponent < text.length() && text[exponent].isDigit()) {
            end = exponent;
            while (end < text.length() && text[end].isDigit())
                ++end;
        }
    }
    if (end < text.length() && (text[end] == 'f' || text[end] == 'F') &&
        language != Language::Python)
        ++end;
    setFormat(start, end - start, numberFormat);
    return end;
}

// Reads an identifier-shaped word, then looks it up in the keyword and type lists:
// exactly the "keyword lookup after the identifier DFA" trick of the real lexer.
int SyntaxHighlighter::highlightWord(const QString& text, int start)
{
    int end = start;
    while (end < text.length() && isWordPart(text[end]))
        ++end;
    const QString word = text.mid(start, end - start);
    const WordLists& words = wordsFor(language);
    if (words.keywords.contains(word))
        setFormat(start, end - start, keywordFormat);
    else if (words.types.contains(word))
        setFormat(start, end - start, typeFormat);
    return end;
}

CodeEditor::CodeEditor(QWidget* parent, Language language)
    : QPlainTextEdit(parent),
      gutter(new Gutter(this)),
      highlighter(new SyntaxHighlighter(document(), language)),   // owned by the document
      codeLanguage(language)
{
    setFont(Theme::codeFont(10.5));
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setTabStopDistance(INDENT_WIDTH * fontMetrics().horizontalAdvance(' '));
    document()->setDocumentMargin(8);

    connect(this, &QPlainTextEdit::blockCountChanged, this, &CodeEditor::updateGutterWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateGutter);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this,
            &CodeEditor::refreshLineDecorations);
    connect(document(), &QTextDocument::contentsChange, this, &CodeEditor::onContentsChange);

    updateGutterWidth();
    refreshLineDecorations();
}

void CodeEditor::setLanguage(Language language)
{
    codeLanguage = language;
    highlighter->setLanguage(language);
}

void CodeEditor::markLine(int line, const QColor& colour)
{
    if (line < 1 || line > blockCount())
        return;
    auto existing = markedLines.find(line);
    if (existing != markedLines.end() && existing->second == Theme::error)
        return;
    markedLines[line] = colour;
    refreshLineDecorations();
    gutter->update();
}

void CodeEditor::clearMarks()
{
    if (markedLines.empty())
        return;
    markedLines.clear();
    refreshLineDecorations();
    gutter->update();
}

void CodeEditor::goToLine(int line, int column)
{
    const QTextBlock block = document()->findBlockByNumber(qMax(0, line - 1));
    if (!block.isValid())
        return;
    QTextCursor cursor(block);
    cursor.setPosition(block.position() + qBound(0, column - 1, block.length() - 1));
    setTextCursor(cursor);
    centerCursor();
    setFocus();
}

void CodeEditor::selectText(int line, int column, int length)
{
    const QTextBlock block = document()->findBlockByNumber(line - 1);
    if (!block.isValid())
        return;
    const int start = block.position() + qBound(0, column - 1, block.length() - 1);
    const int end = qMin(start + length, block.position() + block.length() - 1);
    QTextCursor cursor(document());
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
    ensureCursorVisible();
}

int CodeEditor::gutterWidth() const
{
    // Room for at least three digits, so the text does not jump when line 100 appears.
    const int digits = qMax(3, int(QString::number(blockCount()).length()));
    return GUTTER_PADDING * 2 + digits * fontMetrics().horizontalAdvance('9');
}

void CodeEditor::updateGutterWidth()
{
    setViewportMargins(gutterWidth(), 0, 0, 0);
}

// Called when the editor scrolls or repaints: keep the gutter in step with the text.
void CodeEditor::updateGutter(const QRect& rect, int dy)
{
    if (dy != 0)
        gutter->scroll(0, dy);
    else
        gutter->update(0, rect.y(), gutter->width(), rect.height());
    if (rect.contains(viewport()->rect()))
        updateGutterWidth();
}

void CodeEditor::resizeEvent(QResizeEvent* event)
{
    QPlainTextEdit::resizeEvent(event);
    const QRect area = contentsRect();
    gutter->setGeometry(QRect(area.left(), area.top(), gutterWidth(), area.height()));
}

// Walks over the visible lines only and prints their numbers, right-aligned. The current
// line is darker; a line with a diagnostic is printed in that diagnostic's colour.
void CodeEditor::paintGutter(QPaintEvent* event)
{
    QPainter painter(gutter);
    painter.fillRect(event->rect(), Theme::surface);
    painter.setFont(font());

    const int currentLine = textCursor().blockNumber() + 1;
    QTextBlock block = firstVisibleBlock();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    while (block.isValid() && top <= event->rect().bottom()) {
        const int height = qRound(blockBoundingRect(block).height());
        const int line = block.blockNumber() + 1;
        if (block.isVisible() && top + height >= event->rect().top()) {
            QColor colour = (line == currentLine) ? Theme::textSecondary : Theme::textMuted;
            if (auto mark = markedLines.find(line); mark != markedLines.end())
                colour = mark->second;
            painter.setPen(colour);
            painter.drawText(0, top, gutter->width() - GUTTER_PADDING, height,
                             Qt::AlignRight | Qt::AlignVCenter, QString::number(line));
        }
        block = block.next();
        top += height;
    }
}

// Extra selections are Qt's way of painting over the text without changing it. We use them
// for the soft current-line band and for the diagnostic marks.
void CodeEditor::refreshLineDecorations()
{
    QList<QTextEdit::ExtraSelection> selections;
    // No band on an empty editor, so the placeholder text stays visible.
    if (!isReadOnly() && !document()->isEmpty()) {
        QTextEdit::ExtraSelection currentLine;
        currentLine.format.setBackground(CURRENT_LINE_COLOUR);
        currentLine.format.setProperty(QTextFormat::FullWidthSelection, true);
        currentLine.cursor = textCursor();
        currentLine.cursor.clearSelection();
        selections.append(currentLine);
    }
    selections.append(markSelections());
    setExtraSelections(selections);
    gutter->update();
}

// Each marked line gets two selections: a faint full-width band in the mark colour, and a
// wavy underline under the code itself (leading spaces left out, like an IDE does).
QList<QTextEdit::ExtraSelection> CodeEditor::markSelections() const
{
    QList<QTextEdit::ExtraSelection> selections;
    for (const auto& [line, colour] : markedLines) {
        const QTextBlock block = document()->findBlockByNumber(line - 1);
        if (!block.isValid())
            continue;
        QColor band = colour;
        band.setAlpha(22);
        QTextEdit::ExtraSelection background;
        background.format.setBackground(band);
        background.format.setProperty(QTextFormat::FullWidthSelection, true);
        background.cursor = QTextCursor(block);
        selections.append(background);

        const QString text = block.text();
        int indent = 0;
        while (indent < text.length() && text[indent].isSpace())
            ++indent;
        QTextEdit::ExtraSelection underline;
        underline.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        underline.format.setUnderlineColor(colour);
        underline.cursor = QTextCursor(block);
        underline.cursor.setPosition(block.position() + indent);
        underline.cursor.setPosition(block.position() + text.length(), QTextCursor::KeepAnchor);
        selections.append(underline);
    }
    return selections;
}

// Tab inserts spaces (the samples are indented with spaces), Enter keeps the indentation
// of the current line and "}" steps back out: all the "smartness" a small editor needs.
void CodeEditor::keyPressEvent(QKeyEvent* event)
{
    if (isReadOnly()) {
        QPlainTextEdit::keyPressEvent(event);
        return;
    }
    if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {
        insertPlainText(QString(INDENT_WIDTH, ' '));
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (event->modifiers() == Qt::NoModifier) {
            insertNewLineWithIndent();
            return;
        }
    }
    if (event->text() == "}" && codeLanguage != Language::Python && removeOneIndentLevel()) {
        insertPlainText("}");
        return;
    }
    QPlainTextEdit::keyPressEvent(event);
}

// A closing brace typed on a line that holds only spaces moves back one level, so that
// "}" lines up with the statement that opened the block.
bool CodeEditor::removeOneIndentLevel()
{
    QTextCursor cursor = textCursor();
    const QString beforeCursor = cursor.block().text().left(cursor.positionInBlock());
    if (beforeCursor.length() < INDENT_WIDTH || !beforeCursor.trimmed().isEmpty())
        return false;
    cursor.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, INDENT_WIDTH);
    cursor.removeSelectedText();
    setTextCursor(cursor);
    return true;
}

void CodeEditor::insertNewLineWithIndent()
{
    const QString line = textCursor().block().text();
    int indent = 0;
    while (indent < line.length() && line[indent] == ' ')
        ++indent;
    // In Python a block is opened by ':' at the end of the line and defined by indentation
    // alone, so the next line gets one more level. (A '#' comment after the ':' is not checked:
    // the indent is only a convenience, the indentation pass of the lexer decides.)
    const QString beforeCursor = line.left(textCursor().positionInBlock()).trimmed();
    if (codeLanguage == Language::Python && beforeCursor.endsWith(':'))
        indent += INDENT_WIDTH;
    insertPlainText("\n" + QString(indent, ' '));
}

// A diagnostic mark belongs to the text that was compiled; once the text is edited the line
// numbers may no longer match, so the marks are dropped. (Re-colouring by the highlighter
// also reports a "change", but with nothing added or removed, so it is ignored here.)
void CodeEditor::onContentsChange(int /*position*/, int charsRemoved, int charsAdded)
{
    if (charsRemoved > 0 || charsAdded > 0)
        clearMarks();
}
