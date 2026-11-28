// ExplanationBuilder.h
// Writes the narration of the Automata Lab: one or two plain-English sentences per recorded
// algorithm step and per entry of a word's run. Deterministic templates filled only with facts
// from the step records (StepDetail) and the simulation result: nothing is guessed, and the
// same input always gives the same sentence.
#pragma once

#include "AlgorithmStep.h"

#include <set>
#include <string>
#include <vector>

class ExplanationBuilder {
public:
    // `input` is the automaton the algorithm read: the NFA for the subset construction (its
    // sets are NFA states). Thompson and minimisation steps only use the step itself.
    static std::string forStep(const AlgorithmStep& step, const Automaton& input = Automaton());

    // Entry i of result.trace: 0 = before reading anything, i = after reading word[i - 1].
    static std::string forTraceEntry(const Automaton& automaton, const std::string& word,
                                     const SimulationResult& result, size_t entry);

    // Why the word is accepted, gets stuck, or ends in a non-accepting state.
    static std::string verdict(const Automaton& automaton, const std::string& word,
                               const SimulationResult& result);

    // "q3" for one state, "{q3, q4, q5}" for several, "∅" for none.
    static std::string stateSet(const Automaton& automaton, const std::vector<int>& states);
    static std::string stateSet(const Automaton& automaton, const std::set<int>& states);
    // "q4", "q4 and q5", "q4, q5 and q6".
    static std::string nameList(const std::vector<std::string>& names);
};
