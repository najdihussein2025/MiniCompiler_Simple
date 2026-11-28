// Automaton.cpp
// The automaton's helpers, ε-closure and move, running a word, and reading an automaton
// written as text.
#include "Automaton.h"

#include <cctype>
#include <sstream>

int Automaton::addState(const std::string& label, bool accepting, const std::string& token)
{
    State state;
    state.id = static_cast<int>(states.size());
    state.label = label;
    state.isAccepting = accepting;
    state.acceptToken = token;
    states.push_back(state);
    return state.id;
}

void Automaton::addTransition(int from, const std::string& symbol, int to)
{
    transitions.push_back({from, symbol, to});
}

std::set<std::string> Automaton::alphabet() const
{
    std::set<std::string> symbols;
    for (const Transition& t : transitions) {
        if (t.symbol != EPSILON)
            symbols.insert(t.symbol);
    }
    return symbols;
}

std::vector<Transition> Automaton::transitionsFrom(int stateId) const
{
    std::vector<Transition> result;
    for (const Transition& t : transitions) {
        if (t.from == stateId)
            result.push_back(t);
    }
    return result;
}

bool symbolMatches(const std::string& symbol, char c)
{
    const unsigned char uc = static_cast<unsigned char>(c);

    if (symbol == EPSILON)
        return false;                       // ε never consumes a character
    if (symbol.size() == 1)
        return symbol[0] == c;              // plain literal
    if (symbol == "letter")
        return std::isalpha(uc) || c == '_';
    if (symbol == "digit")
        return std::isdigit(uc);
    if (symbol == "space")
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    if (symbol == "any")
        return true;

    // "other(xyz)" = every character except x, y and z. "\n" inside means newline.
    const std::string prefix = "other(";
    if (symbol.compare(0, prefix.size(), prefix) == 0 && symbol.back() == ')') {
        const std::string excluded = symbol.substr(prefix.size(), symbol.size() - prefix.size() - 1);
        for (size_t i = 0; i < excluded.size(); ++i) {
            char blocked = excluded[i];
            if (blocked == '\\' && i + 1 < excluded.size() && excluded[i + 1] == 'n') {
                blocked = '\n';
                ++i;
            }
            if (blocked == c)
                return false;
        }
        return true;
    }
    return false;
}

std::set<int> epsilonClosure(const Automaton& nfa, const std::set<int>& states)
{
    // Depth-first search that only follows ε-edges.
    std::set<int> closure = states;
    std::vector<int> toVisit(states.begin(), states.end());
    while (!toVisit.empty()) {
        const int current = toVisit.back();
        toVisit.pop_back();
        for (const Transition& t : nfa.transitions) {
            if (t.from == current && t.symbol == EPSILON && !closure.count(t.to)) {
                closure.insert(t.to);
                toVisit.push_back(t.to);
            }
        }
    }
    return closure;
}

std::set<int> moveOnSymbol(const Automaton& automaton, const std::set<int>& states, char c)
{
    std::set<int> reached;
    for (const Transition& t : automaton.transitions) {
        if (states.count(t.from) && symbolMatches(t.symbol, c))
            reached.insert(t.to);
    }
    return reached;
}

static bool containsAccepting(const Automaton& automaton, const std::set<int>& states)
{
    for (int id : states) {
        if (id >= 0 && id < static_cast<int>(automaton.states.size()) && automaton.states[id].isAccepting)
            return true;
    }
    return false;
}

SimulationResult simulate(const Automaton& automaton, const std::string& input)
{
    // The same loop works for both kinds: a DFA is an NFA whose set of current states never
    // holds more than one state and that has no ε-moves.
    SimulationResult result;
    const bool isNfa = automaton.kind == AutomatonKind::NFA;

    std::set<int> current = {automaton.startState};
    if (isNfa)
        current = epsilonClosure(automaton, current);
    result.trace.push_back(current);

    for (size_t i = 0; i < input.size(); ++i) {
        std::set<int> next = moveOnSymbol(automaton, current, input[i]);
        if (isNfa)
            next = epsilonClosure(automaton, next);
        if (next.empty()) {
            result.message = "Rejected: no transition on '" + std::string(1, input[i]) +
                             "' (position " + std::to_string(i + 1) + ")";
            result.stuckAt = static_cast<int>(i);
            return result;
        }
        current = next;
        result.trace.push_back(current);
    }

    result.accepted = containsAccepting(automaton, current);
    result.message = result.accepted ? "Accepted: the run ends in an accepting state"
                                     : "Rejected: the run ends in a non-accepting state";
    return result;
}

std::string kindToString(AutomatonKind kind)
{
    return kind == AutomatonKind::NFA ? "NFA" : "DFA";
}

namespace {

std::vector<std::string> splitWords(const std::string& line)
{
    std::vector<std::string> words;
    std::istringstream stream(line);
    std::string word;
    while (stream >> word)
        words.push_back(word);
    return words;
}

// The id of the state called `label`, created if it does not exist yet.
int stateNamed(Automaton& automaton, const std::string& label)
{
    for (const State& state : automaton.states) {
        if (state.label == label)
            return state.id;
    }
    return automaton.addState(label);
}

}   // namespace

bool parseAutomaton(const std::string& text, const std::string& tokenClass, Automaton& out,
                    std::string& error, bool allowNfa)
{
    Automaton automaton;
    bool hasStart = false;
    bool hasAccept = false;
    std::istringstream lines(text);
    std::string line;
    int lineNumber = 0;

    while (std::getline(lines, line)) {
        ++lineNumber;
        const std::vector<std::string> words = splitWords(line);
        const std::string where = "Line " + std::to_string(lineNumber) + ": ";
        if (words.empty())
            continue;
        if (words[0] == "start") {
            if (words.size() != 2) {
                error = where + "write \"start\" followed by one state, e.g. start q0";
                return false;
            }
            automaton.startState = stateNamed(automaton, words[1]);
            hasStart = true;
        } else if (words[0] == "accept") {
            if (words.size() < 2) {
                error = where + "write \"accept\" followed by the accepting states, e.g. accept q1";
                return false;
            }
            for (size_t i = 1; i < words.size(); ++i) {
                State& state = automaton.states[stateNamed(automaton, words[i])];
                state.isAccepting = true;
                state.acceptToken = tokenClass;
            }
            hasAccept = true;
        } else if (words.size() == 3) {
            const int from = stateNamed(automaton, words[0]);
            const int to = stateNamed(automaton, words[2]);
            const bool isEpsilon = words[1] == "eps" || words[1] == EPSILON;
            if (isEpsilon && !allowNfa) {
                error = where + "an ε-move is only allowed in an NFA";
                return false;
            }
            // Deterministic: one state cannot have two transitions on the same symbol.
            for (const Transition& t : automaton.transitions) {
                if (t.from == from && t.symbol == words[1] && !isEpsilon) {
                    if (!allowNfa) {
                        error = where + "state " + words[0] + " already has a transition on '" +
                                words[1] + "' (a DFA allows only one)";
                        return false;
                    }
                    automaton.kind = AutomatonKind::NFA;
                }
            }
            if (isEpsilon)
                automaton.kind = AutomatonKind::NFA;
            automaton.addTransition(from, isEpsilon ? EPSILON : words[1], to);
        } else {
            error = where + "expected \"start q\", \"accept q ...\" or a transition \"from symbol to\"";
            return false;
        }
    }

    if (!hasStart) {
        error = "The automaton has no start state (add a line: start q0).";
        return false;
    }
    if (!hasAccept) {
        error = "The automaton has no accepting state (add a line: accept q1).";
        return false;
    }
    out.kind = automaton.kind;
    out.states = automaton.states;
    out.transitions = automaton.transitions;
    out.startState = automaton.startState;
    return true;
}
