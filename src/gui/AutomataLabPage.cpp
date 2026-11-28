// AutomataLabPage.cpp
// Lays out the Automata Lab and connects the regex input, stage tabs, steps, word test and save.
#include "AutomataLabPage.h"

#include "AutomatonView.h"
#include "SimulationPanel.h"
#include "StepPanel.h"
#include "Theme.h"
#include "TransitionTable.h"

#include "../core/automata/DfaMinimizer.h"
#include "../core/automata/NfaToDfa.h"
#include "../core/automata/RegexToNfa.h"

#ifdef HAS_3D_EXPLAINER
#include "../explainer/Explainer3DView.h"
#endif

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QVBoxLayout>

namespace {

const char* const STAGE_NAMES[] = {"NFA · Thompson", "DFA · Subset construction",
                                   "Minimal DFA · Moore"};
const char* const EXAMPLES[] = {"(a|b)*abb", "a*b+", "(ab|c)*", "a(b|c)*d"};

QFrame* makeCard()
{
    auto* card = new QFrame;
    card->setProperty("role", "card");
    return card;
}

void setRole(QWidget* widget, const char* role)
{
    widget->setProperty("role", role);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

}   // namespace

AutomataLabPage::AutomataLabPage(Compiler& compilerRef, QWidget* parent)
    : QWidget(parent),
      compiler(compilerRef),
      regexEdit(new QLineEdit),
      regexError(new QLabel),
      stageTabs(new QTabBar),
      summaryLabel(new QLabel),
      view(new AutomatonView),
      table(new TransitionTable),
      stepPanel(new StepPanel),
      simulationPanel(new SimulationPanel),
      saveButton(new QPushButton(tr("Save to store"))),
      saveStatus(new QLabel)
{
    auto* title = new QLabel(tr("Automata Lab"));
    title->setProperty("role", "title");
    auto* subtitle = new QLabel(tr("Regular expression → ε-NFA → DFA → minimal DFA, replayed step by step."));
    subtitle->setProperty("role", "subtitle");

    for (const char* name : STAGE_NAMES)
        stageTabs->addTab(tr(name));
    stageTabs->setDrawBase(false);
    summaryLabel->setProperty("role", "subtitle");
    QWidget* drawing = createDrawing();
    auto* stageRow = new QHBoxLayout;
    stageRow->addWidget(stageTabs);
    stageRow->addSpacing(16);
    stageRow->addWidget(summaryLabel);
    stageRow->addStretch();
    if (viewToggle)
        stageRow->addWidget(viewToggle);

    // Left: the drawing above its transition table. Right: steps, test word, save.
    auto* drawingAndTable = new QSplitter(Qt::Vertical);
    drawingAndTable->addWidget(drawing);
    drawingAndTable->addWidget(table);
    drawingAndTable->setChildrenCollapsible(false);
    drawingAndTable->setSizes({560, 280});

    auto* work = new QHBoxLayout;
    work->setSpacing(12);
    work->addWidget(drawingAndTable, 1);
    work->addWidget(createSideColumn());

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addWidget(createInputCard());
    layout->addLayout(stageRow);
    layout->addLayout(work, 1);

    connect(stageTabs, &QTabBar::currentChanged, this, &AutomataLabPage::selectStage);
    connect(stepPanel, &StepPanel::stepChanged, this, &AutomataLabPage::showStep);
    connect(simulationPanel, &SimulationPanel::runStarted, this, &AutomataLabPage::showFinishedAutomaton);
    // Live test run: one dot travels along the arrow just taken, and its state lights up.
    connect(simulationPanel, &SimulationPanel::stepReached, this,
            [this](const std::set<int>& states, const std::vector<std::pair<int, int>>& moves) {
                view->animateMoves(moves, 1200);
                highlight(states);
            });
    connect(saveButton, &QPushButton::clicked, this, &AutomataLabPage::saveToStore);

    clearResults(QString());
    buildRegex(EXAMPLES[0]);
}

QWidget* AutomataLabPage::createInputCard()
{
    regexEdit->setFont(Theme::codeFont(12));
    regexEdit->setPlaceholderText(tr("Regular expression, e.g. (a|b)*abb"));
    regexEdit->setToolTip(tr("| union, * star, + one or more, ? optional, ( ) grouping"));
    auto* buildButton = new QPushButton(tr("Build"));
    buildButton->setToolTip(tr("Run Thompson, the subset construction and Moore on the expression"));
    connect(buildButton, &QPushButton::clicked, this, &AutomataLabPage::build);
    connect(regexEdit, &QLineEdit::returnPressed, this, &AutomataLabPage::build);
    auto* inputRow = new QHBoxLayout;
    inputRow->addWidget(regexEdit, 1);
    inputRow->addWidget(buildButton);

    // One click on an example fills the input and builds it.
    auto* chips = new QHBoxLayout;
    chips->setSpacing(6);
    auto* caption = new QLabel(tr("Examples"));
    caption->setProperty("role", "status");
    chips->addWidget(caption);
    for (const char* example : EXAMPLES) {
        auto* chip = new QPushButton(QString::fromUtf8(example));
        chip->setProperty("flat", true);
        chip->setFont(Theme::codeFont(9.5));
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, chip] { buildRegex(chip->text()); });
        chips->addWidget(chip);
    }
    chips->addStretch();

    regexError->setProperty("role", "error");
    regexError->setWordWrap(true);

    QFrame* card = makeCard();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);
    layout->addLayout(inputRow);
    layout->addLayout(chips);
    layout->addWidget(regexError);
    return card;
}

QWidget* AutomataLabPage::createSideColumn()
{
    saveButton->setProperty("flat", true);
    saveButton->setToolTip(tr("Insert the DFA of this stage into the automaton store (next free ID)"));
    saveStatus->setWordWrap(true);
    saveStatus->hide();

    QFrame* saveCard = makeCard();
    auto* saveLayout = new QVBoxLayout(saveCard);
    saveLayout->setContentsMargins(16, 14, 16, 14);
    saveLayout->setSpacing(6);
    saveLayout->addWidget(saveButton);
    saveLayout->addWidget(saveStatus);

    auto* column = new QWidget;
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addWidget(stepPanel);
    layout->addWidget(simulationPanel);
    layout->addStretch();
    layout->addWidget(saveCard);

    // The column scrolls on its own, so it never pushes the drawing smaller.
    auto* scroll = new QScrollArea;
    scroll->setWidget(column);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(376);
    return scroll;
}

// With the 3D explainer: a stack of the 2D drawing and the 3D scene, and a "2D | 3D" toggle
// for the stage row. Without it (or when its QML scene cannot load): just the 2D drawing.
QWidget* AutomataLabPage::createDrawing()
{
#ifdef HAS_3D_EXPLAINER
    auto* explainer = new Explainer3DView;
    if (!explainer->isReady()) {
        delete explainer;   // the reason was printed by Explainer3DView
        return view;
    }
    view3d = explainer;
    drawingStack = new QStackedWidget;
    drawingStack->addWidget(view);
    drawingStack->addWidget(view3d);

    viewButtons = new QButtonGroup(this);
    viewButtons->setExclusive(true);
    viewToggle = new QWidget;
    auto* row = new QHBoxLayout(viewToggle);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);
    const char* const names[] = {"2D", "3D"};
    const char* const tips[] = {"Flat drawing of the automaton",
                                "3D scene: drag to orbit, wheel to zoom, double-click to reset"};
    for (int id = 0; id < 2; ++id) {
        auto* button = new QPushButton(tr(names[id]));
        button->setCheckable(true);
        button->setProperty("flat", true);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr(tips[id]));
        viewButtons->addButton(button, id);
        row->addWidget(button);
    }
    connect(viewButtons, &QButtonGroup::idClicked, this, [this](int id) { setThreeD(id == 1); });
    setThreeD(true);
    return drawingStack;
#else
    return view;
#endif
}

void AutomataLabPage::setThreeD(bool on)
{
    if (!drawingStack)
        return;
    drawingStack->setCurrentIndex(on ? 1 : 0);
    viewButtons->button(on ? 1 : 0)->setChecked(true);
}

bool AutomataLabPage::buildRegex(const QString& regex)
{
    regexEdit->setText(regex);
    return build();
}

// Runs the three algorithms one after the other; each starts from the previous result.
bool AutomataLabPage::build()
{
    const std::string regex = regexEdit->text().trimmed().toStdString();
    if (regex.empty()) {
        clearResults(tr("Type a regular expression first."));
        return false;
    }
    std::array<AlgorithmResult, STAGE_COUNT> next;
    next[NfaStage] = RegexToNfa::build(regex);
    if (next[NfaStage].ok())
        next[DfaStage] = NfaToDfa::convert(next[NfaStage].automaton);
    if (next[NfaStage].ok() && next[DfaStage].ok())
        next[MinimalStage] = DfaMinimizer::minimize(next[DfaStage].automaton);
    for (const AlgorithmResult& result : next) {
        if (!result.ok()) {
            clearResults(tr("Invalid regular expression: %1").arg(QString::fromStdString(result.error)));
            return false;
        }
    }

    results = next;
    built = true;
    builtRegex = regexEdit->text().trimmed();
    regexError->hide();
    saveStatus->hide();
    stageTabs->setEnabled(true);
    simulationPanel->setEnabled(true);
    saveButton->setEnabled(true);
    summaryLabel->setText(tr("States: %1 → %2 → %3")
                              .arg(results[NfaStage].automaton.states.size())
                              .arg(results[DfaStage].automaton.states.size())
                              .arg(results[MinimalStage].automaton.states.size()));
    selectStage(currentStage);
    return true;
}

// Empties every view; a non-empty `error` is shown in red under the input.
void AutomataLabPage::clearResults(const QString& error)
{
    built = false;
    results = {};
    regexError->setText(error);
    regexError->setVisible(!error.isEmpty());
    view->clear();
#ifdef HAS_3D_EXPLAINER
    if (view3d)
        view3d->clear();
#endif
    table->clearTable();
    stepPanel->clearSteps();
    simulationPanel->setAutomaton(Automaton());
    simulationPanel->setEnabled(false);
    stageTabs->setEnabled(false);
    saveButton->setEnabled(false);
    saveStatus->hide();
    summaryLabel->clear();
}

void AutomataLabPage::selectStage(int stage)
{
    currentStage = stage;
    if (!built)
        return;
    simulationPanel->setAutomaton(results[stage].automaton);
    // Opens on the last step (the finished automaton); Reset / Play replays the algorithm.
    stepPanel->setSteps(results[stage].steps);
    if (results[stage].steps.empty())
        showFinishedAutomaton();
}

// Draws one recorded step. The last step shows the finished automaton itself, so the states
// of a test-word run (computed on the finished automaton) match the drawing.
void AutomataLabPage::showStep(int index)
{
    const std::vector<AlgorithmStep>& steps = results[currentStage].steps;
    if (!built || index < 0 || index >= int(steps.size()))
        return;
    simulationPanel->stop();   // stepping through the algorithm ends a test-word replay
    const AlgorithmStep& step = steps[index];
    const bool isLast = index == int(steps.size()) - 1;
    const Automaton& shown = isLast ? results[currentStage].automaton : step.snapshot;

    showAutomatonInViews(shown);
    // Moore's rounds colour the DFA states by group.
    if (!isLast && step.groupOf.size() == shown.states.size())
        view->setGroups(step.groupOf);
    table->showAutomaton(shown, currentStage == DfaStage ? tr("NFA states") : QString());

    std::set<int> active;
    for (int id : step.highlighted) {
        if (id >= 0 && id < int(shown.states.size()))
            active.insert(id);
    }
    highlight(active);
}

// A test word always runs on the finished automaton, so jump to the last step first.
void AutomataLabPage::showFinishedAutomaton()
{
    stepPanel->stopPlaying();
    const int last = stepPanel->stepCount() - 1;
    if (last < 0) {
        showAutomatonInViews(results[currentStage].automaton);
        table->showAutomaton(results[currentStage].automaton);
    } else if (stepPanel->currentStep() != last) {
        stepPanel->showStep(last);
    }
}

void AutomataLabPage::highlight(const std::set<int>& stateIds)
{
    view->highlightStates(stateIds);
#ifdef HAS_3D_EXPLAINER
    if (view3d)
        view3d->highlightStates(stateIds);
#endif
    table->highlightStates(stateIds);
}

void AutomataLabPage::showAutomatonInViews(const Automaton& automaton)
{
    view->showAutomaton(automaton);
#ifdef HAS_3D_EXPLAINER
    if (view3d)
        view3d->showAutomaton(automaton);
#endif
}

// Inserts the DFA of the selected stage (the subset DFA when the NFA stage is selected) into
// the array of structures under the next free ID.
void AutomataLabPage::saveToStore()
{
    if (!built)
        return;
    const int stage = currentStage == MinimalStage ? MinimalStage : DfaStage;
    AutomatonStore& store = compiler.store();
    Automaton copy = results[stage].automaton;
    copy.id = store.nextFreeId();
    copy.language.clear();
    copy.name = (stage == MinimalStage ? "Minimal DFA of " : "DFA of ") + builtRegex.toStdString();

    std::string error;
    saveStatus->show();
    if (!store.insert(copy, &error)) {
        saveStatus->setText(QString::fromStdString(error));
        setRole(saveStatus, "error");
        return;
    }
    saveStatus->setText(tr("Saved as ID %1 — \"%2\" (%3 / %4 slots used).")
                            .arg(copy.id)
                            .arg(QString::fromStdString(copy.name))
                            .arg(store.size())
                            .arg(store.capacity()));
    setRole(saveStatus, "success");
    emit automatonSaved();
}
