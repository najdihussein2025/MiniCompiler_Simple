// DfaMinimizer.h
// DFA minimisation by partition refinement (Moore's algorithm): start from
// {accepting, non-accepting} and keep splitting groups whose states behave differently.
#pragma once

#include "AlgorithmStep.h"

class DfaMinimizer {
public:
    static AlgorithmResult minimize(const Automaton& dfa);
};
