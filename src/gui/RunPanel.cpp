// RunPanel.cpp
#include "RunPanel.h"

#include "../runner/CodeRunner.h"
#include "../runner/OutputCompare.h"
#include "Theme.h"

#include <QLabel>
#include <QMouseEvent>
#include <QTextBlock>
#include <QVBoxLayout>

namespace {

QLabel* sectionLabel(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "subtitle");
    label->setFont(Theme::uiFont(9, QFont::DemiBold));
    return label;
}

bool lineHasLocation(const QString& text)
{
    ErrorLocation location;
    return parseErrorLocation(text, location);
}

}   // namespace

OutputLog::OutputLog(QWidget* parent) : QPlainTextEdit(parent)
{
    setReadOnly(true);
    setFont(Theme::codeFont(10));
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setMouseTracking(true);
    // Huge outputs are cut by the runner at 1 MB; the view also keeps its block count bounded.
    setMaximumBlockCount(20000);
}

void OutputLog::highlightLine(int line, const QColor& colour)
{
    QList<QTextEdit::ExtraSelection> selections;
    const QTextBlock block = document()->findBlockByNumber(line);
    if (line >= 0 && block.isValid()) {
        QTextEdit::ExtraSelection selection;
        selection.format.setBackground(colour);
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = QTextCursor(block);
        selections << selection;
        QTextCursor cursor(block);
        setTextCursor(cursor);
        centerCursor();
    }
    setExtraSelections(selections);
}

void OutputLog::mouseReleaseEvent(QMouseEvent* event)
{
    QPlainTextEdit::mouseReleaseEvent(event);
    if (event->button() != Qt::LeftButton || textCursor().hasSelection())
        return;
    const QString text = cursorForPosition(event->position().toPoint()).block().text();
    ErrorLocation location;
    if (parseErrorLocation(text, location))
        emit lineActivated(location.line, location.column);
}

// A pointing hand over the lines that can be clicked.
void OutputLog::mouseMoveEvent(QMouseEvent* event)
{
    QPlainTextEdit::mouseMoveEvent(event);
    const QString text = cursorForPosition(event->position().toPoint()).block().text();
    viewport()->setCursor(lineHasLocation(text) ? Qt::PointingHandCursor : Qt::IBeamCursor);
}

RunSidePanel::RunSidePanel(const QString& role, QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    title = new QLabel(role, this);
    title->setFont(Theme::uiFont(11, QFont::DemiBold));
    header = new QLabel(this);
    header->setProperty("role", "subtitle");
    header->setTextFormat(Qt::RichText);
    header->setWordWrap(true);

    compileLabel = sectionLabel(tr("Compile error"), this);
    compileLabel->setProperty("role", "error");
    compileLog = new OutputLog(this);
    compileLog->setStyleSheet(QString("QPlainTextEdit { color: %1; }").arg(Theme::error.name()));
    compileLog->setToolTip(tr("Click a line that names a source line to jump to it"));

    stdoutLabel = sectionLabel(tr("stdout"), this);
    stdoutLog = new OutputLog(this);

    stderrLabel = sectionLabel(tr("stderr"), this);
    stderrLog = new OutputLog(this);
    stderrLog->setStyleSheet(QString("QPlainTextEdit { color: %1; }").arg(Theme::error.name()));
    stderrLog->setToolTip(tr("Click a line of a stack trace to jump to it"));
    stderrLog->setMaximumHeight(140);

    layout->addWidget(title);
    layout->addWidget(header);
    layout->addWidget(compileLabel);
    layout->addWidget(compileLog, 2);
    layout->addWidget(stdoutLabel);
    layout->addWidget(stdoutLog, 3);
    layout->addWidget(stderrLabel);
    layout->addWidget(stderrLog, 1);

    for (OutputLog* log : {compileLog, stderrLog, stdoutLog})
        connect(log, &OutputLog::lineActivated, this, &RunSidePanel::sourceLineActivated);

    showIdle(QString());
}

void RunSidePanel::showIdle(const QString& hint)
{
    header->setText(hint.toHtmlEscaped());
    compileLabel->hide();
    compileLog->hide();
    compileLog->clear();
    stdoutLog->clear();
    stderrLog->clear();
    stdoutLog->setPlaceholderText(tr("Nothing run yet."));
    stderrLabel->hide();
    stderrLog->hide();
    markDifference(-1);
}

void RunSidePanel::showRunning(Language language, const QString& message)
{
    header->setText(QString("<b>%1</b> · %2")
                        .arg(QString::fromStdString(targetName(language)).toHtmlEscaped(),
                             message.toHtmlEscaped()));
    compileLabel->hide();
    compileLog->hide();
    stdoutLog->clear();
    stdoutLog->setPlaceholderText(message);
    stderrLog->clear();
    stderrLabel->hide();
    stderrLog->hide();
    markDifference(-1);
}

void RunSidePanel::showResult(const RunResult& result)
{
    const QString language = QString::fromStdString(targetName(result.language)).toHtmlEscaped();
    QString state;
    const QColor colour = result.status == RunStatus::Ok ? Theme::success : Theme::error;
    if (result.ran())
        state = tr("exit %1").arg(result.exitCode);
    else
        state = runStatusText(result.status);
    QString text = QString("<b>%1</b> · <span style='color:%2'>%3</span>")
                       .arg(language, colour.name(), state.toHtmlEscaped());
    if (result.ran() || result.status == RunStatus::TimedOut || result.status == RunStatus::OutputLimit ||
        result.status == RunStatus::Stopped)
        text += tr(" · %1 ms").arg(result.runMs);
    if (result.compileMs > 0)
        text += QString(" <span style='color:%1'>(%2)</span>")
                    .arg(Theme::textMuted.name(), tr("compile %1 ms").arg(result.compileMs));
    if (result.status != RunStatus::Ok)
        text += "<br>" + result.message.toHtmlEscaped();
    if (result.truncated)
        text += "<br>" + tr("Output cut at %1 KB.").arg(RunRequest().outputLimit / 1024);
    header->setText(text);

    const bool compileFailed = result.status == RunStatus::CompileError ||
                               (result.failedStage == RunStage::Compile && !result.compileOutput.isEmpty());
    compileLabel->setVisible(compileFailed);
    compileLog->setVisible(compileFailed);
    compileLog->setPlainText(compileFailed ? result.compileOutput : QString());

    stdoutLog->setPlainText(result.stdoutText);
    stdoutLog->setPlaceholderText(result.ran() ? tr("(the program printed nothing)")
                                               : tr("(the program did not run)"));
    const bool hasStderr = !result.stderrText.isEmpty();
    stderrLabel->setVisible(hasStderr);
    stderrLog->setVisible(hasStderr);
    stderrLog->setPlainText(result.stderrText);
    markDifference(-1);
}

void RunSidePanel::markDifference(int line)
{
    stdoutLog->highlightLine(line, QColor("#FEE2E2"));
}
