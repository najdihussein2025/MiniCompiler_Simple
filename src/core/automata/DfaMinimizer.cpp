// DfaMinimizer.cpp
// DFA minimisation by partition refinement (Ch. 2, slides 100–107): start from the groups
// {accepting} and {non-accepting}, keep splitting a group while its states behave differently.
#include "DfaMinimizer.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <queue>

namespace {

const int NO_STATE = -1;

// Working copy of the DFA used by the algorithm: only the reachable states, renumbered
// 0..n-1 in breadth-first order (so the start state is 0), with the transition function as a
// table next[state][symbol index].
struct DfaTable {
    std::vector<std::string> names;          // "D3": the id in the input DFA, so texts match its tab
    std::vector<bool> accepting;
    std::vector<std::string> tokens;         // acceptToken (only used by the lexer DFA)
    std::vector<std::string> symbols;
    std::vector<std::vector<int>> next;      // NO_STATE where the input DFA had no move
    int deadState = NO_STATE;                // set when we had to add one
};

std::string originalName(int id)
{
    return "D" + std::to_string(id);
}

// States reachable from the start, in breadth-first order.
std::vector<int> reachableStates(const Automaton& dfa)
{
    std::vector<bool> seen(dfa.states.size(), false);
    std::vector<int> order;
    std::queue<int> toVisit;
    toVisit.push(dfa.startState);
    seen[dfa.startState] = true;
    while (!toVisit.empty()) {
        const int current = toVisit.front();
        toVisit.pop();
        order.push_back(current);
        for (const Transition& t : dfa.transitionsFrom(current)) {
            if (!seen[t.to]) {
                seen[t.to] = true;
                toVisit.push(t.to);
            }
        }
    }
    return order;
}

int symbolIndex(const std::vector<std::string>& symbols, const std::string& symbol)
{
    for (size_t i = 0; i < symbols.size(); ++i) {
        if (symbols[i] == symbol)
            return static_cast<int>(i);
    }
    return NO_STATE;
}

// Fills the table from the reachable part of the DFA. Fails if the automaton is not
// deterministic (ε-moves, or two different moves on the same symbol).
bool buildTable(const Automaton& dfa, const std::vector<int>& reachable, DfaTable& table,
                std::string& error)
{
    std::map<int, int> workingIdOf;
    for (int original : reachable) {
        workingIdOf[original] = static_cast<int>(table.names.size());
        table.names.push_back(originalName(original));
        table.accepting.push_back(dfa.states[original].isAccepting);
        table.tokens.push_back(dfa.states[original].acceptToken);
    }
    const std::set<std::string> alphabet = dfa.alphabet();
    table.symbols.assign(alphabet.begin(), alphabet.end());
    table.next.assign(reachable.size(), std::vector<int>(table.symbols.size(), NO_STATE));

    for (const Transition& t : dfa.transitions) {
        if (t.symbol == EPSILON) {
            error = "This automaton has ε-moves, so it is not a DFA. Convert it with subset construction first.";
            return false;
        }
        if (!workingIdOf.count(t.from))
            continue;                                   // unreachable, already removed
        int& cell = table.next[workingIdOf[t.from]][symbolIndex(table.symbols, t.symbol)];
        if (cell != NO_STATE && cell != workingIdOf[t.to]) {
            error = "Not deterministic: " + originalName(t.from) + " has two moves on '" + t.symbol + "'.";
            return false;
        }
        cell = workingIdOf[t.to];
    }
    return true;
}

// Moore's algorithm compares the successors of every state on every symbol, so the DFA must
// be complete. Missing moves go to a new non-accepting "dead" state that loops on itself.
bool addDeadStateIfNeeded(DfaTable& table)
{
    bool complete = true;
    for (const std::vector<int>& row : table.next) {
        for (int target : row)
            complete = complete && target != NO_STATE;
    }
    if (complete)
        return false;

    table.deadState = static_cast<int>(table.names.size());
    table.names.push_back("∅");
    table.accepting.push_back(false);
    table.tokens.push_back("");
    table.next.push_back(std::vector<int>(table.symbols.size(), table.deadState));
    for (std::vector<int>& row : table.next) {
        for (int& target : row) {
            if (target == NO_STATE)
                target = table.deadState;
        }
    }
    return true;
}

Automaton tableToAutomaton(const DfaTable& table)
{
    Automaton picture;
    picture.kind = AutomatonKind::DFA;
    for (size_t s = 0; s < table.names.size(); ++s)
        picture.addState(table.names[s], table.accepting[s], table.tokens[s]);
    for (size_t s = 0; s < table.next.size(); ++s) {
        for (size_t a = 0; a < table.symbols.size(); ++a) {
            if (table.next[s][a] != NO_STATE)
                picture.addTransition(static_cast<int>(s), table.symbols[a], table.next[s][a]);
        }
    }
    return picture;
}

// Gives each distinct key a group number, in order of first appearance. States with equal
// keys end up in the same group. Used for the first partition and for every refinement round.
std::vector<int> numberGroups(const std::vector<std::string>& keys)
{
    std::map<std::string, int> groupOfKey;
    std::vector<int> groupOf;
    for (const std::string& key : keys) {
        if (!groupOfKey.count(key)) {
            const int newGroup = static_cast<int>(groupOfKey.size());
            groupOfKey[key] = newGroup;
        }
        groupOf.push_back(groupOfKey[key]);
    }
    return groupOf;
}

// Round 0: accepting versus non-accepting. (Accepting states that recognise different
// tokens in the lexer DFA must also stay apart.)
std::vector<int> initialPartition(const DfaTable& table)
{
    std::vector<std::string> keys;
    for (size_t s = 0; s < table.names.size(); ++s)
        keys.push_back(table.accepting[s] ? "accept " + table.tokens[s] : "");
    return numberGroups(keys);
}

// One round of refinement: two states stay together only if they are in the same group now
// AND, for every symbol, their successors are in the same group. The "signature" of a state
// is exactly that list of groups, e.g. "1|0|2"; equal signatures = same new group.
std::vector<int> refinePartition(const DfaTable& table, const std::vector<int>& groupOf)
{
    std::vector<std::string> signatures;
    for (size_t s = 0; s < table.names.size(); ++s) {
        std::string signature = std::to_string(groupOf[s]);
        for (int target : table.next[s])
            signature += "|" + std::to_string(groupOf[target]);
        signatures.push_back(signature);
    }
    return numberGroups(signatures);
}

int groupCount(const std::vector<int>& groupOf)
{
    int count = 0;
    for (int group : groupOf)
        count = std::max(count, group + 1);
    return count;
}

std::vector<std::vector<int>> groupMembers(const std::vector<int>& groupOf)
{
    std::vector<std::vector<int>> members(groupCount(groupOf));
    for (size_t s = 0; s < groupOf.size(); ++s)
        members[groupOf[s]].push_back(static_cast<int>(s));
    return members;
}

std::string groupText(const DfaTable& table, const std::vector<int>& members)
{
    std::string text = "{";
    for (size_t i = 0; i < members.size(); ++i)
        text += (i > 0 ? "," : "") + table.names[members[i]];
    return text + "}";
}

std::string partitionText(const DfaTable& table, const std::vector<int>& groupOf)
{
    std::string text;
    for (const std::vector<int>& members : groupMembers(groupOf))
        text += (text.empty() ? "" : " ") + groupText(table, members);
    return text;
}

// A symbol on which states a and b lead into different groups of the old partition.
std::string distinguishingSymbol(const DfaTable& table, const std::vector<int>& oldGroupOf, int a, int b)
{
    for (size_t i = 0; i < table.symbols.size(); ++i) {
        if (oldGroupOf[table.next[a][i]] != oldGroupOf[table.next[b][i]])
            return table.symbols[i];
    }
    return "?";
}

// Explains which old groups were split in this round and collects their states to highlight.
std::string describeSplits(const DfaTable& table, const std::vector<int>& oldGroupOf,
                           const std::vector<int>& newGroupOf, std::vector<int>& highlighted,
                           std::vector<GroupSplit>& splits)
{
    std::string text;
    for (const std::vector<int>& oldGroup : groupMembers(oldGroupOf)) {
        std::map<int, std::vector<int>> pieces;           // new group -> its members
        for (int s : oldGroup)
            pieces[newGroupOf[s]].push_back(s);
        if (pieces.size() < 2)
            continue;

        text += " " + groupText(table, oldGroup) + " splits into";
        for (const auto& piece : pieces)
            text += " " + groupText(table, piece.second);
        const int first = pieces.begin()->second.front();
        const int other = std::next(pieces.begin())->second.front();
        const std::string symbol = distinguishingSymbol(table, oldGroupOf, first, other);
        text += " because on '" + symbol + "' " + table.names[first] + " and " + table.names[other] +
                " go to different groups.";
        highlighted.insert(highlighted.end(), oldGroup.begin(), oldGroup.end());

        GroupSplit split;
        split.group = oldGroup;
        for (const auto& piece : pieces)
            split.pieces.push_back(piece.second);
        split.symbol = symbol;
        split.witnessA = first;
        split.witnessB = other;
        splits.push_back(split);
    }
    return text;
}

void recordStep(std::vector<AlgorithmStep>& steps, const std::string& title, const std::string& explanation,
                const Automaton& snapshot, const std::vector<int>& highlighted,
                const std::vector<int>& groupOf, StepDetail detail)
{
    AlgorithmStep step;
    step.title = title;
    step.groupOf = groupOf;
    step.detail = std::move(detail);
    step.explanation = explanation;
    step.snapshot = snapshot;
    step.highlighted = highlighted;
    steps.push_back(step);
}

// Moore's algorithm: refine until a round splits nothing. Returns the final partition.
std::vector<int> refineUntilStable(const DfaTable& table, std::vector<AlgorithmStep>& steps)
{
    const Automaton picture = tableToAutomaton(table);
    std::vector<int> groupOf = initialPartition(table);
    StepDetail first;
    first.kind = StepKind::MooreRound;
    first.round = 0;
    recordStep(steps, "round 0",
               "Round 0: split the states into accepting and non-accepting: " +
                   partitionText(table, groupOf) + ".", picture, {}, groupOf, first);

    for (int round = 1;; ++round) {
        const std::vector<int> refined = refinePartition(table, groupOf);
        std::vector<int> highlighted;
        StepDetail detail;
        detail.round = round;
        detail.previousGroupOf = groupOf;
        const std::string splits = describeSplits(table, groupOf, refined, highlighted, detail.splits);
        const std::string roundName = "Round " + std::to_string(round);
        if (highlighted.empty()) {
            detail.kind = StepKind::MooreStable;
            recordStep(steps, "round " + std::to_string(round),
                       roundName + ": no group splits, the partition " + partitionText(table, groupOf) +
                           " is stable. Each group becomes one state of the minimal DFA.",
                       picture, {}, groupOf, detail);
            return groupOf;
        }
        detail.kind = StepKind::MooreRound;
        recordStep(steps, "round " + std::to_string(round),
                   roundName + ": " + partitionText(table, refined) + "." + splits, picture, highlighted,
                   refined, detail);
        groupOf = refined;
    }
}

// The group of the dead state we added is dropped again (unless it holds the start state,
// i.e. the language is empty), so the minimal DFA stays partial like the input.
int droppedGroup(const DfaTable& table, const std::vector<int>& groupOf)
{
    if (table.deadState == NO_STATE || groupOf[table.deadState] == groupOf[0])
        return NO_STATE;
    return groupOf[table.deadState];
}

// Quotient automaton: one state per group, the move of a group is the move of any member.
Automaton buildMinimalDfa(const DfaTable& table, const std::vector<int>& groupOf)
{
    const std::vector<std::vector<int>> members = groupMembers(groupOf);
    const int dropped = droppedGroup(table, groupOf);

    Automaton minimal;
    minimal.kind = AutomatonKind::DFA;
    std::vector<int> newIdOf(members.size(), NO_STATE);
    for (size_t g = 0; g < members.size(); ++g) {
        if (static_cast<int>(g) == dropped)
            continue;
        const int representative = members[g].front();
        // A group of one state keeps its name ("D1"); a merged group lists its states ("{D0,D2}").
        const std::string name = members[g].size() == 1 ? table.names[members[g].front()]
                                                         : groupText(table, members[g]);
        newIdOf[g] = minimal.addState(name, table.accepting[representative],
                                      table.tokens[representative]);
    }
    for (size_t g = 0; g < members.size(); ++g) {
        if (newIdOf[g] == NO_STATE)
            continue;
        for (size_t a = 0; a < table.symbols.size(); ++a) {
            const int target = newIdOf[groupOf[table.next[members[g].front()][a]]];
            if (target != NO_STATE)
                minimal.addTransition(newIdOf[g], table.symbols[a], target);
        }
    }
    minimal.startState = newIdOf[groupOf[0]];   // state 0 of the table is the start state
    return minimal;
}

// A label with a comma lists several states of the input DFA that were merged into one.
std::vector<int> mergedStates(const Automaton& minimal)
{
    std::vector<int> merged;
    for (const State& state : minimal.states) {
        if (state.label.find(',') != std::string::npos)
            merged.push_back(state.id);
    }
    return merged;
}

std::string unreachableText(const Automaton& dfa, const std::vector<int>& reachable)
{
    std::vector<bool> isReachable(dfa.states.size(), false);
    for (int id : reachable)
        isReachable[id] = true;
    std::string removed;
    for (const State& state : dfa.states) {
        if (!isReachable[state.id])
            removed += (removed.empty() ? "" : ", ") + originalName(state.id);
    }
    if (removed.empty())
        return "Every state is reachable from the start state, nothing to remove.";
    return "Removed the states that can never be reached from the start: " + removed + ".";
}

std::vector<std::string> unreachableNames(const Automaton& dfa, const std::vector<int>& reachable)
{
    std::vector<bool> isReachable(dfa.states.size(), false);
    for (int id : reachable)
        isReachable[id] = true;
    std::vector<std::string> names;
    for (const State& state : dfa.states) {
        if (!isReachable[state.id])
            names.push_back(originalName(state.id));
    }
    return names;
}

// The groups of two or more equivalent states that became one state of the minimal DFA (the
// dead state's group, which is dropped, is not a merge).
StepDetail mergeDetail(const DfaTable& table, const std::vector<int>& groupOf, const Automaton& minimal)
{
    StepDetail detail;
    detail.kind = StepKind::MooreResult;
    const int dropped = droppedGroup(table, groupOf);
    const std::vector<std::vector<int>> members = groupMembers(groupOf);
    for (size_t g = 0; g < members.size(); ++g) {
        if (members[g].size() < 2 || static_cast<int>(g) == dropped)
            continue;
        std::vector<std::string> names;
        for (int s : members[g])
            names.push_back(table.names[s]);
        int into = NO_STATE;
        for (const State& state : minimal.states) {
            if (state.label == groupText(table, members[g]))
                into = state.id;
        }
        detail.mergedGroups.push_back(members[g]);
        detail.mergedNames.push_back(names);
        detail.mergedInto.push_back(into);
    }
    return detail;
}

}  // namespace

AlgorithmResult DfaMinimizer::minimize(const Automaton& dfa)
{
    AlgorithmResult result;
    if (dfa.states.empty()) {
        result.error = "The DFA has no states.";
        return result;
    }

    const std::vector<int> reachable = reachableStates(dfa);
    DfaTable table;
    if (!buildTable(dfa, reachable, table, result.error))
        return result;
    StepDetail removed;
    removed.kind = StepKind::MooreUnreachable;
    removed.removedStates = unreachableNames(dfa, reachable);
    recordStep(result.steps, "unreachable states", unreachableText(dfa, reachable),
               tableToAutomaton(table), {}, {}, removed);

    if (addDeadStateIfNeeded(table)) {
        StepDetail dead;
        dead.kind = StepKind::MooreDeadState;
        dead.deadState = table.deadState;
        recordStep(result.steps, "dead state",
                   "Some moves are missing, so we add a dead state ∅ that receives them and loops on "
                   "every symbol. The comparison of successors now works for every state.",
                   tableToAutomaton(table), {table.deadState}, {}, dead);
    }

    const std::vector<int> groupOf = refineUntilStable(table, result.steps);
    result.automaton = buildMinimalDfa(table, groupOf);
    result.automaton.name = "Minimal " + (dfa.name.empty() ? std::string("DFA") : dfa.name);

    std::string summary = "Minimal DFA: " + std::to_string(result.automaton.states.size()) +
                          " states (the input had " + std::to_string(reachable.size()) +
                          " reachable states). Merged groups are highlighted.";
    if (droppedGroup(table, groupOf) != NO_STATE)
        summary += " The dead state's group is left out again, so the DFA stays partial like the input.";
    recordStep(result.steps, "result", summary, result.automaton, mergedStates(result.automaton), {},
               mergeDetail(table, groupOf, result.automaton));
    return result;
}
