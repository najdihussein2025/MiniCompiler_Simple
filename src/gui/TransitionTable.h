// TransitionTable.h
// Shows the transition function δ of an automaton as a table: one row per state, one column per
// symbol (plus ε for an NFA); → marks the start state and * an accepting one, as on the board.
#pragma once

#include "../core/automata/Automaton.h"

#include <QTableWidget>
#include <set>

class TransitionTable : public QTableWidget {
    Q_OBJECT
public:
    explicit TransitionTable(QWidget* parent = nullptr);

    // `noteTitle` names an extra column showing State::note (e.g. the NFA set of a DFA state);
    // it is only added when some state has a note.
    void showAutomaton(const Automaton& automaton, const QString& noteTitle = QString());
    void highlightStates(const std::set<int>& stateIds);   // tints the rows of these states
    void clearTable();

private:
    QString targetsOf(int stateId, const std::string& symbol) const;

    Automaton automaton;
};
