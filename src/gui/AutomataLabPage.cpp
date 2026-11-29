// AutomataLabPage.cpp
// Lays out the Automata Lab and connects the regex input, stage switch, steps, word test and save.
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
#endif

#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMargins>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

namespace {

const char* const STAGE_LABELS[] = {"NFA", "DFA", "Min DFA"};
const char* const STAGE_TIPS[] = {"ε-NFA built by Thompson's construction",
                                  "DFA built by the subset construction",
                                  "Minimal DFA built by Moore's algorithm"};
const char* const STAGE_HINT_NAMES[] = {"NFA", "DFA", "minimal DFA"};
const char* const SEGMENT_POSITIONS[] = {"first", "middle", "last"};
const char* const EXAMPLES[] = {"(a|b)*abb", "a*b+", "(ab|c)*", "a(b|c)*d"};

const QMargins PAGE_MARGINS(16, 16, 16, 16);
const int SIDE_WIDTH = 340;
const int SIDE_WIDTH_COMPACT = 300;   // window narrower than 1366 px
const int COMPACT_WIDTH = 1366;
const int NARROW_WIDTH = 1200;        // below: the sidebar hides (toggle on the stage bar)

void setRole(QWidget* widget, const char* role)
{
    widget->setProperty("role", role);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

QToolButton* makeIconButton(const QString& glyph, const QString& tip)
{
    auto* button = new QToolButton;
    button->setText(glyph);
    button->setToolTip(tip);
    button->setProperty("iconButton", true);
    button->setFixedSize(32, 32);
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

// Keyboard shortcuts of the page stay out of the way while the user types in a field.
bool typingInField()
{
    QWidget* focus = QApplication::focusWidget();
    return qobject_cast<QLineEdit*>(focus) || qobject_cast<QAbstractSpinBox*>(focus) ||
           qobject_cast<QTextEdit*>(focus) || qobject_cast<QPlainTextEdit*>(focus);
}

}   // namespace

AutomataLabPage::AutomataLabPage(Compiler& compilerRef, QWidget* parent)
    : QWidget(parent),
      compiler(compilerRef),
      regexEdit(new QLineEdit),
      regexError(new QLabel),
      saveButton(new QPushButton(tr("Save"))),
      saveStatus(new QLabel),
      view(new AutomatonView),
      table(new TransitionTable),
      stepPanel(new StepPanel),
      simulationPanel(new SimulationPanel)
{
    setObjectName("automataLab");   // Theme scopes the Lab's own styles with this name
    setAttribute(Qt::WA_StyledBackground, true);
    view->setFitAlways(true);       // the drawing is fitted and centred, also on every resize

    header = createHeader();
    QWidget* canvasSection = createCanvasSection();   // also creates the 2D | 3D toggle
    stageBar = createStageBar();

    // Left: the canvas over the transition table (65 / 35, draggable).
    leftSplitter = new QSplitter(Qt::Vertical);
    leftSplitter->addWidget(canvasSection);
    leftSplitter->addWidget(createTableSection());
    leftSplitter->setChildrenCollapsible(false);
    leftSplitter->setStretchFactor(0, 65);
    leftSplitter->setStretchFactor(1, 35);
    leftSplitter->setSizes({650, 350});

    auto* work = new QHBoxLayout;
    work->setContentsMargins(0, 0, 0, 0);
    work->setSpacing(12);
    work->addWidget(leftSplitter, 1);
    work->addWidget(createSidebar());

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(PAGE_MARGINS);
    layout->setSpacing(12);
    layout->addWidget(header);
    layout->addWidget(stageBar);
    layout->addLayout(work, 1);

    connect(stepPanel, &StepPanel::stepChanged, this, &AutomataLabPage::showStep);
    connect(stepPanel, &StepPanel::narrationChanged, this, [this] { updateOverlays(); });
    connect(simulationPanel, &SimulationPanel::runStarted, this, &AutomataLabPage::showFinishedAutomaton);
    // Live test run: one dot travels along the arrow just taken, and its state lights up.
    connect(simulationPanel, &SimulationPanel::stepReached, this,
            [this](const std::set<int>& states, const std::vector<std::pair<int, int>>& moves) {
                view->animateMoves(moves, 1200);
                highlight(states);
            });
    connect(saveButton, &QPushButton::clicked, this, &AutomataLabPage::saveToStore);
    createShortcuts();
    connectExplainer();

    if (view3d)
        setThreeD(true);
    clearResults(QString());
    buildRegex(EXAMPLES[0]);
}

// Title · regex field (with its error line) · Examples ▾ · Build · Save.
QWidget* AutomataLabPage::createHeader()
{
    auto* bar = new QWidget;
    bar->setObjectName("labHeader");

    auto* title = new QLabel(tr("Automata Lab"));
    title->setProperty("role", "labTitle");

    regexEdit->setFont(Theme::codeFont(12));
    regexEdit->setMinimumHeight(34);
    regexEdit->setPlaceholderText(tr("Type a regex, e.g. (a|b)*abb"));
    regexEdit->setToolTip(tr("Regular expression → ε-NFA → DFA → minimal DFA, replayed step by step.\n"
                             "| union, * star, + one or more, ? optional, ( ) grouping. Enter builds."));
    regexEdit->setClearButtonEnabled(true);
    connect(regexEdit, &QLineEdit::returnPressed, this, &AutomataLabPage::build);
    connect(regexEdit, &QLineEdit::textEdited, this, [this] {
        setRegexInvalid(false);
        regexError->hide();
    });
    regexError->setProperty("role", "error");
    regexError->setWordWrap(true);
    regexError->hide();
    auto* field = new QVBoxLayout;
    field->setContentsMargins(0, 0, 0, 0);
    field->setSpacing(4);
    field->addWidget(regexEdit);
    field->addWidget(regexError);

    // Examples ▾: one click fills the input and builds it.
    auto* examples = new QToolButton;
    examples->setText(tr("Examples ▾"));
    examples->setProperty("menuButton", true);
    examples->setToolTip(tr("Pick an example expression"));
    examples->setCursor(Qt::PointingHandCursor);
    examples->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(examples);
    for (const char* example : EXAMPLES) {
        const QString text = QString::fromUtf8(example);
        QAction* action = menu->addAction(text);
        action->setFont(Theme::codeFont(10));
        connect(action, &QAction::triggered, this, [this, text] { buildRegex(text); });
    }
    examples->setMenu(menu);

    auto* buildButton = new QPushButton(tr("Build"));
    buildButton->setProperty("primary", true);
    buildButton->setCursor(Qt::PointingHandCursor);
    buildButton->setToolTip(tr("Run Thompson, the subset construction and Moore on the expression (Enter)"));
    connect(buildButton, &QPushButton::clicked, this, &AutomataLabPage::build);

    saveButton->setCursor(Qt::PointingHandCursor);
    saveButton->setToolTip(tr("Insert the DFA of this stage into the automaton store (next free ID)"));
    saveStatus->setProperty("role", "status");
    saveStatus->setMaximumWidth(320);
    saveStatus->hide();

    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    row->addWidget(title, 0, Qt::AlignTop);
    row->addSpacing(16);
    row->addLayout(field, 1);
    row->addWidget(examples, 0, Qt::AlignTop);
    row->addWidget(buildButton, 0, Qt::AlignTop);
    row->addWidget(saveButton, 0, Qt::AlignTop);
    row->addWidget(saveStatus, 0, Qt::AlignTop);
    // The title and the buttons line up with the 34 px field.
    title->setMinimumHeight(34);
    saveStatus->setMinimumHeight(34);
    for (QWidget* w : {static_cast<QWidget*>(examples), static_cast<QWidget*>(buildButton),
                       static_cast<QWidget*>(saveButton)})
        w->setFixedHeight(34);
    return bar;
}

// [☰] · NFA | DFA | Min DFA · ... · 2D | 3D
QWidget* AutomataLabPage::createStageBar()
{
    auto* bar = new QWidget;
    bar->setObjectName("stageBar");

    sidebarToggle = makeIconButton(QStringLiteral("☰"), tr("Show / hide the side panel"));
    sidebarToggle->hide();
    connect(sidebarToggle, &QToolButton::clicked, this, [this] {
        if (sidebar)
            sidebar->setHidden(!sidebar->isHidden());
    });

    auto* stages = new QWidget;
    auto* stagesRow = new QHBoxLayout(stages);
    stagesRow->setContentsMargins(0, 0, 0, 0);
    stagesRow->setSpacing(0);
    stageButtons = new QButtonGroup(this);
    stageButtons->setExclusive(true);
    for (int id = 0; id < STAGE_COUNT; ++id) {
        auto* button = new QPushButton(tr(STAGE_LABELS[id]));
        button->setCheckable(true);
        button->setProperty("segment", SEGMENT_POSITIONS[id]);
        button->setMinimumWidth(96);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr(STAGE_TIPS[id]));
        stageButtons->addButton(button, id);
        stagesRow->addWidget(button);
    }
    stageButtons->button(currentStage)->setChecked(true);
    connect(stageButtons, &QButtonGroup::idClicked, this, &AutomataLabPage::selectStage);

    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    row->addWidget(sidebarToggle);
    row->addWidget(stages);
    row->addStretch();
    if (viewToggle)
        row->addWidget(viewToggle);
    return bar;
}

// The canvas card: the drawing with its overlays, and the playback bar docked under it.
QWidget* AutomataLabPage::createCanvasSection()
{
    QWidget* drawing = createDrawing();

    canvasHost = new QWidget;
    canvasHost->setObjectName("canvasHost");
    auto* hostLayout = new QVBoxLayout(canvasHost);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    hostLayout->addWidget(drawing);
    canvasHost->installEventFilter(this);

    // Top-right overlay: zoom in / out / fit (2D) and cinematic mode (3D).
    overlayTools = new QWidget(canvasHost);
    auto* tools = new QHBoxLayout(overlayTools);
    tools->setContentsMargins(0, 0, 0, 0);
    tools->setSpacing(4);
    QToolButton* zoomIn = makeIconButton(QStringLiteral("+"), tr("Zoom in (Ctrl + wheel)"));
    QToolButton* zoomOut = makeIconButton(QStringLiteral("−"), tr("Zoom out (Ctrl + wheel)"));
    QToolButton* fit = makeIconButton(QStringLiteral("⤢"), tr("Fit the automaton to the view"));
    connect(zoomIn, &QToolButton::clicked, view, &AutomatonView::zoomIn);
    connect(zoomOut, &QToolButton::clicked, view, &AutomatonView::zoomOut);
    connect(fit, &QToolButton::clicked, view, &AutomatonView::fitToView);
    for (QToolButton* button : {zoomIn, zoomOut, fit}) {
        button->setProperty("overlay", true);
        tools->addWidget(button);
        twoDOnlyTools << button;
    }
    if (view3d) {
        cinematicButton = makeIconButton(QStringLiteral("⛶"),
                                         tr("Cinematic mode: full screen 3D with subtitles.\n"
                                            "Space: play / pause, ← →: steps, Esc: exit"));
        cinematicButton->setProperty("overlay", true);
        connect(cinematicButton, &QToolButton::clicked, this, [this] { setCinematic(true); });
        tools->addWidget(cinematicButton);
    }

    // Bottom: the current step's sentence, like a subtitle (2D; the 3D scene has its own).
    captionLabel = new QLabel(canvasHost);
    captionLabel->setProperty("role", "caption");
    captionLabel->setWordWrap(true);
    captionLabel->setAlignment(Qt::AlignCenter);
    captionLabel->setContentsMargins(14, 8, 14, 8);
    captionLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    captionLabel->hide();

    hintLabel = new QLabel(canvasHost);
    hintLabel->setProperty("role", "canvasHint");
    hintLabel->setAlignment(Qt::AlignCenter);
    hintLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    hintLabel->hide();

    auto* section = new QFrame;
    section->setObjectName("canvasCard");
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(canvasHost, 1);
    layout->addWidget(stepPanel->playbackBar());
#ifdef HAS_3D_EXPLAINER
    if (view3d) {
        explainerPanel = new ExplainerPanel(view3d->controller());
        stepPanel->addToPlaybackBar(explainerPanel);
    }
#endif
    return section;
}

// "▾ Transition table · N states" over the table; the header collapses it to one line.
QWidget* AutomataLabPage::createTableSection()
{
    tableHeader = new QToolButton;
    tableHeader->setProperty("role", "sectionHeader");
    tableHeader->setToolButtonStyle(Qt::ToolButtonTextOnly);
    tableHeader->setCursor(Qt::PointingHandCursor);
    tableHeader->setToolTip(tr("Show / hide the transition table"));
    connect(tableHeader, &QToolButton::clicked, this, [this] {
        tableExpanded = !table->isVisible();
        tableSuppressed = false;
        applyTableVisibility();
    });

    // At least four rows stay visible.
    table->setMinimumHeight(36 + 4 * table->verticalHeader()->defaultSectionSize());

    tableSection = new QWidget;
    auto* layout = new QVBoxLayout(tableSection);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(tableHeader, 0, Qt::AlignLeft);
    layout->addWidget(table, 1);
    updateTableHeader();
    return tableSection;
}

// Fixed-width side panel: the step card takes the free height, the word test sits under it.
QWidget* AutomataLabPage::createSidebar()
{
    sidebar = new QWidget;
    sidebar->setObjectName("labSidebar");
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addWidget(stepPanel, 1);
    layout->addWidget(simulationPanel, 0);
    sidebar->setFixedWidth(SIDE_WIDTH);
    return sidebar;
}

// With the 3D explainer: a stack of the 2D drawing and the 3D scene, and a "2D | 3D" toggle
// for the stage bar. Without it (or when its QML scene cannot load): just the 2D drawing.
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
    row->setSpacing(0);
    const char* const names[] = {"2D", "3D"};
    const char* const positions[] = {"first", "last"};
    const char* const tips[] = {"Flat drawing of the automaton",
                                "3D scene: drag to orbit, wheel to zoom, double-click to reset"};
    for (int id = 0; id < 2; ++id) {
        auto* button = new QPushButton(tr(names[id]));
        button->setCheckable(true);
        button->setProperty("segment", positions[id]);
        button->setFixedWidth(52);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr(tips[id]));
        viewButtons->addButton(button, id);
        row->addWidget(button);
    }
    connect(viewButtons, &QButtonGroup::idClicked, this, [this](int id) { setThreeD(id == 1); });
    return drawingStack;
#else
    return view;
#endif
}

// Space: play / pause, ← →: previous / next step, Home: first step. Page-wide, but not while
// typing in a field (a QLineEdit also claims these keys itself).
void AutomataLabPage::createShortcuts()
{
    const auto key = [this](QKeySequence sequence, std::function<void()> action) {
        auto* shortcut = new QShortcut(sequence, this);
        shortcut->setContext(Qt::WindowShortcut);
        connect(shortcut, &QShortcut::activated, this, [action] {
            if (!typingInField())
                action();
        });
    };
    key(Qt::Key_Space, [this] {
        if (stepPanel->isPlaying() || stepPanel->stepCount() > 1)
            togglePlayback();
    });
    key(Qt::Key_Right, [this] {
        stepPanel->stopPlaying();
        stepPanel->showStep(stepPanel->currentStep() + 1);
    });
    key(Qt::Key_Left, [this] {
        stepPanel->stopPlaying();
        stepPanel->showStep(stepPanel->currentStep() - 1);
    });
    key(Qt::Key_Home, [this] {
        stepPanel->stopPlaying();
        stepPanel->showStep(0);
    });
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
    if (!on) {
        showTable(true);
        view->fitToView();
    }
    updateOverlays();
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
    setRegexInvalid(false);
    saveStatus->hide();
    for (QAbstractButton* button : stageButtons->buttons())
        button->setEnabled(true);
    simulationPanel->setEnabled(true);
    saveButton->setEnabled(true);
    updateStageLabels();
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
    setRegexInvalid(!error.isEmpty());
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
    for (QAbstractButton* button : stageButtons->buttons())
        button->setEnabled(false);
    saveButton->setEnabled(false);
    saveStatus->hide();
    updateStageLabels();
    updateTableHeader();
    updateOverlays();
}

void AutomataLabPage::setRegexInvalid(bool invalid)
{
    if (regexEdit->property("invalid").toBool() == invalid)
        return;
    regexEdit->setProperty("invalid", invalid);
    regexEdit->style()->unpolish(regexEdit);
    regexEdit->style()->polish(regexEdit);
}

// "NFA · 14", "DFA · 5", "Min DFA · 4" (no count before a build).
void AutomataLabPage::updateStageLabels()
{
    for (int id = 0; id < STAGE_COUNT; ++id) {
        QAbstractButton* button = stageButtons->button(id);
        const QString name = tr(STAGE_LABELS[id]);
        button->setText(built ? QStringLiteral("%1 · %2").arg(name).arg(results[id].automaton.states.size())
                              : name);
    }
}

void AutomataLabPage::updateTableHeader()
{
    if (!tableHeader)
        return;
    const QString arrow = table->isHidden() ? QStringLiteral("▸") : QStringLiteral("▾");
    if (!built) {
        tableHeader->setText(tr("%1  Transition table").arg(arrow));
        return;
    }
    const int n = table->stateCount();
    tableHeader->setText(n == 1 ? tr("%1  Transition table · 1 state").arg(arrow)
                                : tr("%1  Transition table · %2 states").arg(arrow).arg(n));
}

void AutomataLabPage::selectStage(int stage)
{
    currentStage = stage;
    if (QAbstractButton* button = stageButtons->button(stage))
        button->setChecked(true);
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
    view->fitToView();
    updateOverlays();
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
    }
#endif
    updateTableHeader();
    updateOverlays();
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
        updateTableHeader();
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

// Caption (2D), "press Play" hint (3D, at the first step) and the 2D-only zoom buttons.
void AutomataLabPage::updateOverlays()
{
    if (!canvasHost)
        return;
    const bool inThreeD = threeDShown();
    for (QWidget* tool : twoDOnlyTools)
        tool->setVisible(!inThreeD);

    const QString sentence = built ? stepPanel->narration(stepPanel->currentStep()) : QString();
    captionLabel->setText(sentence);
    captionLabel->setVisible(!cinematic && !inThreeD && !sentence.isEmpty());

    hintLabel->setText(tr("Building the %1… press Play").arg(tr(STAGE_HINT_NAMES[currentStage])));
    hintLabel->setVisible(!cinematic && inThreeD && built && stepPanel->stepCount() > 1 &&
                          stepPanel->currentStep() == 0 && !stepPanel->isPlaying());
    layoutOverlays();
}

void AutomataLabPage::layoutOverlays()
{
    if (!canvasHost)
        return;
    const QRect area = canvasHost->rect();
    overlayTools->adjustSize();
    overlayTools->move(area.right() - overlayTools->width() - 11, 12);
    overlayTools->raise();

    if (captionLabel->isVisibleTo(canvasHost)) {
        const QMargins m = captionLabel->contentsMargins();
        const int maxWidth = qMax(120, int(area.width() * 0.8));
        const int natural = captionLabel->fontMetrics().horizontalAdvance(captionLabel->text()) +
                            m.left() + m.right() + 4;
        const int width = qMin(maxWidth, natural);
        int height = captionLabel->heightForWidth(width);
        if (height <= 0)
            height = captionLabel->sizeHint().height();
        captionLabel->setGeometry((area.width() - width) / 2, area.height() - height - 16, width, height);
        captionLabel->raise();
    }
    if (hintLabel->isVisibleTo(canvasHost)) {
        hintLabel->adjustSize();
        hintLabel->move((area.width() - hintLabel->width()) / 2, (area.height() - hintLabel->height()) / 2);
        hintLabel->raise();
    }
}

bool AutomataLabPage::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == canvasHost && event->type() == QEvent::Resize)
        layoutOverlays();
    return QWidget::eventFilter(watched, event);
}

void AutomataLabPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    applyResponsive();
}

// Sidebar 340 px (300 px below 1366 px); below 1200 px it hides and the stage bar gets a
// toggle for it. The automatic hide happens only when the width crosses 1200 px, so the
// user's toggle is kept while resizing.
void AutomataLabPage::applyResponsive()
{
    if (cinematic || !sidebar)
        return;
    const int width = window()->width();
    sidebar->setFixedWidth(width < COMPACT_WIDTH ? SIDE_WIDTH_COMPACT : SIDE_WIDTH);
    const bool narrow = width < NARROW_WIDTH;
    if (narrow != narrowLayout) {
        narrowLayout = narrow;
        sidebar->setHidden(narrow);
    }
    sidebarToggle->setVisible(narrow || sidebar->isHidden());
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
    connect(controller, &ExplainerController::traceFinished, this, &AutomataLabPage::endTrace);
    if (explainerPanel) {
        stepPanel->setSpeed(explainerPanel->speed());
        connect(explainerPanel, &ExplainerPanel::speedChanged, stepPanel, &StepPanel::setSpeed);
        connect(explainerPanel, &ExplainerPanel::cinematicRequested, this, [this] { setCinematic(true); });
    }
    connect(view3d, &Explainer3DView::escapePressed, this, [this] { setCinematic(false); });
    // The on-screen controls of the full-window view.
    connect(controller, &ExplainerController::commandRequested, this, [this](const QString& name) {
        if (name == "toggle") {
            togglePlayback();
        } else if (name == "pause") {
            // The camera was moved during Play: stay paused until the user presses Play.
            if (stepPanel->isPlaying())
                pausePlayback(tr("Paused: the camera was moved. Press Play to resume."));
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

    // Esc leaves cinematic mode; active only while it is on. (Space, ← → and Home are the
    // page-wide shortcuts of createShortcuts().)
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escape->setContext(Qt::WindowShortcut);
    escape->setEnabled(false);
    connect(escape, &QShortcut::activated, this, [this] { setCinematic(false); });
    cinematicKeys << escape;
#endif
}

// Play / Pause from the full view (its button or Space). Pausing stops the animation and the
// voice at once; Play replays the current step from its start.
void AutomataLabPage::togglePlayback()
{
    if (stepPanel->isPlaying())
        pausePlayback(tr("Paused"));
    else
        stepPanel->togglePlaying();
}

void AutomataLabPage::pausePlayback(const QString& note)
{
    stepPanel->stopPlaying();
#ifdef HAS_3D_EXPLAINER
    if (view3d)
        view3d->controller()->setPauseNote(note);
#else
    Q_UNUSED(note);
#endif
}

void AutomataLabPage::playbackChanged(bool playing)
{
#ifdef HAS_3D_EXPLAINER
    if (!view3d)
        return;
    ++advanceSerial;
    view3d->controller()->setPauseNote(QString());   // only a pause sets it again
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
    updateOverlays();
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
    // The table section collapses while the 3D view plays; it comes back afterwards.
    showTable(!cinematic && (!on || !threeDShown()));
}

void AutomataLabPage::showTable(bool on)
{
    tableSuppressed = !on;
    applyTableVisibility();
}

// The table is shown when the user wants it and focus mode does not collapse it. Collapsed,
// the section is just its header line and the splitter gives the room to the canvas.
void AutomataLabPage::applyTableVisibility()
{
    if (!tableSection || !leftSplitter)
        return;
    const bool on = tableExpanded && !tableSuppressed;
    const bool wasOn = !table->isHidden();
    if (on == wasOn) {
        updateTableHeader();
        return;
    }
    if (!on)
        splitBeforeCollapse = leftSplitter->sizes();
    table->setVisible(on);
    updateTableHeader();
    tableSection->setMaximumHeight(on ? QWIDGETSIZE_MAX : tableHeader->sizeHint().height());
    if (on) {
        QList<int> sizes = splitBeforeCollapse;
        if (sizes.size() != 2 || sizes[1] <= tableHeader->sizeHint().height()) {
            const int total = qMax(1, leftSplitter->height());
            sizes = {total * 65 / 100, total - total * 65 / 100};
        }
        leftSplitter->setSizes(sizes);
    }
}

// Cinematic mode (for presenting): the window goes full screen and everything but the 3D view
// is hidden — header, stage bar, overlays, playback bar, table section, sidebar and the main
// window's tabs. The 3D view itself never moves to another window (Qt 6.8's QQuickWidget does
// not survive that).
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
        // Every visible widget of this page that does not contain the 3D view: at each level
        // from the 3D view up to the page, the siblings of the branch that leads to it (the 2D
        // view, the canvas overlays, the playback bar, the table section and splitter handle,
        // the sidebar, the stage bar and the header).
        for (QWidget* level = view3d->parentWidget(); level; level = level->parentWidget()) {
            for (QWidget* child : level->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
                if (child->isVisible() && !child->isWindow() && child != view3d &&
                    !child->isAncestorOf(view3d))
                    hiddenForCinematic << child;
            }
            if (level == this)
                break;
        }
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
        layout()->setContentsMargins(PAGE_MARGINS);
        window->setWindowState(windowStateBeforeCinematic);
        cinematicFullScreen = false;
        setFocusMode(stepPanel->isPlaying());
        applyResponsive();
        updateOverlays();
    }
    view3d->controller()->setImmersive(on, cinematicFullScreen);
    for (QShortcut* shortcut : cinematicKeys)
        shortcut->setEnabled(on);
#else
    Q_UNUSED(on);
    Q_UNUSED(fullScreen);
#endif
}

// Inserts the DFA of the selected stage (the subset DFA when the NFA stage is selected) into
// the array of structures under the next free ID. The result shows briefly next to Save.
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
    QTimer::singleShot(6000, saveStatus, [this] { saveStatus->hide(); });
    if (!store.insert(copy, &error)) {
        const QString message = QString::fromStdString(error);
        saveStatus->setText(message);
        saveStatus->setToolTip(message);
        setRole(saveStatus, "error");
        return;
    }
    const QString full = tr("Saved as ID %1 — \"%2\" (%3 / %4 slots used).")
                             .arg(copy.id)
                             .arg(QString::fromStdString(copy.name))
                             .arg(store.size())
                             .arg(store.capacity());
    saveStatus->setText(tr("Saved as ID %1").arg(copy.id));
    saveStatus->setToolTip(full);
    saveButton->setToolTip(full);
    setRole(saveStatus, "success");
    emit automatonSaved();
}
