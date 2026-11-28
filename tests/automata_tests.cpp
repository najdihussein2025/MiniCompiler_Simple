// Tests for the automata (brief 4.1): running a word through a DFA, reading an automaton
// written as text, the AutomatonStore array of structures (insert / delete / search by ID),
// and the algorithms of the Automata Lab (Thompson, ε-closure, subsets, minimisation).
// Called from core_tests.cpp.

#include "core/automata/AutomatonStore.h"
#include "core/automata/DfaMinimizer.h"
#include "core/automata/NfaToDfa.h"
#include "core/automata/RegexToNfa.h"

#include <functional>

#include <iostream>
#include <string>
#include <vector>

namespace {

void check(bool ok, const std::string& what, int& failures)
{
    if (!ok) {
        std::cout << "FAILED (automata): " << what << "\n";
        ++failures;
    }
}

// The identifier DFA the Insert dialog shows as its example: a letter, then letters or digits.
const char* IDENTIFIER_DFA =
    "start q0\n"
    "accept q1\n"
    "q0 letter q1\n"
    "q1 letter q1\n"
    "q1 digit q1\n";

void testSimulation(int& failures)
{
    Automaton dfa;
    std::string error;
    check(parseAutomaton(IDENTIFIER_DFA, "Identifier", dfa, error), "identifier DFA is read", failures);

    const SimulationResult run = simulate(dfa, "x12");
    check(run.accepted && run.trace.size() == 4, "x12 is accepted, path has one state per character "
                                                "plus the start", failures);
    check(!simulate(dfa, "").accepted, "the empty word ends in the start state: rejected", failures);

    const SimulationResult stuck = simulate(dfa, "1x");
    check(!stuck.accepted && stuck.message.find("'1'") != std::string::npos,
          "a run that gets stuck says which character has no transition", failures);
}

void testParseAutomaton(int& failures)
{
    Automaton dfa;
    std::string error;
    check(parseAutomaton(IDENTIFIER_DFA, "Identifier", dfa, error), "identifier DFA is read", failures);
    check(dfa.states.size() == 2 && dfa.transitions.size() == 3 && dfa.startState == 0,
          "2 states and 3 transitions", failures);
    check(dfa.states[1].isAccepting && dfa.states[1].acceptToken == "Identifier",
          "accepting state gets the token class", failures);

    Automaton bad;
    check(!parseAutomaton("start q0\naccept q1\nq0 a q1\nq0 a q0\n", "", bad, error) &&
              error.find("Line 4") == 0,
          "two transitions on one symbol from one state are refused (not a DFA)", failures);
    check(!parseAutomaton("accept q1\nq0 a q1\n", "", bad, error), "missing start state is refused",
          failures);
    check(!parseAutomaton("start q0\nq0 a q1\n", "", bad, error), "missing accepting state is refused",
          failures);
    check(!parseAutomaton("start q0\naccept q1\nq0 q1\n", "", bad, error) && error.find("Line 3") == 0,
          "a line that is not a transition is refused with its number", failures);
}

Automaton namedAutomaton(int id, const std::string& name)
{
    Automaton automaton;
    std::string error;
    parseAutomaton("start q0\naccept q1\nq0 a q1\n", "", automaton, error);
    automaton.id = id;
    automaton.name = name;
    return automaton;
}

void testStore(int& failures)
{
    AutomatonStore store;
    check(store.size() == 0 && store.capacity() == 32, "new store is empty", failures);
    check(store.insert(namedAutomaton(5, "five")) && store.insert(namedAutomaton(7, "seven")) &&
              store.insert(namedAutomaton(9, "nine")),
          "insert three automata", failures);

    std::string error;
    check(!store.insert(namedAutomaton(7, "again"), &error) && !error.empty() && store.size() == 3,
          "duplicate ID is refused with a reason", failures);

    const Automaton* found = store.findById(9);
    check(found != nullptr && found->name == "nine", "findById finds ID 9", failures);
    check(store.indexOfId(9) == 2, "ID 9 is in slot items[2]", failures);
    check(store.findById(42) == nullptr, "findById returns nullptr for a missing ID", failures);
    check(store.nextFreeId() == 1, "nextFreeId is the smallest unused positive ID", failures);

    check(store.remove(7) && store.size() == 2, "remove ID 7", failures);
    check(store.at(0).id == 5 && store.at(1).id == 9, "later items shift left after remove", failures);
    check(!store.remove(7), "removing a missing ID fails", failures);

    while (store.size() < store.capacity())
        store.insert(namedAutomaton(store.nextFreeId(), "filler"));
    error.clear();
    check(!store.insert(namedAutomaton(1000, "overflow"), &error) && !error.empty(),
          "a full store refuses a new automaton", failures);
}

// Every word over `alphabet` with length 0..maxLength.
std::vector<std::string> allWords(const std::string& alphabet, size_t maxLength)
{
    std::vector<std::string> words = {""};
    for (size_t start = 0; start < words.size(); ++start) {
        if (words[start].size() == maxLength)
            continue;
        for (char c : alphabet)
            words.push_back(words[start] + c);
    }
    return words;
}

// Regex → NFA → DFA → minimal DFA: the three machines must agree with `inLanguage` on every
// short word. Returns the minimal DFA.
Automaton checkChain(const std::string& regex, const std::function<bool(const std::string&)>& inLanguage,
                     int& failures)
{
    const AlgorithmResult nfa = RegexToNfa::build(regex);
    const AlgorithmResult dfa = NfaToDfa::convert(nfa.automaton);
    const AlgorithmResult minimal = DfaMinimizer::minimize(dfa.automaton);
    check(nfa.ok() && dfa.ok() && minimal.ok(), regex + ": the three algorithms succeed", failures);
    check(nfa.automaton.kind == AutomatonKind::NFA && dfa.automaton.kind == AutomatonKind::DFA,
          regex + ": Thompson gives an NFA, the subset construction a DFA", failures);
    for (const std::string& word : allWords("abcd", 5)) {
        const bool want = inLanguage(word);
        const std::string where = regex + " on '" + word + "'";
        check(simulate(nfa.automaton, word).accepted == want, where + " (NFA)", failures);
        check(simulate(dfa.automaton, word).accepted == want, where + " (DFA)", failures);
        check(simulate(minimal.automaton, word).accepted == want, where + " (minimal DFA)", failures);
    }
    return minimal.automaton;
}

void testConversionChain(int& failures)
{
    const Automaton abb = checkChain("(a|b)*abb", [](const std::string& w) {
        return w.find_first_not_of("ab") == std::string::npos && w.size() >= 3 &&
               w.compare(w.size() - 3, 3, "abb") == 0;
    }, failures);
    check(abb.states.size() == 4, "the minimal DFA of (a|b)*abb has 4 states (as in the course)",
          failures);
    checkChain("aa*|bb*", [](const std::string& w) {
        return !w.empty() && w.find_first_not_of(w[0]) == std::string::npos && (w[0] == 'a' || w[0] == 'b');
    }, failures);
    checkChain("a(b|c)*d", [](const std::string& w) {
        return w.size() >= 2 && w.front() == 'a' && w.back() == 'd' &&
               w.find_first_not_of("bc", 1) == w.size() - 1;
    }, failures);
    const Automaton even = checkChain("((a|b)(a|b))*", [](const std::string& w) {
        return w.find_first_not_of("ab") == std::string::npos && w.size() % 2 == 0;
    }, failures);
    check(even.states.size() == 2, "the minimal DFA of ((a|b)(a|b))* has 2 states", failures);

    std::string error;
    check(RegexToNfa::withConcatenation("a(b|c)*d", &error) == "a.(b|c)*.d", "concatenation made "
          "visible", failures);
    check(RegexToNfa::toPostfix("(a|b)*abb") == "ab|*a.b.b.", "postfix of (a|b)*abb", failures);
    check(!RegexToNfa::build("a||").ok() && !RegexToNfa::build("(a").ok(), "invalid regexes are "
          "refused", failures);
}

void testSubsetSteps(int& failures)
{
    // The NFA of slides 91–95: q0 -ε-> q1 -ε-> q2, q2 -a-> q0, q0 -b-> q3, q1 -b-> q1.
    Automaton nfa;
    std::string error;
    check(parseAutomaton("start q0\naccept q3\nq0 eps q1\nq1 eps q2\nq2 a q0\nq0 b q3\nq1 b q1\n",
                         "", nfa, error, true) && nfa.kind == AutomatonKind::NFA,
          "an NFA with ε-moves is read from text", failures);
    check(!parseAutomaton("start q0\naccept q1\nq0 eps q1\n", "", nfa, error, false),
          "ε-moves are refused when a DFA is required", failures);

    const std::vector<AlgorithmStep> closures = NfaToDfa::closureSteps(nfa);
    check(closures.size() == 4 && closures[0].explanation.find("{q0,q1,q2}") != std::string::npos,
          "ε-closure(q0) = {q0,q1,q2}, as on slide 91", failures);

    const AlgorithmResult dfa = NfaToDfa::convert(nfa);
    check(dfa.ok() && dfa.automaton.states[0].label == "D0" && dfa.automaton.states[0].note == "{q0,q1,q2}",
          "D0 stands for {q0,q1,q2}", failures);
    check(!dfa.steps.empty() && dfa.steps.front().inputHighlighted.size() == 3,
          "each step names the NFA states it works on", failures);
    for (const std::string& word : allWords("ab", 5))
        check(simulate(nfa, word).accepted == simulate(dfa.automaton, word).accepted,
              "NFA and DFA agree on '" + word + "'", failures);

    const AlgorithmResult minimal = DfaMinimizer::minimize(dfa.automaton);
    bool roundsHaveGroups = true;
    for (const AlgorithmStep& step : minimal.steps) {
        if (step.title.compare(0, 5, "round") == 0)
            roundsHaveGroups = roundsHaveGroups && !step.groupOf.empty();
    }
    check(roundsHaveGroups, "every minimisation round records its groups", failures);
}

}  // namespace

int runAutomataTests()
{
    int failures = 0;
    testSimulation(failures);
    testParseAutomaton(failures);
    testStore(failures);
    testConversionChain(failures);
    testSubsetSteps(failures);
    return failures;
}
