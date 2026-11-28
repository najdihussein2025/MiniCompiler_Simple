// AlgorithmStep.h
// One recorded step of an automata algorithm (Thompson, ε-closure, subset construction,
// minimisation). The Automata Lab replays these steps one by one.
#pragma once

#include "Automaton.h"

#include <string>
#include <vector>

// What a step did, so the 3D explainer can animate it and the narration can describe it from
// facts, never by reading the explanation text back.
enum class StepKind {
    Info,               // nothing to animate (e.g. the postfix form)
    ThompsonFragment,   // a literal (or ε) machine was pushed
    ThompsonCombine,    // concatenation, union, star, plus or optional
    ThompsonResult,
    SubsetStart,        // D0 = ε-closure(start)
    SubsetMove,         // D' = ε-closure(move(D, a)), new or already known
    SubsetNoMove,       // move(D, a) = ∅
    SubsetResult,
    MooreUnreachable,
    MooreDeadState,
    MooreRound,         // a refinement round that splits at least one group (or round 0)
    MooreStable,        // a round that splits nothing
    MooreResult
};

// Moore: one group of the old partition that splits in this round.
struct GroupSplit {
    std::vector<int> group;                  // states of the old group (snapshot ids)
    std::vector<std::vector<int>> pieces;    // the new groups it splits into
    std::string symbol;                      // a symbol on which two pieces differ
    int witnessA = -1;                       // two states that lead to different groups on it
    int witnessB = -1;
};

// The facts of one step. Which fields are filled depends on `kind`.
struct StepDetail {
    StepKind kind = StepKind::Info;

    // Thompson. operation: "literal", "empty", "concatenation", "union", "star", "plus",
    // "optional". operands: the states of each machine that was combined.
    std::string operation;
    std::string postfix;                         // Info step of Thompson: the postfix form
    std::vector<int> newStates;                  // states created by this step
    std::vector<Transition> newTransitions;      // transitions created by this step
    std::vector<std::vector<int>> operands;
    int fragmentStart = -1;                      // the machine pushed by this step
    int fragmentAccept = -1;

    // Shared: the symbol read (literal, subset move, Moore distinguishing symbol).
    std::string symbol;

    // Subset construction. fromState / toState are DFA ids (the snapshot); the sets are NFA
    // ids (the input automaton). closureSet = ε-closure(moveSet).
    int fromState = -1;
    int toState = -1;
    bool createdState = false;                   // toState was made by this step
    std::vector<int> sourceSet;                  // the NFA set of fromState
    std::vector<int> moveSet;                    // move(sourceSet, symbol)
    std::vector<int> closureSet;

    // Minimisation. Ids are those of the step's snapshot (the working DFA), except
    // mergedInto, which are ids of the minimal DFA (the result step's snapshot).
    int round = -1;
    std::vector<int> previousGroupOf;            // partition before this round
    std::vector<GroupSplit> splits;
    std::vector<std::string> removedStates;      // unreachable states (names of the input DFA)
    int deadState = -1;
    std::vector<std::vector<int>> mergedGroups;  // groups of ≥ 2 equivalent states (working ids)
    std::vector<std::vector<std::string>> mergedNames;   // the same, by name
    std::vector<int> mergedInto;
};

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
    StepDetail detail;
};

// What every algorithm returns: the final automaton plus how we got there.
struct AlgorithmResult {
    Automaton automaton;
    std::vector<AlgorithmStep> steps;
    std::string error;                 // non-empty when the input was invalid (e.g. bad regex)
    bool ok() const { return error.empty(); }
};
