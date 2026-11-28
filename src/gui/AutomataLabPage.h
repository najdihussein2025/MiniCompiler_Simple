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
class QLabel;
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
    TransitionTable* table;
    StepPanel* stepPanel;
    SimulationPanel* simulationPanel;
    QPushButton* saveButton;
    QLabel* saveStatus;
};
