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

#include "../core/automata/ExplanationBuilder.h"

#ifdef HAS_3D_EXPLAINER
#include "../explainer/Explainer3DView.h"
#include "../explainer/ExplainerController.h"
#include "../explainer/ExplainerPanel.h"

#include <QShortcut>
#include <QTimer>
#endif

#include <QButtonGroup>
#include <QEvent>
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
    connectExplainer();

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
#ifdef HAS_3D_EXPLAINER
    if (view3d) {
        explainerPanel = new ExplainerPanel(view3d->controller());
        layout->addWidget(explainerPanel);
    }
#endif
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
    if (!on) {
        // The 2D view has no narrated playback: stop it (it is paced by the 3D beats).
        stepPanel->stopPlaying();
        endTrace();
    }
    drawingStack->setCurrentIndex(on ? 1 : 0);
    viewButtons->button(on ? 1 : 0)->setChecked(true);
    if (!on)
        table->show();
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
        view3d->controller()->clear();
#endif
    narrations.clear();
    endTrace();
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
    endTrace();

    // The narration of every step: deterministic sentences built from the step records.
    narrations.clear();
    for (const AlgorithmStep& step : results[stage].steps)
        narrations << QString::fromStdString(ExplanationBuilder::forStep(step, stageInput(stage)));
#ifdef HAS_3D_EXPLAINER
    if (view3d) {
        const StepAnimator::Stage kind = stage == NfaStage   ? StepAnimator::Stage::Nfa
                                         : stage == DfaStage ? StepAnimator::Stage::Dfa
                                                             : StepAnimator::Stage::Minimal;
        view3d->controller()->setStage(kind, results[stage], stageInput(stage));
    }
#endif
    // Opens on the last step (the finished automaton); Reset / Play replays the algorithm.
    quietStepChange = true;
    stepPanel->setSteps(results[stage].steps);
    stepPanel->setNarrations(narrations);
    quietStepChange = false;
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

#ifdef HAS_3D_EXPLAINER
    if (view3d) {
        // Only the current step animates (Play, Next, Prev); scrubbing and the page's own
        // jumps show the step at once.
        if (!quietStepChange && traceRunning) {
            simulationPanel->stop();
            endTrace();
        }
        const bool animate = threeDShown() && !quietStepChange && !stepPanel->isScrubbing();
        const QString sentence = index < narrations.size() ? narrations[index] : QString();
        view3d->controller()->showStep(index, animate, sentence);
        if (explainerPanel)
            explainerPanel->setContext(stepFacts(index), sentence);
    }
#endif
}

// A test word always runs on the finished automaton, so jump to the last step first.
void AutomataLabPage::showFinishedAutomaton()
{
    stepPanel->stopPlaying();
    const int last = stepPanel->stepCount() - 1;
    quietStepChange = true;
    if (last < 0) {
        showAutomatonInViews(results[currentStage].automaton);
        table->showAutomaton(results[currentStage].automaton);
    } else if (stepPanel->currentStep() != last) {
        stepPanel->showStep(last);
    } else {
        showStep(last);   // redraw it (a stopped animation may have left it half-way)
    }
    quietStepChange = false;
}

void AutomataLabPage::highlight(const std::set<int>& stateIds)
{
    view->highlightStates(stateIds);
    table->highlightStates(stateIds);
}

void AutomataLabPage::showAutomatonInViews(const Automaton& automaton)
{
    view->showAutomaton(automaton);
#ifdef HAS_3D_EXPLAINER
    if (view3d && stepPanel->stepCount() == 0)
        view3d->controller()->showAutomaton(automaton);
#endif
}

bool AutomataLabPage::threeDShown() const
{
    return view3d && drawingStack && drawingStack->currentIndex() == 1;
}

// The input of the stage's algorithm: the NFA for the subset construction, the DFA for Moore.
const Automaton& AutomataLabPage::stageInput(int stage) const
{
    static const Automaton none;
    if (stage == DfaStage)
        return results[NfaStage].automaton;
    if (stage == MinimalStage)
        return results[DfaStage].automaton;
    return none;
}

// The facts "Ask why" may use: what the algorithm recorded for this step, nothing else.
QString AutomataLabPage::stepFacts(int index) const
{
    const std::vector<AlgorithmStep>& steps = results[currentStage].steps;
    if (index < 0 || index >= int(steps.size()))
        return QString();
    static const char* const algorithms[] = {"Thompson's construction (regular expression to ε-NFA)",
                                             "subset construction (ε-NFA to DFA)",
                                             "Moore's minimisation (DFA to minimal DFA)"};
    return tr("Regular expression: %1\nAlgorithm: %2\nStep %3 of %4: %5\nRecorded explanation: %6")
        .arg(builtRegex, QString::fromLatin1(algorithms[currentStage]))
        .arg(index + 1)
        .arg(steps.size())
        .arg(QString::fromStdString(steps[index].title), QString::fromStdString(steps[index].explanation));
}

// Play / test word in 3D: the explainer paces the steps and moves (animation + voice), the
// 3D view takes the table's room and the camera follows the action.
void AutomataLabPage::connectExplainer()
{
#ifdef HAS_3D_EXPLAINER
    if (!view3d)
        return;
    ExplainerController* controller = view3d->controller();
    connect(stepPanel, &StepPanel::playingChanged, this, &AutomataLabPage::playbackChanged);
    connect(controller, &ExplainerController::beatFinished, this, &AutomataLabPage::beatFinished);

    connect(simulationPanel, &SimulationPanel::replayPrepared, this,
            [this, controller](const QString& word, const std::vector<SimulationPanel::Move>& path,
                               const SimulationResult& result) {
                const bool inThreeD = threeDShown();
                ++advanceSerial;
                simulationPanel->setManualPacing(inThreeD);
                traceRunning = inThreeD;
                if (!inThreeD)
                    return;
                std::vector<TraceMove> moves;
                for (const SimulationPanel::Move& move : path)
                    moves.push_back({move.from, move.symbol.toStdString(), move.to});
                setCinematic(true, false);   // the run fills the window
                setFocusMode(true);
                controller->startTrace(results[currentStage].automaton, word, moves, result);
            });
    connect(simulationPanel, &SimulationPanel::positionReached, this, [this, controller](int shown) {
        if (traceRunning)
            controller->traceReached(shown);
    });
    connect(controller, &ExplainerController::traceFinished, this, [this, controller] {
        endTrace();
        if (explainerPanel)
            explainerPanel->setContext(tr("Test word run. %1").arg(controller->subtitle()), controller->subtitle());
    });
    if (explainerPanel) {
        stepPanel->setSpeed(explainerPanel->speed());
        connect(explainerPanel, &ExplainerPanel::speedChanged, stepPanel, &StepPanel::setSpeed);
        connect(explainerPanel, &ExplainerPanel::cinematicRequested, this, [this] { setCinematic(true); });
    }
    connect(view3d, &Explainer3DView::escapePressed, this, [this] { setCinematic(false); });
    // The on-screen controls of the full-window view.
    connect(controller, &ExplainerController::commandRequested, this, [this](const QString& name) {
        if (name == "toggle") {
            stepPanel->togglePlaying();
        } else if (name == "prev" || name == "next") {
            stepPanel->stopPlaying();
            stepPanel->showStep(stepPanel->currentStep() + (name == "next" ? 1 : -1));
        } else if (name == "fullscreen") {
            setCinematic(true, !cinematicFullScreen);
        } else if (name == "exit") {
            stepPanel->stopPlaying();
            setCinematic(false);
        }
    });

    // Cinematic mode keys, active only while it is on (Space would otherwise type in fields).
    const auto key = [this](QKeySequence sequence, std::function<void()> action) {
        auto* shortcut = new QShortcut(sequence, this);
        shortcut->setContext(Qt::WindowShortcut);
        shortcut->setEnabled(false);
        connect(shortcut, &QShortcut::activated, this, action);
        cinematicKeys << shortcut;
    };
    key(Qt::Key_Escape, [this] { setCinematic(false); });
    key(Qt::Key_Space, [this] { stepPanel->togglePlaying(); });
    key(Qt::Key_Right, [this] {
        stepPanel->stopPlaying();
        stepPanel->showStep(stepPanel->currentStep() + 1);
    });
    key(Qt::Key_Left, [this] {
        stepPanel->stopPlaying();
        stepPanel->showStep(stepPanel->currentStep() - 1);
    });
#endif
}

void AutomataLabPage::playbackChanged(bool playing)
{
#ifdef HAS_3D_EXPLAINER
    if (!view3d)
        return;
    ++advanceSerial;
    if (playing) {
        // Pressing Play shows the 3D explainer, filling the window, instead of the flat drawing.
        traceRunning = false;
        simulationPanel->stop();
        setThreeD(true);
        setCinematic(true, false);
    }
    stepPanel->setExternalPacing(playing);
    view3d->controller()->setPlaying(playing);
    setFocusMode(playing);
    if (!playing)
        view3d->controller()->stopNarration();
#else
    Q_UNUSED(playing);
#endif
}

// The current step / move is over (animation and narration): move on.
void AutomataLabPage::beatFinished()
{
#ifdef HAS_3D_EXPLAINER
    const double speed = explainerPanel ? explainerPanel->speed() : 1.0;
    const int serial = advanceSerial;   // a pause, a new run or a new stage cancels this advance
    if (traceRunning) {
        QTimer::singleShot(int(150 / speed), simulationPanel, [this, serial] {
            if (traceRunning && serial == advanceSerial)
                simulationPanel->advance();
        });
    } else if (stepPanel->isPlaying()) {
        QTimer::singleShot(int(450 / speed), stepPanel, [this, serial] {
            if (serial == advanceSerial)
                stepPanel->continuePlaying();
        });
    }
#endif
}

void AutomataLabPage::endTrace()
{
    ++advanceSerial;
    if (!traceRunning)
        return;
    traceRunning = false;
    simulationPanel->setManualPacing(false);
    setFocusMode(stepPanel->isPlaying());
}

void AutomataLabPage::setFocusMode(bool on)
{
    // The table makes room for the 3D view while it plays; it comes back afterwards.
    table->setVisible(!cinematic && (!on || !threeDShown()));
}

// Cinematic mode (for presenting): the window goes full screen and everything but the 3D view
// is hidden — header, input, stage row, table, side panels and the main window's tabs. The
// 3D view itself never moves to another window (Qt 6.8's QQuickWidget does not survive that).
void AutomataLabPage::setCinematic(bool on, bool fullScreen)
{
#ifdef HAS_3D_EXPLAINER
    if (!view3d)
        return;
    QWidget* window = this->window();
    if (on && cinematic) {
        // Already only the 3D view: switch between full window and full screen.
        if (fullScreen != cinematicFullScreen) {
            if (fullScreen)
                window->showFullScreen();
            else
                window->setWindowState(windowStateBeforeCinematic);
            cinematicFullScreen = fullScreen;
            view3d->controller()->setImmersive(true, fullScreen);
        }
        return;
    }
    if (on == cinematic)
        return;
    cinematic = on;
    if (on) {
        setThreeD(true);
        hiddenForCinematic.clear();
        // Every visible widget of this page that does not contain the 3D view, and the
        // table / other widgets inside the drawing area.
        for (QWidget* child : findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (child->isVisible() && !child->isAncestorOf(view3d))
                hiddenForCinematic << child;
        }
        if (table->isVisible())
            hiddenForCinematic << table;
        // The tab bar of the main window (Compiler | Automata Lab), and anything else around us.
        for (QWidget* w = parentWidget(); w && w != window; w = w->parentWidget()) {
            for (QWidget* sibling : w->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
                if (sibling->isVisible() && sibling != this && !sibling->isAncestorOf(this))
                    hiddenForCinematic << sibling;
            }
        }
        for (const QPointer<QWidget>& w : hiddenForCinematic)
            w->hide();
        layout()->setContentsMargins(0, 0, 0, 0);
        windowStateBeforeCinematic = window->windowState();
        cinematicFullScreen = fullScreen;
        if (fullScreen)
            window->showFullScreen();
        else if (!window->isMaximized() && !window->isFullScreen())
            window->showMaximized();   // the full window is as big as the screen allows
        view3d->setFocus();
    } else {
        for (const QPointer<QWidget>& w : hiddenForCinematic) {
            if (w)
                w->show();
        }
        hiddenForCinematic.clear();
        layout()->setContentsMargins(20, 16, 20, 16);
        window->setWindowState(windowStateBeforeCinematic);
        cinematicFullScreen = false;
        setFocusMode(stepPanel->isPlaying());
    }
    view3d->controller()->setImmersive(on, cinematicFullScreen);
    for (QShortcut* shortcut : cinematicKeys)
        shortcut->setEnabled(on);
#else
    Q_UNUSED(on);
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
