// AutomataLabPage.h
// The Automata Lab: regular expression → ε-NFA (Thompson) → DFA (subset construction) →
// minimal DFA (Moore), each algorithm replayed step by step, plus "test a word" and "save".
//
// Widget tree (one screen, no page scrolling):
//   header      title · regex field (+ error line) · Examples ▾ · Build · Save
//   stage bar   [sidebar toggle] · NFA | DFA | Min DFA · ... · 2D | 3D
//   work        left: vertical splitter [canvas section | table section], right: sidebar
//     canvas section   canvas host (2D/3D stack + overlays: zoom/fit/cinematic, caption,
//                      3D hint) over the playback bar (StepPanel's bar + ExplainerPanel)
//     table section    "▾ Transition table · N states" header over the table
//     sidebar          step card (StepPanel), test-a-word card (SimulationPanel)
#pragma once

#include "../core/Compiler.h"
#include "../core/automata/AlgorithmStep.h"

#include <QPointer>
#include <QStringList>
#include <QWidget>
#include <array>
#include <set>

class AutomatonView;
class Explainer3DView;
class ExplainerPanel;
class QButtonGroup;
class QLabel;
class QLineEdit;
class QPushButton;
class QShortcut;
class QSplitter;
class QStackedWidget;
class QToolButton;
class SimulationPanel;
class StepPanel;
class TransitionTable;

class AutomataLabPage : public QWidget {
    Q_OBJECT
public:
    enum Stage { NfaStage = 0, DfaStage = 1, MinimalStage = 2 };
    static constexpr int STAGE_COUNT = 3;

    explicit AutomataLabPage(Compiler& compiler, QWidget* parent = nullptr);

    // Builds the three automata of `regex`; false (and a red error line) when it is invalid.
    bool buildRegex(const QString& regex);

signals:
    void automatonSaved();   // a DFA was inserted into the store

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* createHeader();
    QWidget* createStageBar();
    QWidget* createCanvasSection();
    QWidget* createTableSection();
    QWidget* createSidebar();
    QWidget* createDrawing();       // the 2D view, or a stack of the 2D and 3D views
    void createShortcuts();
    void setThreeD(bool on);        // which of the two views is shown
    bool threeDShown() const;
    void showAutomatonInViews(const Automaton& automaton);
    void updateStageLabels();
    void updateTableHeader();
    void updateOverlays();          // caption / hint / 2D-only buttons
    void layoutOverlays();
    void applyResponsive();         // sidebar width and auto-hide by window width
    void setRegexInvalid(bool invalid);

    // 3D narrated explainer (only with HAS_3D_EXPLAINER).
    void connectExplainer();
    void playbackChanged(bool playing);
    void togglePlayback();
    void pausePlayback(const QString& note);
    void beatFinished();
    void endTrace();                // a 3D word test is over or interrupted
    void setFocusMode(bool on);     // the 3D view takes the table's room while it plays
    void showTable(bool on);        // false collapses the table section (focus mode)
    void applyTableVisibility();
    // Only the 3D view, filling the window (Play / Run) or the whole screen (Cinematic mode).
    // Esc or the view's Exit button leaves it.
    void setCinematic(bool on, bool fullScreen = true);
    const Automaton& stageInput(int stage) const;

    bool build();
    void clearResults(const QString& error);
    void selectStage(int stage);
    void showStep(int index);
    void showFinishedAutomaton();
    void highlight(const std::set<int>& stateIds);
    void saveToStore();

    Compiler& compiler;
    std::array<AlgorithmResult, STAGE_COUNT> results;
    bool built = false;
    int currentStage = NfaStage;
    QString builtRegex;

    // Header.
    QWidget* header = nullptr;
    QLineEdit* regexEdit;
    QLabel* regexError;
    QPushButton* saveButton;
    QLabel* saveStatus;
    // Stage bar.
    QWidget* stageBar = nullptr;
    QButtonGroup* stageButtons = nullptr;
    QToolButton* sidebarToggle = nullptr;
    // Canvas.
    AutomatonView* view;
    // The 3D explainer (only when built with it and its QML scene loaded); the 2D/3D toggle.
    Explainer3DView* view3d = nullptr;
    QStackedWidget* drawingStack = nullptr;
    QWidget* viewToggle = nullptr;
    QButtonGroup* viewButtons = nullptr;
    ExplainerPanel* explainerPanel = nullptr;
    QWidget* canvasHost = nullptr;          // the drawing and its overlays
    QWidget* overlayTools = nullptr;        // top-right zoom / fit / cinematic buttons
    QList<QWidget*> twoDOnlyTools;          // zoom in / out / fit
    QToolButton* cinematicButton = nullptr;
    QLabel* captionLabel = nullptr;         // the current step's sentence (2D)
    QLabel* hintLabel = nullptr;            // "Building the NFA… press Play" (3D)
    // Table section.
    QSplitter* leftSplitter = nullptr;      // canvas section over table section
    QList<int> splitBeforeCollapse;         // splitter sizes before the table was collapsed
    QWidget* tableSection = nullptr;
    QToolButton* tableHeader = nullptr;
    bool tableExpanded = true;              // the user's choice (header click)
    bool tableSuppressed = false;           // focus mode collapsed it
    // Sidebar.
    QWidget* sidebar = nullptr;
    bool narrowLayout = false;              // window narrower than 1200 px: sidebar auto-hidden

    bool cinematic = false;
    bool cinematicFullScreen = false;
    QList<QPointer<QWidget>> hiddenForCinematic;   // what cinematic mode hid, to show it again
    Qt::WindowStates windowStateBeforeCinematic;
    QList<QShortcut*> cinematicKeys;      // Esc (enabled in cinematic mode only)
    QStringList narrations;         // of the current stage's steps
    bool quietStepChange = false;   // a step shown by the page itself, not by the user
    bool traceRunning = false;      // a test word is being replayed in 3D
    int advanceSerial = 0;          // invalidates delayed "next step / next move" calls
    TransitionTable* table;
    StepPanel* stepPanel;
    SimulationPanel* simulationPanel;
};
