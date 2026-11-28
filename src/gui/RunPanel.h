// RunPanel.h
// The two halves of the Run tab: what one program did when it was really compiled and run.
//   header      "C++ · exit 0 · 312 ms"
//   Compile error  the compiler's messages, only when the compile failed
//   stdout      what the program printed
//   stderr      its error stream, in red
// Clicking a line of a compiler message or a stack trace that names a source line asks the
// page to jump to that line in the matching editor.
#pragma once

#include "../core/Language.h"

#include <QPlainTextEdit>
#include <QWidget>

class QLabel;
struct RunResult;

// A read-only log; a click on a line that names a source position emits lineActivated.
class OutputLog : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit OutputLog(QWidget* parent = nullptr);

    // Highlights one 0-based line (the first difference of a compare), or none with -1.
    void highlightLine(int line, const QColor& colour);

signals:
    void lineActivated(int line, int column);

protected:
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
};

class RunSidePanel : public QWidget {
    Q_OBJECT
public:
    // `role` is "Source" or "Translated".
    RunSidePanel(const QString& role, QWidget* parent = nullptr);

    void showIdle(const QString& hint);
    void showRunning(Language language, const QString& message);
    void showResult(const RunResult& result);
    // The first differing line of the output, after a compare (-1 clears it).
    void markDifference(int line);

signals:
    void sourceLineActivated(int line, int column);

private:
    QLabel* title = nullptr;
    QLabel* header = nullptr;
    QLabel* compileLabel = nullptr;
    OutputLog* compileLog = nullptr;
    QLabel* stdoutLabel = nullptr;
    OutputLog* stdoutLog = nullptr;
    QLabel* stderrLabel = nullptr;
    OutputLog* stderrLog = nullptr;
};
