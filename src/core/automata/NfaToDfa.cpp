// NfaToDfa.cpp
// Subset construction (Ch. 2, slides 70–73 and 80–89): every DFA state stands for the set of
// NFA states the NFA could be in. Also the ε-closure table that the construction relies on.
#include "NfaToDfa.h"

#include <map>
#include <queue>

namespace {

// Each step keeps a snapshot of the whole DFA, so with a large alphabet the steps alone could
// take hundreds of megabytes. Past this many, only the final result is recorded.
const std::size_t kMaxShownSteps = 300;

// "{q0,q1,q3}" — the NFA states inside one DFA state, by their labels.
std::string setLabel(const Automaton& nfa, const std::set<int>& nfaStates)
{
    std::string text = "{";
    for (int id : nfaStates) {
        if (text.size() > 1)
            text += ",";
        text += nfa.states[id].label;
    }
    return text + "}";
}

std::string dfaName(int dfaStateId)
{
    return "D" + std::to_string(dfaStateId);
}

// The input alphabet: every single-character symbol used by the NFA (ε is already excluded).
std::vector<char> inputAlphabet(const Automaton& nfa)
{
    std::vector<char> symbols;
    for (const std::string& symbol : nfa.alphabet()) {
        if (symbol.size() == 1)
            symbols.push_back(symbol[0]);
    }
    return symbols;
}

bool containsAccepting(const Automaton& nfa, const std::set<int>& nfaStates)
{
    for (int id : nfaStates) {
        if (nfa.states[id].isAccepting)
            return true;
    }
    return false;
}

std::vector<int> asList(const std::set<int>& states)
{
    return std::vector<int>(states.begin(), states.end());
}

// Subset construction: every DFA state stands for a set of NFA states. We discover the sets
// with a breadth-first worklist; each set is turned into a DFA state only once.
class SubsetConstruction {
public:
    SubsetConstruction(const Automaton& sourceNfa, std::vector<AlgorithmStep>& stepLog)
        : nfa(sourceNfa), steps(stepLog)
    {
        dfa.kind = AutomatonKind::DFA;
    }

    Automaton run();
    bool stoppedEarly() const { return tooManyStates; }

private:
    int addDfaState(const std::set<int>& nfaStates);
    void exploreTransition(int from, char symbol);
    void recordStep(const std::string& title, const std::string& explanation,
                    const std::vector<int>& highlighted, const std::set<int>& nfaStates,
                    StepDetail detail, bool always = false);

    const Automaton& nfa;
    std::vector<AlgorithmStep>& steps;
    Automaton dfa;
    std::map<std::set<int>, int> dfaStateOf;    // NFA set -> DFA state id
    std::vector<std::set<int>> nfaSetOf;        // DFA state id -> NFA set
    std::queue<int> unmarked;                   // DFA states whose moves are not computed yet
    bool tooManyStates = false;
};

// Returns -1 (and stops the construction) when the DFA already has MAX_STATES states.
int SubsetConstruction::addDfaState(const std::set<int>& nfaStates)
{
    if (static_cast<int>(dfa.states.size()) >= NfaToDfa::MAX_STATES) {
        tooManyStates = true;
        return -1;
    }
    const int id = dfa.addState(dfaName(static_cast<int>(dfa.states.size())),
                                containsAccepting(nfa, nfaStates));
    dfa.states[id].note = setLabel(nfa, nfaStates);
    dfaStateOf[nfaStates] = id;
    nfaSetOf.push_back(nfaStates);
    unmarked.push(id);
    return id;
}

// One cell of the DFA table: D' = ε-closure(move(D, symbol)). No transition (and no dead
// state) when the move is empty: the DFA stays partial.
void SubsetConstruction::exploreTransition(int from, char symbol)
{
    const std::string a(1, symbol);
    const std::set<int> moved = moveOnSymbol(nfa, nfaSetOf[from], symbol);
    StepDetail detail;
    detail.symbol = a;
    detail.fromState = from;
    detail.sourceSet = asList(nfaSetOf[from]);
    if (moved.empty()) {
        detail.kind = StepKind::SubsetNoMove;
        recordStep(dfaName(from) + " on '" + a + "'",
                   "move(" + dfaName(from) + ", '" + a + "') = ∅: no state of " +
                       setLabel(nfa, nfaSetOf[from]) + " has an arrow labelled '" + a +
                       "'. The DFA gets no transition here.",
                   {from}, nfaSetOf[from], detail);
        return;
    }
    const std::set<int> closure = epsilonClosure(nfa, moved);

    const bool isNew = dfaStateOf.count(closure) == 0;
    const int to = isNew ? addDfaState(closure) : dfaStateOf[closure];
    if (to < 0)
        return;
    dfa.addTransition(from, a, to);
    detail.kind = StepKind::SubsetMove;
    detail.toState = to;
    detail.createdState = isNew;
    detail.moveSet = asList(moved);
    detail.closureSet = asList(closure);

    std::string text = "move(" + dfaName(from) + ", '" + a + "') = " + setLabel(nfa, moved) +
                       ", then ε-closure = " + setLabel(nfa, closure) + ". ";
    text += isNew ? "This set is new, so it becomes state " + dfaName(to) + "."
                  : "This set is already " + dfaName(to) + ", so the arrow goes there.";
    if (isNew && dfa.states[to].isAccepting)
        text += " It contains an accepting NFA state, so " + dfaName(to) + " is accepting.";
    const std::vector<int> highlighted = from == to ? std::vector<int>{from} : std::vector<int>{from, to};
    recordStep(dfaName(from) + " on '" + a + "'", text, highlighted, closure, detail);
}

void SubsetConstruction::recordStep(const std::string& title, const std::string& explanation,
                                    const std::vector<int>& highlighted,
                                    const std::set<int>& nfaStates, StepDetail detail, bool always)
{
    if (steps.size() >= kMaxShownSteps && !always)
        return;
    AlgorithmStep step;
    step.title = title;
    step.explanation = explanation;
    step.snapshot = dfa;
    step.highlighted = highlighted;
    step.inputHighlighted = asList(nfaStates);
    step.detail = std::move(detail);
    steps.push_back(step);
}

Automaton SubsetConstruction::run()
{
    const std::set<int> startClosure = epsilonClosure(nfa, {nfa.startState});
    dfa.startState = addDfaState(startClosure);
    StepDetail start;
    start.kind = StepKind::SubsetStart;
    start.toState = dfa.startState;
    start.createdState = true;
    start.moveSet = {nfa.startState};
    start.closureSet = asList(startClosure);
    recordStep("start state",
               "D0 = ε-closure({" + nfa.states[nfa.startState].label + "}) = " +
                   setLabel(nfa, startClosure) +
                   ": every NFA state reachable from the start without reading anything. "
                   "Each DFA state is written under its set of NFA states.",
               {dfa.startState}, startClosure, start);

    const std::vector<char> alphabet = inputAlphabet(nfa);
    while (!unmarked.empty() && !tooManyStates) {
        const int current = unmarked.front();
        unmarked.pop();
        for (char symbol : alphabet)
            exploreTransition(current, symbol);
    }

    std::string summary = "Done: every DFA state has been processed. The DFA has " +
                          std::to_string(dfa.states.size()) + " states. A DFA state is accepting "
                          "when its set contains an accepting NFA state.";
    if (steps.size() >= kMaxShownSteps)
        summary += " (Only the first " + std::to_string(kMaxShownSteps) + " steps are shown.)";
    StepDetail done;
    done.kind = StepKind::SubsetResult;
    recordStep("result", summary, {}, {}, done, true);
    return dfa;
}

std::string dfaNameFor(const std::string& nfaName)
{
    if (nfaName.compare(0, 3, "NFA") == 0)
        return "DFA" + nfaName.substr(3);
    return nfaName.empty() ? "DFA" : "DFA of " + nfaName;
}

// "q0 → q1 (ε), q1 → q2 (ε)": the ε-moves followed while computing one closure.
std::string epsilonPath(const Automaton& nfa, const std::set<int>& closure)
{
    std::string text;
    for (const Transition& t : nfa.transitions) {
        if (t.symbol == EPSILON && closure.count(t.from)) {
            if (!text.empty())
                text += ", ";
            text += nfa.states[t.from].label + " →ε " + nfa.states[t.to].label;
        }
    }
    return text;
}

}  // namespace

AlgorithmResult NfaToDfa::convert(const Automaton& nfa)
{
    AlgorithmResult result;
    if (nfa.states.empty()) {
        result.error = "The NFA has no states.";
        return result;
    }
    SubsetConstruction construction(nfa, result.steps);
    result.automaton = construction.run();
    result.automaton.name = dfaNameFor(nfa.name);
    if (construction.stoppedEarly()) {
        result.error = "Subset construction stopped: the DFA would need more than " +
                       std::to_string(MAX_STATES) + " states (an NFA with n states can need up to "
                       "2^n of them). Try a shorter regular expression.";
        result.steps.clear();
    }
    return result;
}

std::vector<AlgorithmStep> NfaToDfa::closureSteps(const Automaton& nfa)
{
    std::vector<AlgorithmStep> steps;
    for (const State& state : nfa.states) {
        const std::set<int> closure = epsilonClosure(nfa, {state.id});
        AlgorithmStep step;
        step.title = "ε-closure(" + state.label + ")";
        step.explanation = "ε-closure(" + state.label + ") = " + setLabel(nfa, closure) + ". ";
        const std::string path = epsilonPath(nfa, closure);
        step.explanation += closure.size() == 1
                                ? "No ε-arrow leaves " + state.label + ", so the closure is the state alone."
                                : "Start at " + state.label + " and follow only ε-arrows: " + path + ".";
        step.snapshot = nfa;
        step.highlighted = asList(closure);
        step.inputHighlighted = step.highlighted;
        steps.push_back(step);
    }
    return steps;
}

std::string NfaToDfa::setText(const Automaton& nfa, const std::set<int>& states)
{
    return setLabel(nfa, states);
}
