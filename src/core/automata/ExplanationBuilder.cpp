// ExplanationBuilder.cpp
#include "ExplanationBuilder.h"

#include <algorithm>
#include <map>

namespace {

std::string name(const Automaton& automaton, int id)
{
    if (id < 0 || id >= static_cast<int>(automaton.states.size()))
        return "?";
    return automaton.states[id].label;
}

std::vector<std::string> names(const Automaton& automaton, const std::vector<int>& ids)
{
    std::vector<std::string> list;
    for (int id : ids)
        list.push_back(name(automaton, id));
    return list;
}

std::string quoted(const std::string& symbol)
{
    return symbol == EPSILON ? "ε" : "'" + symbol + "'";
}

std::string plural(size_t count, const std::string& one, const std::string& many)
{
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

// "{D0, D1} and {D4}": the groups of a partition, each by its states' names.
std::string partitionText(const Automaton& automaton, const std::vector<int>& groupOf)
{
    std::map<int, std::vector<int>> members;
    for (size_t s = 0; s < groupOf.size(); ++s)
        members[groupOf[s]].push_back(static_cast<int>(s));
    std::vector<std::string> groups;
    for (const auto& group : members) {
        std::string text = "{";
        for (size_t i = 0; i < group.second.size(); ++i)
            text += (i > 0 ? ", " : "") + name(automaton, group.second[i]);
        groups.push_back(text + "}");
    }
    return ExplanationBuilder::nameList(groups);
}

std::string groupText(const Automaton& automaton, const std::vector<int>& group)
{
    std::string text = "{";
    for (size_t i = 0; i < group.size(); ++i)
        text += (i > 0 ? ", " : "") + name(automaton, group[i]);
    return text + "}";
}

std::string thompsonStep(const AlgorithmStep& step)
{
    const StepDetail& d = step.detail;
    const Automaton& nfa = step.snapshot;
    const std::string start = name(nfa, d.fragmentStart);
    const std::string accept = name(nfa, d.fragmentAccept);

    if (d.kind == StepKind::ThompsonFragment) {
        if (d.operation == "empty")
            return "The empty string becomes a tiny machine: " + start + " goes to " + accept +
                   " by an ε-move.";
        return "Literal " + quoted(d.symbol) + " becomes a tiny machine: " + start + " goes to " +
               accept + " on " + quoted(d.symbol) + ".";
    }
    if (d.kind == StepKind::ThompsonResult)
        return "Done: the NFA has " + plural(nfa.states.size(), "state", "states") + ", starts at " +
               start + " and accepts only at " + accept + ".";

    // The ε-move added between two old states (concatenation link, or the loop back of
    // star and plus): neither of its ends was created by this step.
    std::string linkFrom = "?";
    std::string linkTo = "?";
    for (const Transition& t : d.newTransitions) {
        const bool oldFrom = std::find(d.newStates.begin(), d.newStates.end(), t.from) == d.newStates.end();
        const bool oldTo = std::find(d.newStates.begin(), d.newStates.end(), t.to) == d.newStates.end();
        if (oldFrom && oldTo) {
            linkFrom = name(nfa, t.from);
            linkTo = name(nfa, t.to);
        }
    }
    if (d.operation == "concatenation")
        return "Concatenation joins the two machines with an ε-move from " + linkFrom + " to " +
               linkTo + ".";
    if (d.operation == "union")
        return "Union adds a new start " + start + " that branches by ε into both machines, and a new "
               "accept " + accept + " that both of them lead to.";
    if (d.operation == "star")
        return "Star wraps the machine with a new start " + start + " and accept " + accept +
               ". One ε-move skips the machine, another loops from " + linkFrom + " back to " + linkTo +
               " to repeat it.";
    if (d.operation == "plus")
        return "Plus is star without the skip: the machine runs at least once, with an ε-move from " +
               linkFrom + " back to " + linkTo + " to repeat it.";
    if (d.operation == "optional")
        return "Optional adds a new start " + start + " that either enters the machine or jumps by ε "
               "straight to the new accept " + accept + ".";
    return step.title + ".";
}

std::string subsetStep(const AlgorithmStep& step, const Automaton& nfa)
{
    const StepDetail& d = step.detail;
    const Automaton& dfa = step.snapshot;
    switch (d.kind) {
    case StepKind::SubsetStart:
        return "The start state " + name(dfa, d.toState) + " is the ε-closure of " +
               ExplanationBuilder::stateSet(nfa, d.moveSet) + ": " +
               ExplanationBuilder::stateSet(nfa, d.closureSet) + ".";
    case StepKind::SubsetNoMove: {
        const std::string who = d.sourceSet.size() == 1
                                    ? name(nfa, d.sourceSet.front()) + " has no arrow labelled "
                                    : "From " + ExplanationBuilder::stateSet(nfa, d.sourceSet) +
                                          " no state has an arrow labelled ";
        return who + quoted(d.symbol) + ", so " + name(dfa, d.fromState) + " gets no transition on " +
               quoted(d.symbol) + ".";
    }
    case StepKind::SubsetMove: {
        std::string text = "From " + ExplanationBuilder::stateSet(nfa, d.sourceSet) + " reading " +
                           quoted(d.symbol) + " we reach " + ExplanationBuilder::stateSet(nfa, d.moveSet) + ". ";
        std::vector<int> added;
        for (int s : d.closureSet) {
            if (std::find(d.moveSet.begin(), d.moveSet.end(), s) == d.moveSet.end())
                added.push_back(s);
        }
        const std::string target = name(dfa, d.toState);
        const bool accepting = d.toState >= 0 && dfa.states[d.toState].isAccepting;
        const std::string what = d.createdState
                                     ? std::string(", a new ") + (accepting ? "accepting " : "") + "state " + target
                                     : ", which is already " + target;
        if (added.empty())
            text += "The ε-closure adds nothing, so the set stays " +
                    ExplanationBuilder::stateSet(nfa, d.closureSet) + what + ".";
        else
            text += "The ε-closure adds " + ExplanationBuilder::nameList(names(nfa, added)) + ", giving " +
                    ExplanationBuilder::stateSet(nfa, d.closureSet) + what + ".";
        return text;
    }
    case StepKind::SubsetResult:
        return "Every DFA state has been processed: the DFA has " +
               plural(dfa.states.size(), "state", "states") + ".";
    default:
        return step.title + ".";
    }
}

std::string mooreStep(const AlgorithmStep& step)
{
    const StepDetail& d = step.detail;
    const Automaton& picture = step.snapshot;
    switch (d.kind) {
    case StepKind::MooreUnreachable:
        if (d.removedStates.empty())
            return "Every state is reachable from the start, so nothing is removed.";
        return ExplanationBuilder::nameList(d.removedStates) + " can never be reached from the start, so " +
               (d.removedStates.size() == 1 ? "it is" : "they are") + " removed.";
    case StepKind::MooreDeadState:
        return "Some moves are missing, so a dead state " + name(picture, d.deadState) +
               " is added to catch them.";
    case StepKind::MooreRound: {
        if (d.round == 0)
            return "Round 0 separates the accepting states from the others: " +
                   partitionText(picture, step.groupOf) + ".";
        if (d.splits.empty())
            return "Round " + std::to_string(d.round) + ": " + partitionText(picture, step.groupOf) + ".";
        const GroupSplit& first = d.splits.front();
        std::string text = "In round " + std::to_string(d.round) + ", " + groupText(picture, first.group) +
                           " splits because on " + quoted(first.symbol) + " " + name(picture, first.witnessA) +
                           " and " + name(picture, first.witnessB) + " lead to different groups.";
        if (d.splits.size() > 1) {
            std::vector<std::string> others;
            for (size_t i = 1; i < d.splits.size(); ++i)
                others.push_back(groupText(picture, d.splits[i].group));
            text += " " + ExplanationBuilder::nameList(others) + (others.size() == 1 ? " splits" : " split") +
                    " as well.";
        }
        return text;
    }
    case StepKind::MooreStable:
        return "Round " + std::to_string(d.round) +
               " splits nothing, so the partition is stable: each group becomes one state.";
    case StepKind::MooreResult: {
        if (d.mergedNames.empty())
            return "No two states behave the same, so the DFA was already minimal.";
        std::string text = ExplanationBuilder::nameList(d.mergedNames.front()) +
                           " behave the same on every input, so Moore merges them.";
        if (d.mergedNames.size() > 1) {
            std::vector<std::string> others;
            for (size_t i = 1; i < d.mergedNames.size(); ++i)
                others.push_back(ExplanationBuilder::nameList(d.mergedNames[i]));
            text += " The same goes for " + ExplanationBuilder::nameList(others) + ".";
        }
        return text;
    }
    default:
        return step.title + ".";
    }
}

// Where the run is after a trace entry: "D1" for a DFA, the set for an NFA.
std::string whereText(const Automaton& automaton, const std::set<int>& states)
{
    return ExplanationBuilder::stateSet(automaton, states);
}

std::string wordText(const std::string& word)
{
    return "'" + word + "'";
}

bool inAlphabet(const Automaton& automaton, char c)
{
    for (const std::string& symbol : automaton.alphabet()) {
        if (symbolMatches(symbol, c))
            return true;
    }
    return false;
}

std::string alphabetText(const Automaton& automaton)
{
    std::string text = "{";
    for (const std::string& symbol : automaton.alphabet())
        text += (text.size() > 1 ? ", " : "") + symbol;
    return text + "}";
}

std::vector<int> acceptingIn(const Automaton& automaton, const std::set<int>& states)
{
    std::vector<int> accepting;
    for (int id : states) {
        if (id >= 0 && id < static_cast<int>(automaton.states.size()) && automaton.states[id].isAccepting)
            accepting.push_back(id);
    }
    return accepting;
}

}   // namespace

std::string ExplanationBuilder::nameList(const std::vector<std::string>& list)
{
    std::string text;
    for (size_t i = 0; i < list.size(); ++i) {
        if (i > 0)
            text += i + 1 == list.size() ? " and " : ", ";
        text += list[i];
    }
    return text;
}

std::string ExplanationBuilder::stateSet(const Automaton& automaton, const std::vector<int>& states)
{
    if (states.empty())
        return "∅";
    if (states.size() == 1)
        return name(automaton, states.front());
    std::string text = "{";
    for (size_t i = 0; i < states.size(); ++i)
        text += (i > 0 ? ", " : "") + name(automaton, states[i]);
    return text + "}";
}

std::string ExplanationBuilder::stateSet(const Automaton& automaton, const std::set<int>& states)
{
    return stateSet(automaton, std::vector<int>(states.begin(), states.end()));
}

std::string ExplanationBuilder::forStep(const AlgorithmStep& step, const Automaton& input)
{
    switch (step.detail.kind) {
    case StepKind::Info:
        if (!step.detail.postfix.empty())
            return "We read the postfix form " + step.detail.postfix +
                   " from left to right, building one small machine per symbol and combining them "
                   "at each operator.";
        return step.title + ".";
    case StepKind::ThompsonFragment:
    case StepKind::ThompsonCombine:
    case StepKind::ThompsonResult:
        return thompsonStep(step);
    case StepKind::SubsetStart:
    case StepKind::SubsetMove:
    case StepKind::SubsetNoMove:
    case StepKind::SubsetResult:
        return subsetStep(step, input);
    default:
        return mooreStep(step);
    }
}

std::string ExplanationBuilder::forTraceEntry(const Automaton& automaton, const std::string& word,
                                              const SimulationResult& result, size_t entry)
{
    if (entry >= result.trace.size())
        return "";
    if (entry == 0) {
        if (automaton.kind == AutomatonKind::NFA && result.trace[0].size() > 1)
            return "We start in " + whereText(automaton, result.trace[0]) +
                   ", the ε-closure of the start state.";
        return "We start in " + whereText(automaton, result.trace[0]) + ".";
    }
    const std::string symbol(1, word[entry - 1]);
    return "Reading '" + symbol + "' from " + whereText(automaton, result.trace[entry - 1]) +
           " takes us to " + whereText(automaton, result.trace[entry]) + ".";
}

std::string ExplanationBuilder::verdict(const Automaton& automaton, const std::string& word,
                                        const SimulationResult& result)
{
    if (result.trace.empty())
        return "";
    const std::set<int>& last = result.trace.back();
    const std::string where = whereText(automaton, last);
    const bool isSet = last.size() > 1;

    if (result.stuckAt >= 0) {
        const std::string prefix = word.substr(0, static_cast<size_t>(result.stuckAt));
        const char c = word[static_cast<size_t>(result.stuckAt)];
        std::string text = prefix.empty() ? "At the start we are in " + where + ". "
                                          : "After " + wordText(prefix) + " we are in " + where + ". ";
        text += (isSet ? std::string("No state has") : where + " has no") +
                std::string(isSet ? " a" : "") + " transition on '" + std::string(1, c) +
                "', so the automaton gets stuck.";
        if (!inAlphabet(automaton, c))
            text += " '" + std::string(1, c) + "' isn't in the alphabet " + alphabetText(automaton) + ".";
        return text;
    }

    const std::string after = word.empty() ? "The empty word leaves us in " : "After " + wordText(word) +
                                                                                   (isSet ? " we are in " : " we end in ");
    const std::vector<int> accepting = acceptingIn(automaton, last);
    if (result.accepted) {
        const std::string what = word.empty() ? "the empty word" : "the word";
        if (isSet)
            return after + where + ", which contains the accepting state " +
                   nameList(names(automaton, accepting)) + ", so " + what + " is in the language.";
        return after + where + ", which is accepting, so " + what + " is in the language.";
    }
    if (isSet)
        return after + where + ", which contains no accepting state, so the word is rejected.";
    return after + where + ", which is not accepting, so the word is rejected.";
}
