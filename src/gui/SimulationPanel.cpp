// SimulationPanel.cpp
// Replays one path of a test word arrow by arrow: tape, the path so far, then Accepted / Rejected.
#include "SimulationPanel.h"

#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <map>
#include <queue>

namespace {

const int REPLAY_INTERVAL_MS = 1800;   // one arrow of the path

// One character of the word drawn as a cell of a tape. The plain space after each cell lets
// a long tape wrap onto the next line.
QString tapeCell(const QString& text, const QColor& colour, const QColor& background)
{
    return QStringLiteral("<span style=\"color:%1; background-color:%2;\">&nbsp;%3&nbsp;</span> ")
        .arg(colour.name(), background.name(), text.toHtmlEscaped());
}

}   // namespace

SimulationPanel::SimulationPanel(QWidget* parent)
    : QFrame(parent),
      wordEdit(new QLineEdit),
      runButton(new QPushButton(tr("Run"))),
      tapeLabel(new QLabel),
      pathLabel(new QLabel),
      pathScroll(new QScrollArea),
      verdictLabel(new QLabel),
      replayTimer(new QTimer(this))
{
    setProperty("role", "card");

    auto* caption = new QLabel(tr("TEST A WORD"));
    caption->setProperty("role", "status");
    wordEdit->setPlaceholderText(tr("e.g. aabb (empty = ε)"));
    wordEdit->setFont(Theme::codeFont(10));
    auto* inputRow = new QHBoxLayout;
    inputRow->addWidget(wordEdit, 1);
    inputRow->addWidget(runButton);

    tapeLabel->setFont(Theme::codeFont(13));
    tapeLabel->setTextFormat(Qt::RichText);
    tapeLabel->setWordWrap(true);
    pathLabel->setFont(Theme::codeFont(10));
    pathLabel->setWordWrap(true);
    pathLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    pathScroll->setWidget(pathLabel);
    pathScroll->setWidgetResizable(true);
    pathScroll->setFrameShape(QFrame::NoFrame);
    pathScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pathScroll->setFixedHeight(110);
    verdictLabel->setFont(Theme::uiFont(11, QFont::DemiBold));
    verdictLabel->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(8);
    layout->addWidget(caption);
    layout->addLayout(inputRow);
    layout->addWidget(tapeLabel);
    layout->addWidget(pathScroll);
    layout->addWidget(verdictLabel);

    replayTimer->setInterval(REPLAY_INTERVAL_MS);
    connect(replayTimer, &QTimer::timeout, this, &SimulationPanel::advance);
    connect(runButton, &QPushButton::clicked, this, &SimulationPanel::run);
    connect(wordEdit, &QLineEdit::returnPressed, this, &SimulationPanel::run);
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
    tapeLabel->clear();
    pathLabel->clear();
    verdictLabel->clear();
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
    verdictLabel->clear();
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
    pathLabel->setText(text);
    QTimer::singleShot(0, pathScroll, [this] {
        pathScroll->verticalScrollBar()->setValue(pathScroll->verticalScrollBar()->maximum());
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
        verdictLabel->setText((result.accepted ? tr("Accepted") : tr("Rejected")) + " — " + reason);
        verdictLabel->setStyleSheet(QStringLiteral("color: %1;")
                                        .arg((result.accepted ? Theme::success : Theme::error).name()));
    }
    tapeLabel->setText(tapeHtml());
}

// Read characters are tinted, the next one is solid blue; the character on which the path got
// stuck is red once the verdict is shown.
QString SimulationPanel::tapeHtml() const
{
    if (word.isEmpty())
        return tapeCell(QStringLiteral("ε"), Theme::textSecondary, Theme::windowBackground);
    const bool finished = shown >= int(path.size());
    QString html;
    for (int i = 0; i < word.size(); ++i) {
        if (i < consumed)
            html += tapeCell(word[i], Theme::accentDark, Theme::accentSoft);
        else if (i == consumed && finished && !result.accepted)
            html += tapeCell(word[i], Qt::white, Theme::error);
        else if (i == consumed)
            html += tapeCell(word[i], Qt::white, Theme::accent);
        else
            html += tapeCell(word[i], Theme::textSecondary, Theme::windowBackground);
    }
    return html;
}

QString SimulationPanel::name(int stateId) const
{
    return QString::fromStdString(automaton.states[stateId].label);
}
