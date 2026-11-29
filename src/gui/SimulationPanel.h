// SimulationPanel.h
// "TEST A WORD" card of the Automata Lab (it draws its own white card): finds ONE path of the automaton through the word
// (an accepting one if it exists) and replays it live, one arrow at a time, ε-arrows included.
// With manual pacing (the 3D explainer animates and narrates each move), the replay does not
// use its timer: the page calls advance() when the current move is over.
#pragma once

#include "../core/automata/Automaton.h"

#include <QFrame>
#include <set>
#include <utility>
#include <vector>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTimer;

class SimulationPanel : public QFrame {
    Q_OBJECT
public:
    // One arrow of the replayed path: from --symbol--> to (symbol is ε or one character).
    struct Move {
        int from = 0;
        QString symbol;
        int to = 0;
    };

    explicit SimulationPanel(QWidget* parent = nullptr);

    void setAutomaton(const Automaton& automaton);   // also forgets the last result
    void runWord(const QString& word);               // fills the box and starts the replay
    void stop();                                     // stops a replay that is running
    void clearResult();
    void setManualPacing(bool on);
    void advance();                                  // manual pacing: take the next arrow

signals:
    void runStarted();   // before the run: the page shows the finished automaton
    // One replay step: the state the path is in now, and the arrow (from, to) just taken.
    void stepReached(const std::set<int>& stateIds, const std::vector<std::pair<int, int>>& moves);
    // A run starts: the word, the whole path that will be replayed, and the verdict.
    void replayPrepared(const QString& word, const std::vector<SimulationPanel::Move>& path,
                        const SimulationResult& result);
    // The replay has taken `shown` arrows of the path (0 = at the start).
    void positionReached(int shown);

private:
    void run();
    void findPath();
    void showPosition();
    void hideResult();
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
    QLabel* tapeLabel;             // the symbol chips (shown only after a run)
    QPlainTextEdit* pathTrace;     // the path so far: four lines at most, then it scrolls
    QLabel* verdictLabel;          // the "Accepted" / "Rejected" pill
    QLabel* reasonLabel;           // one short line under the pill
    QTimer* replayTimer;
    bool manualPacing = false;
};
