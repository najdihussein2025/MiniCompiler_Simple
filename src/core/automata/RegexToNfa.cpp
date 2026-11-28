// RegexToNfa.cpp
// Thompson's construction (Ch. 2, slides 58–65): the regex is put in postfix form, then read
// with a stack of small NFAs, one per sub-expression, joined by ε-moves.
#include "RegexToNfa.h"

#include <algorithm>

#include <cctype>
#include <vector>

namespace {

// The regex is first split into tokens. A token is one literal character, the empty-string
// marker "\e", or one operator character. We keep the position for error messages.
struct RegexToken {
    std::string text;
    int position = 0;    // 1-based column in the original regex
};

const std::string EMPTY_STRING_TOKEN = "\\e";
const std::string CONCAT = ".";            // explicit concatenation, invisible in the input

bool isOperand(const std::string& token)
{
    if (token == EMPTY_STRING_TOKEN)
        return true;
    return token.size() == 1 && std::isalnum(static_cast<unsigned char>(token[0]));
}

bool isPostfixOperator(const std::string& token)
{
    return token == "*" || token == "+" || token == "?";
}

std::string positionText(int position)
{
    return " at position " + std::to_string(position);
}

bool tokenizeRegex(const std::string& regex, std::vector<RegexToken>& tokens, std::string& error)
{
    for (size_t i = 0; i < regex.size(); ++i) {
        const char c = regex[i];
        const int position = static_cast<int>(i) + 1;
        if (c == ' ')
            continue;                                   // spaces are allowed for readability
        if (c == '\\') {
            if (i + 1 < regex.size() && regex[i + 1] == 'e') {
                tokens.push_back({EMPTY_STRING_TOKEN, position});
                ++i;
                continue;
            }
            error = "Only \\e (the empty string) may follow a backslash" + positionText(position);
            return false;
        }
        const std::string text(1, c);
        if (!isOperand(text) && !isPostfixOperator(text) && c != '|' && c != '(' && c != ')') {
            error = "Unsupported character '" + text + "'" + positionText(position);
            return false;
        }
        tokens.push_back({text, position});
    }
    return true;
}

// Checks the shape of the expression with one left-to-right scan. `afterOperand` is true when
// the previous token closes a complete sub-expression (a literal, ')' or a postfix operator):
// only then may '|', ')' or '*', '+', '?' appear.
bool checkRegexSyntax(const std::vector<RegexToken>& tokens, std::string& error)
{
    if (tokens.empty()) {
        error = "The regular expression is empty (write \\e for the empty string)";
        return false;
    }
    int depth = 0;
    bool afterOperand = false;
    for (const RegexToken& token : tokens) {
        const std::string& t = token.text;
        if (isOperand(t)) {
            afterOperand = true;
        } else if (t == "(") {
            ++depth;
            afterOperand = false;
        } else if (t == ")") {
            if (depth == 0) {
                error = "Unbalanced parentheses: ')'" + positionText(token.position) + " has no matching '('";
                return false;
            }
            if (!afterOperand) {
                error = "Empty group or empty alternative before ')'" + positionText(token.position);
                return false;
            }
            --depth;
        } else if (t == "|") {
            if (!afterOperand) {
                error = "Empty alternative before '|'" + positionText(token.position);
                return false;
            }
            afterOperand = false;
        } else if (!afterOperand) {
            error = "Operator '" + t + "'" + positionText(token.position) + " has nothing to apply to";
            return false;
        }
    }
    if (depth > 0) {
        error = "Unbalanced parentheses: missing ')'";
        return false;
    }
    if (!afterOperand) {
        error = "Empty alternative at the end of the expression";
        return false;
    }
    return true;
}

// Concatenation is implicit in "ab", so we make it visible: "a.b". A '.' goes between two
// tokens when the left one ends a sub-expression and the right one starts a new one.
std::vector<std::string> insertConcatenation(const std::vector<RegexToken>& tokens)
{
    std::vector<std::string> result;
    for (size_t i = 0; i < tokens.size(); ++i) {
        const std::string& current = tokens[i].text;
        result.push_back(current);
        if (i + 1 == tokens.size())
            break;
        const std::string& next = tokens[i + 1].text;
        const bool leftEnds = isOperand(current) || current == ")" || isPostfixOperator(current);
        const bool rightStarts = isOperand(next) || next == "(";
        if (leftEnds && rightStarts)
            result.push_back(CONCAT);
    }
    return result;
}

int precedence(const std::string& op)
{
    if (op == "|")
        return 1;
    if (op == CONCAT)
        return 2;
    return 0;                                           // '(' on the stack
}

// Dijkstra's shunting-yard algorithm. Postfix operators (*, +, ?) bind tighter than anything
// else and already follow their operand, so they go straight to the output.
std::string shuntingYard(const std::vector<std::string>& tokens)
{
    std::string output;
    std::vector<std::string> operators;
    for (const std::string& token : tokens) {
        if (isOperand(token) || isPostfixOperator(token)) {
            output += token;
        } else if (token == "(") {
            operators.push_back(token);
        } else if (token == ")") {
            while (operators.back() != "(") {
                output += operators.back();
                operators.pop_back();
            }
            operators.pop_back();
        } else {
            // Binary operator: first output the waiting operators that bind at least as tightly
            // (left associativity).
            while (!operators.empty() && precedence(operators.back()) >= precedence(token)) {
                output += operators.back();
                operators.pop_back();
            }
            operators.push_back(token);
        }
    }
    while (!operators.empty()) {
        output += operators.back();
        operators.pop_back();
    }
    return output;
}

// Splits a postfix string back into tokens ("\e" is the only two-character token).
std::vector<std::string> splitPostfix(const std::string& postfix)
{
    std::vector<std::string> tokens;
    for (size_t i = 0; i < postfix.size(); ++i) {
        if (postfix[i] == '\\' && i + 1 < postfix.size()) {
            tokens.push_back(postfix.substr(i, 2));
            ++i;
        } else {
            tokens.push_back(std::string(1, postfix[i]));
        }
    }
    return tokens;
}

// A piece of NFA under construction. Thompson's machines always have exactly one start and
// one accept state, which is what makes them easy to plug together.
struct Fragment {
    int start = 0;
    int accept = 0;
    std::vector<int> states;   // every state of this machine (for the step records)
};

std::vector<int> joined(const std::vector<int>& a, const std::vector<int>& b)
{
    std::vector<int> all = a;
    all.insert(all.end(), b.begin(), b.end());
    return all;
}

// Evaluates the postfix regex with a stack of fragments, exactly like evaluating an
// arithmetic expression in postfix: operands push, operators pop their arguments and push
// the combined machine.
class ThompsonBuilder {
public:
    // `finalNumber` (optional): the number each state will have in the finished NFA, by order
    // of creation. With it, states are named by that number from the start ("q0" = start).
    explicit ThompsonBuilder(std::vector<AlgorithmStep>& stepLog,
                             const std::vector<int>* finalNumber = nullptr)
        : steps(stepLog), finalNumber(finalNumber)
    {
        nfa.kind = AutomatonKind::NFA;
    }

    bool apply(const std::string& token);
    Automaton finish(const std::string& automatonName);
    void recordStep(const std::string& title, const std::string& explanation,
                    const std::vector<int>& highlighted, StepDetail detail = StepDetail());

private:
    // The transitions added since nfa.transitions had `mark` elements.
    std::vector<Transition> addedSince(size_t mark) const
    {
        return std::vector<Transition>(nfa.transitions.begin() + static_cast<std::ptrdiff_t>(mark),
                                       nfa.transitions.end());
    }
    StepDetail combineDetail(const std::string& operation, size_t mark,
                             std::vector<std::vector<int>> operands,
                             const std::vector<int>& newStates) const;

    int newState()
    {
        const size_t created = nfa.states.size();
        const int number = finalNumber && created < finalNumber->size() ? (*finalNumber)[created]
                                                                        : static_cast<int>(created);
        return nfa.addState("q" + std::to_string(number));
    }
    std::string name(int stateId) const { return nfa.states[stateId].label; }
    Fragment pop();
    Automaton snapshot() const;

    void buildLiteral(const std::string& symbol);
    void buildConcatenation();
    void buildUnion();
    void buildStar();
    void buildPlus();
    void buildOptional();

    Automaton nfa;
    std::vector<Fragment> stack;
    std::vector<AlgorithmStep>& steps;
    const std::vector<int>* finalNumber;
};

// Thompson numbers states in the order it creates them, so the start state of the finished
// NFA (the start of the outermost machine) would get a high number (q6 for (a|b)*abb). The
// course draws the start as q0: number the states breadth-first from the start state instead,
// following the arrows in order. Returns the new number of every state (index = creation order).
std::vector<int> numberFromStart(const Automaton& nfa)
{
    const int count = static_cast<int>(nfa.states.size());
    std::vector<int> number(count, -1);
    std::vector<int> queue{nfa.startState};
    number[nfa.startState] = 0;
    int next = 1;
    for (size_t i = 0; i < queue.size(); ++i) {
        for (const Transition& t : nfa.transitions) {
            if (t.from == queue[i] && number[t.to] < 0) {
                number[t.to] = next++;
                queue.push_back(t.to);
            }
        }
    }
    for (int& n : number) {
        if (n < 0)
            n = next++;   // unreachable (does not happen with Thompson), kept in creation order
    }
    return number;
}

// The same automaton with state ids equal to their numbers (q0 has id 0, and so on), arrows
// listed by their source state.
Automaton renumbered(const Automaton& nfa, const std::vector<int>& number)
{
    Automaton out = nfa;
    for (size_t old = 0; old < nfa.states.size(); ++old) {
        State state = nfa.states[old];
        state.id = number[old];
        out.states[number[old]] = state;
    }
    out.transitions.clear();
    for (const Transition& t : nfa.transitions)
        out.transitions.push_back({number[t.from], t.symbol, number[t.to]});
    std::stable_sort(out.transitions.begin(), out.transitions.end(),
                     [](const Transition& a, const Transition& b) { return a.from < b.from; });
    out.startState = number[nfa.startState];
    return out;
}

bool ThompsonBuilder::apply(const std::string& token)
{
    const size_t needed = isOperand(token) ? 0 : (isPostfixOperator(token) ? 1 : 2);
    if (stack.size() < needed)
        return false;                                   // malformed postfix

    if (token == EMPTY_STRING_TOKEN)
        buildLiteral(EPSILON);
    else if (isOperand(token))
        buildLiteral(token);
    else if (token == CONCAT)
        buildConcatenation();
    else if (token == "|")
        buildUnion();
    else if (token == "*")
        buildStar();
    else if (token == "+")
        buildPlus();
    else if (token == "?")
        buildOptional();
    else
        return false;
    return true;
}

Fragment ThompsonBuilder::pop()
{
    const Fragment top = stack.back();
    stack.pop_back();
    return top;
}

// While building, every fragment still on the stack is drawn with its own accept state and
// the newest fragment gets the start arrow. Unconnected pieces simply float side by side.
Automaton ThompsonBuilder::snapshot() const
{
    Automaton picture = nfa;
    for (const Fragment& fragment : stack)
        picture.states[fragment.accept].isAccepting = true;
    if (!stack.empty())
        picture.startState = stack.back().start;
    return picture;
}

void ThompsonBuilder::recordStep(const std::string& title, const std::string& explanation,
                                 const std::vector<int>& highlighted, StepDetail detail)
{
    AlgorithmStep step;
    step.title = title;
    step.explanation = explanation;
    step.snapshot = snapshot();
    step.highlighted = highlighted;
    step.detail = std::move(detail);
    steps.push_back(step);
}

// The facts of an operator step: the machines it combined and what it added. The machine it
// pushed is the top of the stack.
StepDetail ThompsonBuilder::combineDetail(const std::string& operation, size_t mark,
                                          std::vector<std::vector<int>> operands,
                                          const std::vector<int>& newStates) const
{
    StepDetail detail;
    detail.kind = StepKind::ThompsonCombine;
    detail.operation = operation;
    detail.operands = std::move(operands);
    detail.newStates = newStates;
    detail.newTransitions = addedSince(mark);
    detail.fragmentStart = stack.back().start;
    detail.fragmentAccept = stack.back().accept;
    return detail;
}

void ThompsonBuilder::buildLiteral(const std::string& symbol)
{
    const size_t mark = nfa.transitions.size();
    const int start = newState();
    const int accept = newState();
    nfa.addTransition(start, symbol, accept);
    stack.push_back({start, accept, {start, accept}});

    const bool empty = symbol == EPSILON;
    StepDetail detail;
    detail.kind = StepKind::ThompsonFragment;
    detail.operation = empty ? "empty" : "literal";
    detail.symbol = symbol;
    detail.newStates = {start, accept};
    detail.newTransitions = addedSince(mark);
    detail.fragmentStart = start;
    detail.fragmentAccept = accept;
    recordStep(empty ? "empty string" : "literal '" + symbol + "'",
               std::string(empty ? "Empty string ε" : "Literal '" + symbol + "'") +
                   ": two new states " + name(start) + " → " + name(accept) + " joined by one " +
                   (empty ? "ε" : "'" + symbol + "'") + "-edge.",
               {start, accept}, detail);
}

void ThompsonBuilder::buildConcatenation()
{
    const Fragment second = pop();
    const Fragment first = pop();
    const size_t mark = nfa.transitions.size();
    nfa.addTransition(first.accept, EPSILON, second.start);
    stack.push_back({first.start, second.accept, joined(first.states, second.states)});

    recordStep("concatenation",
               "Concatenation: ε-move from " + name(first.accept) + " (end of the first machine) to " +
                   name(second.start) + " (start of the second). The result runs from " +
                   name(first.start) + " to " + name(second.accept) + ".",
               {first.accept, second.start},
               combineDetail("concatenation", mark, {first.states, second.states}, {}));
}

void ThompsonBuilder::buildUnion()
{
    const Fragment right = pop();
    const Fragment left = pop();
    const size_t mark = nfa.transitions.size();
    const int start = newState();
    const int accept = newState();
    nfa.addTransition(start, EPSILON, left.start);
    nfa.addTransition(start, EPSILON, right.start);
    nfa.addTransition(left.accept, EPSILON, accept);
    nfa.addTransition(right.accept, EPSILON, accept);
    stack.push_back({start, accept, joined(joined(left.states, right.states), {start, accept})});

    recordStep("union",
               "Union: new start " + name(start) + " with ε-moves into both machines (" +
                   name(left.start) + " and " + name(right.start) + "); their ends " +
                   name(left.accept) + " and " + name(right.accept) + " lead by ε to the new accept " +
                   name(accept) + ".",
               {start, accept}, combineDetail("union", mark, {left.states, right.states}, {start, accept}));
}

void ThompsonBuilder::buildStar()
{
    const Fragment inner = pop();
    const size_t mark = nfa.transitions.size();
    const int start = newState();
    const int accept = newState();
    nfa.addTransition(start, EPSILON, inner.start);
    nfa.addTransition(start, EPSILON, accept);          // zero repetitions
    nfa.addTransition(inner.accept, EPSILON, inner.start);   // repeat again
    nfa.addTransition(inner.accept, EPSILON, accept);
    stack.push_back({start, accept, joined(inner.states, {start, accept})});

    recordStep("star",
               "Star: new start " + name(start) + " and accept " + name(accept) + ". The ε-move " +
                   name(start) + " → " + name(accept) + " skips the machine (zero times), the ε-move " +
                   name(inner.accept) + " → " + name(inner.start) + " repeats it.",
               {start, accept}, combineDetail("star", mark, {inner.states}, {start, accept}));
}

void ThompsonBuilder::buildPlus()
{
    const Fragment inner = pop();
    const size_t mark = nfa.transitions.size();
    const int start = newState();
    const int accept = newState();
    nfa.addTransition(start, EPSILON, inner.start);
    nfa.addTransition(inner.accept, EPSILON, inner.start);
    nfa.addTransition(inner.accept, EPSILON, accept);
    stack.push_back({start, accept, joined(inner.states, {start, accept})});

    recordStep("one or more",
               "Plus: like star but without the skip edge, so the machine runs at least once. " +
                   std::string("New start ") + name(start) + ", new accept " + name(accept) +
                   ", loop back " + name(inner.accept) + " → " + name(inner.start) + ".",
               {start, accept}, combineDetail("plus", mark, {inner.states}, {start, accept}));
}

void ThompsonBuilder::buildOptional()
{
    const Fragment inner = pop();
    const size_t mark = nfa.transitions.size();
    const int start = newState();
    const int accept = newState();
    nfa.addTransition(start, EPSILON, inner.start);
    nfa.addTransition(start, EPSILON, accept);
    nfa.addTransition(inner.accept, EPSILON, accept);
    stack.push_back({start, accept, joined(inner.states, {start, accept})});

    recordStep("optional",
               "Optional: new start " + name(start) + " either enters the machine or jumps by ε " +
                   "straight to the new accept " + name(accept) + ".",
               {start, accept}, combineDetail("optional", mark, {inner.states}, {start, accept}));
}

// The single fragment left on the stack is the whole regex: its start and accept states
// become the start and the only accept state of the final NFA.
Automaton ThompsonBuilder::finish(const std::string& automatonName)
{
    const Fragment whole = stack.back();
    nfa.name = automatonName;
    nfa.startState = whole.start;
    nfa.states[whole.accept].isAccepting = true;

    recordStep("result",
               "Done: the NFA has " + std::to_string(nfa.states.size()) + " states and " +
                   std::to_string(nfa.transitions.size()) + " transitions. Start " + name(whole.start) +
                   ", single accept state " + name(whole.accept) + ".",
               {whole.start, whole.accept}, [&] {
                   StepDetail detail;
                   detail.kind = StepKind::ThompsonResult;
                   detail.fragmentStart = whole.start;
                   detail.fragmentAccept = whole.accept;
                   return detail;
               }());
    return nfa;
}

}  // namespace

std::string RegexToNfa::toPostfix(const std::string& regex, std::string* error)
{
    std::vector<RegexToken> tokens;
    std::string problem;
    if (!tokenizeRegex(regex, tokens, problem) || !checkRegexSyntax(tokens, problem)) {
        if (error)
            *error = problem;
        return "";
    }
    if (error)
        error->clear();
    return shuntingYard(insertConcatenation(tokens));
}

std::string RegexToNfa::withConcatenation(const std::string& regex, std::string* error)
{
    std::vector<RegexToken> tokens;
    std::string problem;
    if (!tokenizeRegex(regex, tokens, problem) || !checkRegexSyntax(tokens, problem)) {
        if (error)
            *error = problem;
        return "";
    }
    if (error)
        error->clear();
    std::string text;
    for (const std::string& token : insertConcatenation(tokens))
        text += token;
    return text;
}

AlgorithmResult RegexToNfa::build(const std::string& regex)
{
    AlgorithmResult result;
    if (regex.size() > MAX_LENGTH) {
        result.error = "The regular expression is too long (at most " +
                       std::to_string(MAX_LENGTH) + " characters)";
        return result;
    }
    const std::string postfix = toPostfix(regex, &result.error);
    if (!result.ok())
        return result;

    // Builds the NFA, naming states with `numbering` (none: creation order).
    const auto construct = [&](std::vector<AlgorithmStep>& steps, const std::vector<int>* numbering,
                               Automaton& nfa) {
        ThompsonBuilder builder(steps, numbering);
        builder.recordStep("postfix",
                           "Postfix form: " + postfix + "  ('.' marks concatenation). We read it left to "
                           "right with a stack of small NFAs: a literal pushes a machine, an operator pops "
                           "its operands and pushes the combined machine.",
                           {}, [&] {
                               StepDetail detail;
                               detail.postfix = postfix;
                               return detail;
                           }());
        for (const std::string& token : splitPostfix(postfix)) {
            if (!builder.apply(token)) {
                result.error = "Internal error: malformed postfix expression " + postfix;
                return false;
            }
        }
        nfa = builder.finish("NFA for " + regex);
        return true;
    };

    // First pass: find the final numbering (start state = q0). Second pass: the same
    // construction, with every state named by its final number from the moment it is created,
    // so the steps, their explanations and the finished NFA all use the same names.
    std::vector<AlgorithmStep> firstSteps;
    Automaton first;
    if (!construct(firstSteps, nullptr, first))
        return result;
    const std::vector<int> number = numberFromStart(first);
    Automaton built;
    if (!construct(result.steps, &number, built))
        return result;

    // The finished NFA gets ids equal to its numbers; so does the "result" step that shows it.
    result.automaton = renumbered(built, number);
    AlgorithmStep& last = result.steps.back();
    last.snapshot = result.automaton;
    for (int& id : last.highlighted)
        id = number[id];
    last.detail.fragmentStart = number[last.detail.fragmentStart];
    last.detail.fragmentAccept = number[last.detail.fragmentAccept];
    return result;
}
