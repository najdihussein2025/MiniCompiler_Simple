// AutomataLabPage.h
// The Automata Lab: regular expression → ε-NFA (Thompson) → DFA (subset construction) →
// minimal DFA (Moore), each algorithm replayed step by step, plus "test a word" and "save".
#pragma once

#include "../core/Compiler.h"
#include "../core/automata/AlgorithmStep.h"

#include <QWidget>
#include <array>
#include <set>

class AutomatonView;
class Explainer3DView;
class QButtonGroup;
class QLabel;
class QStackedWidget;
class QLineEdit;
class QPushButton;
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
    void showAutomatonInViews(const Automaton& automaton);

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
    TransitionTable* table;
    StepPanel* stepPanel;
    SimulationPanel* simulationPanel;
    QPushButton* saveButton;
    QLabel* saveStatus;
};
