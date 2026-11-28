// AutomataLabPage.h
// The Automata Lab: regular expression → ε-NFA (Thompson) → DFA (subset construction) →
// minimal DFA (Moore), each algorithm replayed step by step, plus "test a word" and "save".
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
class QStackedWidget;
class QLineEdit;
class QPushButton;
class QShortcut;
class QTabBar;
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


private:
    QWidget* createInputCard();
    QWidget* createSideColumn();
    QWidget* createDrawing();       // the 2D view, or a stack of the 2D and 3D views
    void setThreeD(bool on);        // which of the two views is shown
    bool threeDShown() const;
    void showAutomatonInViews(const Automaton& automaton);

    // 3D narrated explainer (only with HAS_3D_EXPLAINER).
    void connectExplainer();
    void playbackChanged(bool playing);
    void beatFinished();
    void endTrace();                // a 3D word test is over or interrupted
    void setFocusMode(bool on);     // the 3D view takes the table's room while it plays
    // Only the 3D view, filling the window (Play / Run) or the whole screen (Cinematic mode).
    // Esc or the view's Exit button leaves it.
    void setCinematic(bool on, bool fullScreen = true);
    QString stepFacts(int index) const;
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

    QLineEdit* regexEdit;
    QLabel* regexError;
    QTabBar* stageTabs;
    QLabel* summaryLabel;
    AutomatonView* view;
    // The 3D explainer (only when built with it and its QML scene loaded); the 2D/3D toggle.
    Explainer3DView* view3d = nullptr;
    QStackedWidget* drawingStack = nullptr;
    QWidget* viewToggle = nullptr;
    QButtonGroup* viewButtons = nullptr;
    ExplainerPanel* explainerPanel = nullptr;
    bool cinematic = false;
    bool cinematicFullScreen = false;
    QList<QPointer<QWidget>> hiddenForCinematic;   // what cinematic mode hid, to show it again
    Qt::WindowStates windowStateBeforeCinematic;
    QList<QShortcut*> cinematicKeys;      // Esc, Space, ←, → (enabled in cinematic mode only)
    QStringList narrations;         // of the current stage's steps
    bool quietStepChange = false;   // a step shown by the page itself, not by the user
    bool traceRunning = false;      // a test word is being replayed in 3D
    int advanceSerial = 0;          // invalidates delayed "next step / next move" calls
    TransitionTable* table;
    StepPanel* stepPanel;
    SimulationPanel* simulationPanel;
    QPushButton* saveButton;
    QLabel* saveStatus;
};
