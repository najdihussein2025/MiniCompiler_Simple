// NfaToDfa.h
// Subset construction: every DFA state stands for the set of NFA states the NFA could be in.
#pragma once

#include "AlgorithmStep.h"

#include <set>
#include <string>
#include <vector>

class NfaToDfa {
public:
    // Fails (result.error) when the DFA would need more than MAX_STATES states.
    // The DFA states are named D0, D1, ... and keep their NFA set in State::note.
    static AlgorithmResult convert(const Automaton& nfa);

    // One step per NFA state: its ε-closure, with the ε-moves followed to get it.
    static std::vector<AlgorithmStep> closureSteps(const Automaton& nfa);

    // "{q0,q1}": a set of NFA states written with their labels.
    static std::string setText(const Automaton& nfa, const std::set<int>& states);

    // An NFA with n states can need up to 2^n DFA states, e.g. for (a|b)*a(a|b)(a|b)...(a|b).
    // Every step stores a snapshot of the DFA, so the construction stops here instead of
    // filling the memory; such a DFA would be unreadable on screen anyway.
    static constexpr int MAX_STATES = 200;
};
