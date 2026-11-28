// Lexer.cpp
// The lexer: turns the selected DFA into a transition table and cuts the source text into
// tokens with it (longest match, then keyword lookup).
#include "Lexer.h"

#include "LexerDfa.h"

#include <cctype>

namespace {

constexpr int ALPHABET_SIZE = 256;   // the DFA reads bytes

// Walks through the source text while keeping the 1-based line and column of the current
// character. Every character (tabs and '\r' included) counts as one column; '\n' starts a line.
// The text is UTF-8, where a character such as 'é' takes two bytes: the bytes that continue a
// character (10xxxxxx) do not move the column, so columns count characters, not bytes.
class SourceCursor {
public:
    explicit SourceCursor(const std::string& source) : text(source) {}

    bool atEnd() const { return index >= text.size(); }
    std::size_t position() const { return index; }
    int line() const { return currentLine; }
    int column() const { return currentColumn; }

    void advance(std::size_t count)
    {
        for (std::size_t i = 0; i < count && !atEnd(); ++i) {
            const unsigned char byte = static_cast<unsigned char>(text[index]);
            if (byte == '\n') {
                ++currentLine;
                currentColumn = 1;
            } else if ((byte & 0xC0) != 0x80) {
                ++currentColumn;
            }
            ++index;
        }
    }

    // Whitespace only separates tokens, so it is skipped here and never reaches the DFA.
    void skipWhitespace()
    {
        while (!atEnd() && std::isspace(static_cast<unsigned char>(text[index])))
            advance(1);
    }

private:
    const std::string& text;
    std::size_t index = 0;
    int currentLine = 1;
    int currentColumn = 1;
};

// A piece of input the DFA could not turn into a token: how many characters to skip and why.
struct LexicalError {
    std::size_t length = 0;   // 0 = no error
    std::string message;
};

// Number of characters from `start` up to the end of its line ('\n' and a trailing '\r' excluded).
std::size_t lengthToEndOfLine(const std::string& source, std::size_t start)
{
    std::size_t end = source.find('\n', start);
    if (end == std::string::npos)
        end = source.size();
    while (end > start && source[end - 1] == '\r')
        --end;
    return end - start;
}

// "'ab'" or "''" has a closing quote but not exactly one character inside; "'a" has none at all.
LexicalError charLiteralError(const std::string& source, std::size_t start)
{
    const std::size_t lineLength = lengthToEndOfLine(source, start);
    const std::size_t closing = source.find('\'', start + 1);
    if (closing != std::string::npos && closing < start + lineLength)
        return {closing - start + 1, "Invalid character literal (it must hold exactly one character)"};
    return {lineLength, "Unterminated character literal"};
}

LexicalError unexpectedCharacterError(const std::string& source, std::size_t start,
                                      Language language)
{
    const unsigned char c = static_cast<unsigned char>(source[start]);

    // A non-ASCII letter (for example 'é' in UTF-8) is several bytes: report it once.
    if (c >= 0x80) {
        std::size_t length = 1;
        while (start + length < source.size() && static_cast<unsigned char>(source[start + length]) >= 0x80)
            ++length;
        return {length, "Unexpected non-ASCII character"};
    }
    if (!std::isprint(c))
        return {1, "Unexpected character (code " + std::to_string(c) + ")"};

    std::string message = "Unexpected character '" + std::string(1, static_cast<char>(c)) + "'";
    if (language == Language::Python) {
        if (c == '&')
            message += " (Python writes 'and')";
        else if (c == '|')
            message += " (Python writes 'or')";
        else if (c == '!')
            message += " (Python writes 'not')";
        else if (c == '{' || c == '}' || c == ';')
            message += " (Python blocks are marked by ':' and indentation)";
    } else if (c == '&' || c == '|') {
        message += " (did you mean '" + std::string(2, static_cast<char>(c)) + "'?)";
    } else if (language == Language::CSharp && (c == '$' || c == '@')) {
        message += c == '$' ? " (interpolated strings are not part of C#: join with +)"
                            : " (verbatim strings are not part of C#)";
    }
    return {1, message};
}

// Decides whether the input at `start` is a lexical error, given what maximal munch accepted.
// Strings, chars and block comments are checked by their opening characters: if the DFA did
// not reach the matching accepting state, the literal or comment was never closed. (Only when
// the DFA has a move on that first character: an automaton chosen by the user may know
// nothing about strings, and then '"' is just an unexpected character.)
LexicalError findLexicalError(const std::string& source, std::size_t start, bool dfaCanStart,
                              std::size_t matchLength, const std::string& matchedToken,
                              Language language)
{
    const char first = source[start];
    const bool python = language == Language::Python;
    if (!dfaCanStart)
        return unexpectedCharacterError(source, start, language);
    if (first == '"' && matchedToken != "StringLiteral")
        return {lengthToEndOfLine(source, start), "Unterminated string literal"};
    if (first == '\'' && python && matchedToken != "StringLiteral")
        return {lengthToEndOfLine(source, start), "Unterminated string literal"};
    if (first == '\'' && !python && matchedToken != "CharLiteral")
        return charLiteralError(source, start);
    if (!python && source.compare(start, 2, "/*") == 0 && matchedToken != "Comment")
        return {source.size() - start, "Unterminated block comment"};
    if (matchLength == 0)
        return unexpectedCharacterError(source, start, language);
    return {};
}

// The DFA's accepting states are labelled with token class names; map them back to TokenType.
TokenType tokenTypeFromName(const std::string& name)
{
    const TokenType candidates[] = {
        TokenType::Identifier, TokenType::IntLiteral, TokenType::FloatLiteral,
        TokenType::StringLiteral, TokenType::CharLiteral, TokenType::Operator,
        TokenType::Separator, TokenType::Directive,
    };
    for (TokenType type : candidates) {
        if (tokenTypeToString(type) == name)
            return type;
    }
    return TokenType::Error;
}

// A directive runs to the end of the line; trailing blanks and the '\r' of a CRLF file are
// not part of it.
std::string trimRight(std::string text)
{
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r'))
        text.pop_back();
    return text;
}

Token makeToken(const std::string& tokenName, const std::string& lexeme, int line, int column,
                Language language)
{
    Token token;
    token.type = tokenTypeFromName(tokenName);
    token.lexeme = lexeme;
    token.line = line;
    token.column = column;

    // Keyword lookup after the identifier DFA: "int" and "integer" follow the same path through
    // the automaton, only the keyword table tells them apart.
    if (token.type == TokenType::Identifier && isKeyword(language, lexeme))
        token.type = TokenType::Keyword;
    if (token.type == TokenType::Directive)
        token.lexeme = trimRight(lexeme);
    return token;
}

} // namespace

std::string Lexer::whyUnusable(const Automaton& dfa)
{
    if (dfa.kind != AutomatonKind::DFA)
        return "it is an NFA, and the lexer needs a DFA (one move per character)";
    if (dfa.states.empty())
        return "it has no states";
    bool namesTokenClass = false;
    for (const State& state : dfa.states) {
        if (!state.isAccepting || state.acceptToken.empty())
            continue;
        if (state.acceptToken != "Comment" && tokenTypeFromName(state.acceptToken) == TokenType::Error)
            return "state " + state.label + " accepts '" + state.acceptToken +
                   "', which is not a token class";
        namesTokenClass = true;
    }
    if (!namesTokenClass)
        return "none of its accepting states says which token it recognises (for example "
               "Identifier); give the token class when you insert it";
    return "";
}

Lexer::Lexer(const Automaton& dfa, Language sourceLanguage)
    : transitionTable(dfa.states.size(), std::vector<int>(ALPHABET_SIZE, -1)),
      acceptTokens(dfa.states.size()),
      startState(dfa.startState),
      language(sourceLanguage)
{
    // Expand each symbol class ("letter", "other(*)", ...) into the concrete bytes it matches.
    const int stateCount = static_cast<int>(dfa.states.size());
    for (const Transition& t : dfa.transitions) {
        if (t.from < 0 || t.from >= stateCount || t.to < 0 || t.to >= stateCount)
            continue;
        for (int code = 0; code < ALPHABET_SIZE; ++code) {
            if (symbolMatches(t.symbol, static_cast<char>(code)))
                transitionTable[t.from][code] = t.to;
        }
    }
    for (const State& state : dfa.states) {
        if (state.isAccepting && state.id >= 0 && state.id < stateCount)
            acceptTokens[state.id] = state.acceptToken;
    }
}

int Lexer::nextState(int state, char c) const
{
    if (state < 0 || state >= static_cast<int>(transitionTable.size()))
        return -1;
    return transitionTable[state][static_cast<unsigned char>(c)];
}

// Maximal munch: follow the DFA as far as the input allows and remember the last time it was
// in an accepting state. That last accepting position is where the longest token ends.
Lexer::Match Lexer::longestMatch(const std::string& source, std::size_t start) const
{
    Match match;
    int state = startState;
    for (std::size_t pos = start; pos < source.size(); ++pos) {
        state = nextState(state, source[pos]);
        if (state < 0)
            break;
        if (!acceptTokens[state].empty()) {
            match.length = pos - start + 1;
            match.acceptState = state;
        }
    }
    return match;
}

std::vector<Token> Lexer::tokenize(const std::string& source, std::vector<Diagnostic>& diagnostics) const
{
    std::vector<Token> tokens;
    SourceCursor cursor(source);

    for (cursor.skipWhitespace(); !cursor.atEnd(); cursor.skipWhitespace()) {
        const std::size_t start = cursor.position();
        const int line = cursor.line();
        const int column = cursor.column();
        const Match match = longestMatch(source, start);
        const std::string matchedToken = match.length > 0 ? acceptTokens[match.acceptState] : "";

        // On an error, report it, skip the bad characters and carry on with the rest of the file.
        const bool dfaCanStart = nextState(startState, source[start]) >= 0;
        const LexicalError error = findLexicalError(source, start, dfaCanStart, match.length,
                                                    matchedToken, language);
        if (error.length > 0) {
            tokens.push_back({TokenType::Error, source.substr(start, error.length), line, column});
            diagnostics.push_back({Stage::Lexical, Severity::Error, line, column, error.message});
            cursor.advance(error.length);
            continue;
        }

        cursor.advance(match.length);
        if (matchedToken != "Comment")   // comments are recognised, then thrown away
            tokens.push_back(makeToken(matchedToken, source.substr(start, match.length), line,
                                       column, language));
    }

    tokens.push_back({TokenType::EndOfInput, "", cursor.line(), cursor.column()});
    return tokens;
}
