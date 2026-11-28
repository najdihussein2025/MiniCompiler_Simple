// Automaton.h
// One finite automaton described as plain data: states + transitions (brief 4.1). It is the
// 5-tuple of the course (states E, alphabet Σ, transitions δ, start e0, final states F).
// The lexer DFAs, the DFAs saved from the Automata Lab, and the NFA / DFA /
// minimal DFA of the Automata Lab all use this struct.
#pragma once

#include <set>
#include <string>
#include <vector>

// NFA: ε-moves allowed, and a state may have several moves on the same symbol.
// DFA: no ε-move, and at most one move per state and symbol.
enum class AutomatonKind { NFA, DFA };

// The empty-string symbol used on NFA transitions.
inline const std::string EPSILON = "ε";

struct State {
    int id = 0;                  // unique inside its automaton, also the index in `states`
    std::string label;           // what the GUI prints inside the circle, e.g. "q3" or "D2"
    bool isAccepting = false;
    std::string acceptToken;     // token class recognised in this state ("Identifier", ...)
    std::string note;            // optional second line, e.g. the NFA set {q0,q1} of a DFA state
};

// A transition reads one *symbol*. A symbol is either
//   - a single literal character: "a", "=", "{"
//   - EPSILON (NFA only)
//   - a character class: "letter" [A-Za-z_], "digit" [0-9], "any" (every char),
//     "other(xyz)" (every char except the ones listed inside the parentheses),
//     "space" (space, tab, \r, \n).
// Classes keep the lexer DFA small enough to draw.
struct Transition {
    int from = 0;
    std::string symbol;
    int to = 0;
};

struct Automaton {
    int id = 0;                  // unique key used by the AutomatonStore
    std::string name;
    // The source language whose tokens this automaton recognises ("C++", "Python",
    // ...), or "" for an automaton made by the user.
    std::string language;
    AutomatonKind kind = AutomatonKind::DFA;
    std::vector<State> states;
    std::vector<Transition> transitions;
    int startState = 0;

    int addState(const std::string& label, bool accepting = false, const std::string& token = "");
    void addTransition(int from, const std::string& symbol, int to);
    std::set<std::string> alphabet() const;          // every symbol except ε
    std::vector<Transition> transitionsFrom(int stateId) const;
};

// True when character `c` is accepted by `symbol` (literal or class, see above).
bool symbolMatches(const std::string& symbol, char c);

// ε-closure of a set of NFA states: the states reachable using only ε-moves (slide 80).
std::set<int> epsilonClosure(const Automaton& nfa, const std::set<int>& states);

// The states reachable from `states` by reading the character `c` (no ε-closure applied).
// The textbook calls it "move".
std::set<int> moveOnSymbol(const Automaton& automaton, const std::set<int>& states, char c);

// Result of running a word through the automaton.
struct SimulationResult {
    bool accepted = false;
    // One entry per step, the first one before any character is read. For a DFA every entry
    // holds one state; for an NFA it holds every state the NFA could be in (after ε-closure).
    std::vector<std::set<int>> trace;
    std::string message;          // e.g. "Rejected: no transition on 'c' (position 3)"
    // Index in the word of the character that has no transition (the run got stuck there),
    // or -1 when the whole word was read.
    int stuckAt = -1;
};

SimulationResult simulate(const Automaton& automaton, const std::string& input);

std::string kindToString(AutomatonKind kind);

// Reads an automaton written as text, one line per piece of information:
//   start q0                (the start state)
//   accept q1 q2            (the accepting states)
//   q0 letter q1            (a transition: from-state, symbol, to-state)
//   q0 eps q2               (an ε-move, NFA only; "ε" works too)
// States are created as they appear. Every accepting state recognises `tokenClass`.
// With allowNfa false the automaton must be a DFA. Returns false and sets `error` (with the
// line number) when a line cannot be read.
bool parseAutomaton(const std::string& text, const std::string& tokenClass, Automaton& out,
                    std::string& error, bool allowNfa = false);
