// SimulationPanel.h
// "TEST A WORD" card of the Automata Lab: finds ONE path of the automaton through the word
// (an accepting one if it exists) and replays it live, one arrow at a time, ε-arrows included.
#pragma once

#include "../core/automata/Automaton.h"

#include <QFrame>
#include <set>
#include <utility>
#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QTimer;

class SimulationPanel : public QFrame {
    Q_OBJECT
public:
    explicit SimulationPanel(QWidget* parent = nullptr);

    void setAutomaton(const Automaton& automaton);   // also forgets the last result
    void runWord(const QString& word);               // fills the box and starts the replay
    void stop();                                     // stops a replay that is running
    void clearResult();

signals:
    void runStarted();   // before the run: the page shows the finished automaton
    // One replay step: the state the path is in now, and the arrow (from, to) just taken.
    void stepReached(const std::set<int>& stateIds, const std::vector<std::pair<int, int>>& moves);

private:
    // One arrow of the path: from --symbol--> to (symbol is ε or one character of the word).
    struct Move {
        int from = 0;
        QString symbol;
        int to = 0;
    };

    void run();
    void findPath();
    void showPosition();
    QString tapeHtml() const;
    QString name(int stateId) const;

    Automaton automaton;
    SimulationResult result;       // simulate(): the verdict and its reason
    QString word;
    std::vector<Move> path;        // the one path that is replayed
    int shown = 0;                 // arrows of `path` already taken
    int consumed = 0;              // characters read after `shown` arrows

    QLineEdit* wordEdit;
    QPushButton* runButton;
    QLabel* tapeLabel;
    QLabel* pathLabel;
    QScrollArea* pathScroll;       // a long word scrolls here instead of stretching the page
    QLabel* verdictLabel;
    QTimer* replayTimer;
};
