// Tests for ExplanationBuilder, the narration of the Automata Lab: every recorded step of the
// four example regexes gets a short sentence built from its facts, and a word's run is
// explained when it is accepted, gets stuck (also on a symbol outside the alphabet) or ends in
// a non-accepting state. Called from core_tests.cpp.

#include "core/automata/DfaMinimizer.h"
#include "core/automata/ExplanationBuilder.h"
#include "core/automata/NfaToDfa.h"
#include "core/automata/RegexToNfa.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const std::string& what, const std::string& actual = "")
{
    if (!ok) {
        std::cout << "FAILED (explanation): " << what << "\n";
        if (!actual.empty())
            std::cout << "    got: " << actual << "\n";
        ++failures;
    }
}

bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

int sentenceCount(const std::string& text)
{
    int count = 1;
    for (size_t i = 0; i + 1 < text.size(); ++i) {
        if (text[i] == '.' && text[i + 1] == ' ')
            ++count;
    }
    return count;
}

struct Stages {
    AlgorithmResult nfa;
    AlgorithmResult dfa;
    AlgorithmResult minimal;
};

Stages build(const std::string& regex)
{
    Stages s;
    s.nfa = RegexToNfa::build(regex);
    s.dfa = NfaToDfa::convert(s.nfa.automaton);
    s.minimal = DfaMinimizer::minimize(s.dfa.automaton);
    return s;
}

// Every step: one or two sentences, ending with a full stop, with no unfilled fact ("?").
void checkAllSteps(const std::string& regex, const Stages& s)
{
    const struct {
        const char* name;
        const AlgorithmResult& result;
        const Automaton& input;
    } stages[] = {{"NFA", s.nfa, Automaton()}, {"DFA", s.dfa, s.nfa.automaton},
                  {"minimal", s.minimal, s.dfa.automaton}};
    for (const auto& stage : stages) {
        check(!stage.result.steps.empty(), regex + " " + stage.name + ": has steps");
        for (const AlgorithmStep& step : stage.result.steps) {
            const std::string text = ExplanationBuilder::forStep(step, stage.input);
            const std::string where = regex + " " + stage.name + " step '" + step.title + "'";
            check(!text.empty() && text.back() == '.', where + ": a sentence", text);
            check(sentenceCount(text) <= 2, where + ": at most two sentences", text);
            check(!contains(text, "?"), where + ": every fact is known", text);
        }
    }
}

std::string verdictOf(const Automaton& automaton, const std::string& word, SimulationResult* out = nullptr)
{
    const SimulationResult run = simulate(automaton, word);
    if (out)
        *out = run;
    return ExplanationBuilder::verdict(automaton, word, run);
}

void testABB()
{
    const std::string regex = "(a|b)*abb";
    const Stages s = build(regex);
    checkAllSteps(regex, s);
    const Automaton& dfa = s.dfa.automaton;

    // Accepted.
    std::string text = verdictOf(dfa, "aabb");
    check(text == "After 'aabb' we end in D4, which is accepting, so the word is in the language.",
          "aabb is accepted, in D4", text);
    text = verdictOf(s.nfa.automaton, "aabb");
    check(contains(text, "contains the accepting state q13") && contains(text, "in the language"),
          "NFA run of aabb names the accepting NFA state", text);

    // Stuck on a symbol that is not in the alphabet: the exact failure point.
    SimulationResult run;
    text = verdictOf(dfa, "aacc", &run);
    check(run.stuckAt == 2, "aacc gets stuck on the first 'c' (index 2)");
    check(text == "After 'aa' we are in D1. D1 has no transition on 'c', so the automaton gets stuck. "
                  "'c' isn't in the alphabet {a, b}.",
          "aacc: where it stops and why", text);
    text = verdictOf(s.nfa.automaton, "aacc");
    check(contains(text, "No state has a transition on 'c'"), "NFA: no state of the set can read 'c'", text);

    // Ends in a non-accepting state.
    text = verdictOf(dfa, "aab");
    check(text == "After 'aab' we end in D3, which is not accepting, so the word is rejected.",
          "aab ends in a non-accepting state", text);

    // Trace entries: start, then one sentence per character.
    const SimulationResult trace = simulate(dfa, "ab");
    check(ExplanationBuilder::forTraceEntry(dfa, "ab", trace, 0) == "We start in D0.", "trace entry 0");
    check(ExplanationBuilder::forTraceEntry(dfa, "ab", trace, 2) == "Reading 'b' from D1 takes us to D3.",
          "trace entry 2", ExplanationBuilder::forTraceEntry(dfa, "ab", trace, 2));

    // A subset step whose ε-closure adds states, and the start step.
    bool sawClosure = false;
    for (const AlgorithmStep& step : s.dfa.steps) {
        const std::string sentence = ExplanationBuilder::forStep(step, s.nfa.automaton);
        if (step.detail.kind == StepKind::SubsetStart)
            check(sentence == "The start state D0 is the ε-closure of q0: {q0, q1, q2, q3, q4, q5}.",
                  "subset start step", sentence);
        if (step.detail.kind == StepKind::SubsetMove && step.detail.fromState == 0 &&
            step.detail.symbol == "b") {
            sawClosure = true;
            check(sentence == "From {q0, q1, q2, q3, q4, q5} reading 'b' we reach q7. The ε-closure adds "
                              "q1, q2, q3, q4, q5 and q9, giving {q1, q2, q3, q4, q5, q7, q9}, a new state D2.",
                  "subset step D0 on 'b'", sentence);
        }
        if (step.detail.kind == StepKind::SubsetMove && !step.detail.createdState)
            check(contains(sentence, ", which is already D"), "a known set says which state it is", sentence);
    }
    check(sawClosure, "the subset construction records D0 on 'b'");

    // Moore merges the two states that behave the same.
    const std::string merge = ExplanationBuilder::forStep(s.minimal.steps.back(), s.dfa.automaton);
    check(merge == "D0 and D2 behave the same on every input, so Moore merges them.", "Moore merge", merge);
    const AlgorithmStep& merged = s.minimal.steps.back();
    check(merged.detail.mergedGroups.size() == 1 && merged.detail.mergedInto.size() == 1 &&
              merged.detail.mergedInto[0] >= 0,
          "the merge records the merged group and the state it became");
}

void testAStarBPlus()
{
    const std::string regex = "a*b+";
    const Stages s = build(regex);
    checkAllSteps(regex, s);
    const Automaton& dfa = s.minimal.automaton;
    check(contains(verdictOf(dfa, "aab"), "is in the language"), "a*b+ accepts aab", verdictOf(dfa, "aab"));
    const std::string a = verdictOf(dfa, "a");
    check(contains(a, "which is not accepting, so the word is rejected"), "a*b+ rejects a", a);
    const std::string ba = verdictOf(dfa, "ba");
    check(contains(ba, "has no transition on 'a'") && !contains(ba, "alphabet"),
          "ba gets stuck on 'a', which is in the alphabet", ba);
}

void testABorCStar()
{
    const std::string regex = "(ab|c)*";
    const Stages s = build(regex);
    checkAllSteps(regex, s);
    const Automaton& dfa = s.dfa.automaton;
    const std::string empty = verdictOf(dfa, "");
    check(contains(empty, "The empty word leaves us in D0, which is accepting"), "(ab|c)* accepts ε", empty);
    check(contains(verdictOf(dfa, "abc"), "is in the language"), "(ab|c)* accepts abc");
    const std::string abd = verdictOf(dfa, "abd");
    check(contains(abd, "'d' isn't in the alphabet {a, b, c}"), "abd: 'd' is not in the alphabet", abd);
    const std::string a = verdictOf(dfa, "a");
    check(contains(a, "not accepting"), "(ab|c)* rejects a", a);
}

void testABCD()
{
    const std::string regex = "a(b|c)*d";
    const Stages s = build(regex);
    checkAllSteps(regex, s);
    const Automaton& dfa = s.dfa.automaton;
    check(contains(verdictOf(dfa, "abcd"), "is in the language"), "a(b|c)*d accepts abcd");
    check(contains(verdictOf(dfa, "ad"), "is in the language"), "a(b|c)*d accepts ad");
    const std::string abc = verdictOf(dfa, "abc");
    check(contains(abc, "not accepting"), "a(b|c)*d rejects abc", abc);
    // D0 = {q0}: one NFA state that cannot read 'c'.
    for (const AlgorithmStep& step : s.dfa.steps) {
        if (step.detail.kind == StepKind::SubsetNoMove && step.detail.fromState == 0 && step.detail.symbol == "c") {
            const std::string sentence = ExplanationBuilder::forStep(step, s.nfa.automaton);
            check(sentence == "q0 has no arrow labelled 'c', so D0 gets no transition on 'c'.",
                  "empty move from a one-state set", sentence);
        }
    }
    const std::string b = verdictOf(dfa, "b");
    check(contains(b, "At the start we are in D0.") && contains(b, "no transition on 'b'"),
          "b gets stuck before reading anything", b);
    const std::string merge = ExplanationBuilder::forStep(s.minimal.steps.back(), s.dfa.automaton);
    check(contains(merge, "behave the same on every input, so Moore merges them."), "a(b|c)*d merge", merge);
}

// The NFA always starts at q0 (states numbered breadth-first from the start), every state is
// named after its id, the steps use the same names, and the DFA and minimal DFA are unchanged.
void testStartIsQ0()
{
    const char* const regexes[] = {"(a|b)*abb", "a*b+", "(ab|c)*", "a(b|c)*d"};
    for (const char* regex : regexes) {
        const Stages s = build(regex);
        const Automaton& nfa = s.nfa.automaton;
        check(nfa.startState == 0 && nfa.states[0].label == "q0", std::string(regex) + ": the NFA starts at q0");
        bool named = true;
        for (const State& state : nfa.states)
            named = named && state.label == "q" + std::to_string(state.id);
        check(named, std::string(regex) + ": every NFA state is named after its id");
        const AlgorithmStep& last = s.nfa.steps.back();
        check(last.detail.fragmentStart == 0 && last.snapshot.startState == 0,
              std::string(regex) + ": the result step shows the start as q0");
        check(ExplanationBuilder::forStep(last).find("starts at q0") != std::string::npos,
              std::string(regex) + ": the result sentence says it starts at q0", ExplanationBuilder::forStep(last));
    }
    const Stages abb = build("(a|b)*abb");
    check(abb.nfa.automaton.states.size() == 14 && abb.dfa.automaton.states.size() == 5 &&
              abb.minimal.automaton.states.size() == 4,
          "(a|b)*abb still gives 14 -> 5 -> 4 states");
}

}   // namespace

int runExplanationTests()
{
    failures = 0;
    testStartIsQ0();
    testABB();
    testAStarBPlus();
    testABorCStar();
    testABCD();
    return failures;
}
