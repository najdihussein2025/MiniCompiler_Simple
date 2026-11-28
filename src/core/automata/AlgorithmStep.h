// AlgorithmStep.h
// One recorded step of an automata algorithm (Thompson, ε-closure, subset construction,
// minimisation). The Automata Lab replays these steps one by one.
#pragma once

#include "Automaton.h"

#include <string>
#include <vector>

struct AlgorithmStep {
    std::string title;                 // short, e.g. "Step 3 — union"
    std::string explanation;           // one or two sentences in plain language
    Automaton snapshot;                // the automaton as it looks after this step
    std::vector<int> highlighted;      // states of the snapshot to paint in the accent colour
    // States of the algorithm's *input* automaton involved in this step: the NFA states of
    // the set being processed (subset construction), or of an ε-closure.
    std::vector<int> inputHighlighted;
    // Minimisation only: the group of every snapshot state in the current partition.
    std::vector<int> groupOf;
};

// What every algorithm returns: the final automaton plus how we got there.
struct AlgorithmResult {
    Automaton automaton;
    std::vector<AlgorithmStep> steps;
    std::string error;                 // non-empty when the input was invalid (e.g. bad regex)
    bool ok() const { return error.empty(); }
};
