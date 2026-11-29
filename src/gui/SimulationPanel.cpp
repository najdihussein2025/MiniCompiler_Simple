// SimulationPanel.cpp
// Replays one path of a test word arrow by arrow: tape, the path so far, then Accepted / Rejected.
#include "SimulationPanel.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <map>
#include <queue>

namespace {

const int REPLAY_INTERVAL_MS = 1800;   // one arrow of the path
const int TRACE_LINES = 4;             // the path box shows this many lines, then scrolls

const QColor TEXT_SECONDARY("#64748B");
const QColor TAPE_IDLE("#F8FAFC");
const QColor ACCENT("#2563EB");
const QColor ACCENT_DARK("#1E40AF");
const QColor ACCENT_SOFT("#DBEAFE");
const QColor REJECTED("#DC2626");

QFont uiFont(qreal points, QFont::Weight weight = QFont::Normal)
{
    QFont font(QStringLiteral("Segoe UI"));
    font.setPointSizeF(points);
    font.setWeight(weight);
    return font;
}

QFont monoFont(qreal points)
{
    QFont font(QStringLiteral("Consolas"));
    font.setStyleHint(QFont::Monospace);
    font.setPointSizeF(points);
    return font;
}

// One character of the word drawn as a cell of a tape. The plain space after each cell lets
// a long tape wrap onto the next line.
QString tapeCell(const QString& text, const QColor& colour, const QColor& background)
{
    return QStringLiteral("<span style=\"color:%1; background-color:%2;\">&nbsp;%3&nbsp;</span> ")
        .arg(colour.name(), background.name(), text.toHtmlEscaped());
}

// Widget-local style: the card itself, its title, the input row, the trace box and the pill.
const char* const CARD_STYLE =
    "#simulationCard { background: #FFFFFF; border: 1px solid #E5E7EB; border-radius: 10px; }"
    "#simulationTitle { color: #64748B; background: transparent; border: none; }"
    "#simulationInput { background: #FFFFFF; color: #0F172A; border: 1px solid #E5E7EB;"
    "  border-radius: 8px; padding: 0 10px; }"
    "#simulationInput:focus { border: 1px solid #2563EB; }"
    "#simulationRun { background: #2563EB; color: #FFFFFF; border: none; border-radius: 8px;"
    "  padding: 0 16px; }"
    "#simulationRun:hover { background: #1D4ED8; }"
    "#simulationRun:pressed { background: #1E40AF; }"
    "#simulationRun:disabled { background: #93C5FD; }"
    "#simulationTape { background: transparent; border: none; }"
    "#simulationTrace { background: #F8FAFC; color: #0F172A; border: 1px solid #E5E7EB;"
    "  border-radius: 8px; padding: 2px 4px; }"
    "#simulationReason { color: #64748B; background: transparent; border: none; }"
    "QLabel[verdict=\"ok\"] { background: #DCFCE7; color: #16A34A; border: none;"
    "  border-radius: 12px; padding: 3px 12px; }"
    "QLabel[verdict=\"bad\"] { background: #FEE2E2; color: #DC2626; border: none;"
    "  border-radius: 12px; padding: 3px 12px; }";

}   // namespace

SimulationPanel::SimulationPanel(QWidget* parent)
    : QFrame(parent),
      wordEdit(new QLineEdit),
      runButton(new QPushButton(tr("Run"))),
      tapeLabel(new QLabel),
      pathTrace(new QPlainTextEdit),
      verdictLabel(new QLabel),
      reasonLabel(new QLabel),
      replayTimer(new QTimer(this))
{
    // A card of its own: white, 1px border, radius 10, padding 16; compact, never stretched.
    setObjectName(QStringLiteral("simulationCard"));
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QString::fromLatin1(CARD_STYLE));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);

    auto* caption = new QLabel(tr("TEST A WORD"));
    caption->setObjectName(QStringLiteral("simulationTitle"));
    QFont captionFont = uiFont(9, QFont::DemiBold);
    captionFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.6);
    caption->setFont(captionFont);

    wordEdit->setObjectName(QStringLiteral("simulationInput"));
    wordEdit->setFont(uiFont(10));
    wordEdit->setPlaceholderText(tr("e.g. aabb (empty = ε)"));
    wordEdit->setFixedHeight(32);
    runButton->setObjectName(QStringLiteral("simulationRun"));
    runButton->setFont(uiFont(10, QFont::DemiBold));
    runButton->setFixedHeight(32);
    runButton->setCursor(Qt::PointingHandCursor);
    auto* inputRow = new QHBoxLayout;
    inputRow->setSpacing(8);
    inputRow->addWidget(wordEdit, 1);
    inputRow->addWidget(runButton);

    // The symbols of the word, drawn as chips of a tape.
    tapeLabel->setObjectName(QStringLiteral("simulationTape"));
    tapeLabel->setFont(uiFont(11, QFont::DemiBold));
    tapeLabel->setTextFormat(Qt::RichText);
    tapeLabel->setWordWrap(true);

    // The path so far, in monospace: wraps, at most four lines, then scrolls inside its box.
    pathTrace->setObjectName(QStringLiteral("simulationTrace"));
    pathTrace->setReadOnly(true);
    pathTrace->setFont(monoFont(9.5));
    pathTrace->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    pathTrace->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    pathTrace->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pathTrace->setFocusPolicy(Qt::NoFocus);
    pathTrace->setFixedHeight(TRACE_LINES * QFontMetrics(pathTrace->font()).lineSpacing() + 18);

    // The verdict: a pill, and one short reason line under it.
    verdictLabel->setFont(uiFont(10, QFont::DemiBold));
    verdictLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    reasonLabel->setObjectName(QStringLiteral("simulationReason"));
    reasonLabel->setFont(uiFont(9));
    reasonLabel->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(8);
    layout->addWidget(caption);
    layout->addLayout(inputRow);
    layout->addWidget(tapeLabel);
    layout->addWidget(pathTrace);
    layout->addWidget(verdictLabel, 0, Qt::AlignLeft);
    layout->addWidget(reasonLabel);
    hideResult();

    replayTimer->setInterval(REPLAY_INTERVAL_MS);
    connect(replayTimer, &QTimer::timeout, this, &SimulationPanel::advance);
    connect(runButton, &QPushButton::clicked, this, &SimulationPanel::run);
    connect(wordEdit, &QLineEdit::returnPressed, this, &SimulationPanel::run);
}

// Tape, path and verdict appear only after a run.
void SimulationPanel::hideResult()
{
    tapeLabel->clear();
    pathTrace->clear();
    verdictLabel->clear();
    reasonLabel->clear();
    tapeLabel->hide();
    pathTrace->hide();
    verdictLabel->hide();
    reasonLabel->hide();
}

void SimulationPanel::setAutomaton(const Automaton& newAutomaton)
{
    automaton = newAutomaton;
    clearResult();
}

void SimulationPanel::runWord(const QString& newWord)
{
    wordEdit->setText(newWord);
    run();
}

void SimulationPanel::stop()
{
    replayTimer->stop();
}

void SimulationPanel::setManualPacing(bool on)
{
    manualPacing = on;
    if (on)
        replayTimer->stop();
}

void SimulationPanel::advance()
{
    if (shown >= int(path.size()))
        return;
    if (path[shown].symbol != QString::fromStdString(EPSILON))
        ++consumed;
    ++shown;
    showPosition();
}

void SimulationPanel::clearResult()
{
    stop();
    result = SimulationResult();
    word.clear();
    path.clear();
    shown = 0;
    consumed = 0;
    hideResult();
}

void SimulationPanel::run()
{
    if (automaton.states.empty())
        return;
    emit runStarted();   // may stop an older replay; the new one starts below
    word = wordEdit->text().trimmed();
    result = simulate(automaton, word.toStdString());
    findPath();
    shown = 0;
    consumed = 0;
    verdictLabel->hide();
    reasonLabel->hide();
    tapeLabel->show();
    pathTrace->show();
    emit replayPrepared(word, path, result);
    showPosition();
    if (!path.empty() && !manualPacing)
        replayTimer->start();
}

// Breadth-first search over (state, characters read). The goal is an accepting state after the
// whole word; when no path reaches it, the path that reads the most characters is kept, so a
// rejected word still shows how far the automaton gets.
void SimulationPanel::findPath()
{
    using Config = std::pair<int, int>;   // (state, characters read)
    const int length = int(word.size());
    std::map<Config, std::pair<Config, Move>> cameFrom;
    std::queue<Config> queue;
    const Config start{automaton.startState, 0};
    cameFrom[start] = {start, Move()};
    queue.push(start);
    Config best = start;
    Config goal{-1, -1};

    while (!queue.empty() && goal.first < 0) {
        const Config here = queue.front();
        queue.pop();
        if (here.second > best.second)
            best = here;
        if (here.second == length && automaton.states[here.first].isAccepting) {
            goal = here;
            break;
        }
        for (const Transition& t : automaton.transitionsFrom(here.first)) {
            Config next;
            if (t.symbol == EPSILON)
                next = {t.to, here.second};
            else if (here.second < length && symbolMatches(t.symbol, word[here.second].toLatin1()))
                next = {t.to, here.second + 1};
            else
                continue;
            if (cameFrom.count(next))
                continue;
            cameFrom[next] = {here, Move{t.from, QString::fromStdString(t.symbol), t.to}};
            queue.push(next);
        }
    }

    path.clear();
    for (Config at = goal.first >= 0 ? goal : best; at != start; at = cameFrom[at].first)
        path.insert(path.begin(), cameFrom[at].second);
}

void SimulationPanel::showPosition()
{
    // The path so far: q6 -ε-> q7 -ε-> q8 -a-> q9 ...
    QString text = name(automaton.startState);
    for (int i = 0; i < shown; ++i)
        text += QStringLiteral(" -%1-> %2").arg(path[i].symbol, name(path[i].to));
    pathTrace->setPlainText(text);
    QTimer::singleShot(0, pathTrace, [this] {
        pathTrace->verticalScrollBar()->setValue(pathTrace->verticalScrollBar()->maximum());
    });

    if (shown == 0)
        emit stepReached({automaton.startState}, {});
    else
        emit stepReached({path[shown - 1].to}, {{path[shown - 1].from, path[shown - 1].to}});
    emit positionReached(shown);

    if (shown >= int(path.size())) {
        replayTimer->stop();
        QString reason = QString::fromStdString(result.message);
        reason = reason.mid(reason.indexOf(':') + 1).trimmed();
        if (!result.accepted && automaton.kind == AutomatonKind::NFA)
            reason += tr(" — no path of the NFA reaches an accepting state; this is the longest one");
        // A glyph as well as the colour, so the verdict does not rely on colour alone.
        verdictLabel->setText(result.accepted ? QStringLiteral("✓  ") + tr("Accepted")
                                              : QStringLiteral("✕  ") + tr("Rejected"));
        verdictLabel->setProperty("verdict", result.accepted ? "ok" : "bad");
        // Re-apply the style sheet so the pill picks up the colours of its new verdict.
        verdictLabel->setStyleSheet(QString());
        setStyleSheet(QString::fromLatin1(CARD_STYLE));
        reasonLabel->setText(reason);
        reasonLabel->setVisible(!reason.isEmpty());
        verdictLabel->show();
    }
    tapeLabel->setText(tapeHtml());
}

// Read characters are tinted, the next one is solid blue; the character on which the path got
// stuck is red once the verdict is shown.
QString SimulationPanel::tapeHtml() const
{
    if (word.isEmpty())
        return tapeCell(QStringLiteral("ε"), TEXT_SECONDARY, TAPE_IDLE);
    const bool finished = shown >= int(path.size());
    QString html;
    for (int i = 0; i < word.size(); ++i) {
        if (i < consumed)
            html += tapeCell(word[i], ACCENT_DARK, ACCENT_SOFT);
        else if (i == consumed && finished && !result.accepted)
            html += tapeCell(word[i], Qt::white, REJECTED);
        else if (i == consumed)
            html += tapeCell(word[i], Qt::white, ACCENT);
        else
            html += tapeCell(word[i], TEXT_SECONDARY, TAPE_IDLE);
    }
    return html;
}

QString SimulationPanel::name(int stateId) const
{
    return QString::fromStdString(automaton.states[stateId].label);
}
