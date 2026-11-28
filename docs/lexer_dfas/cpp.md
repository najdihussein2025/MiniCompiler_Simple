# The C++ lexer DFA

Built by `buildLexerDfa()` in `src/core/lexer/LexerDfa.cpp` and stored in the automaton array under ID 1.

* 30 states, 60 transitions, start state `start`

## States

| # | State | Accepts |
|---|---|---|
| 0 | start |  |
| 1 | id | Identifier |
| 2 | int | IntLiteral |
| 3 | dot |  |
| 4 | float | FloatLiteral |
| 5 | str |  |
| 6 | str\\ |  |
| 7 | string | StringLiteral |
| 8 | chr |  |
| 9 | chr\\ |  |
| 10 | chr1 |  |
| 11 | char | CharLiteral |
| 12 | sep | Separator |
| 13 | op | Operator |
| 14 | = | Operator |
| 15 | ! | Operator |
| 16 | \< | Operator |
| 17 | \> | Operator |
| 18 | + | Operator |
| 19 | - | Operator |
| 20 | \* | Operator |
| 21 | % | Operator |
| 22 | & |  |
| 23 | \| |  |
| 24 | / | Operator |
| 25 | // | Comment |
| 26 | /\* |  |
| 27 | /\*\* |  |
| 28 | \*/ | Comment |
| 29 | dir | Directive |

## Transitions

A symbol written as a word (`letter`, `digit`, ...) is a character class, see docs/lexer_dfa.md; any other symbol is one character.

| From | Symbol | To |
|---|---|---|
| start | `letter` | id |
| id | `letter` | id |
| id | `digit` | id |
| start | `digit` | int |
| int | `digit` | int |
| int | `.` | dot |
| dot | `digit` | float |
| float | `digit` | float |
| start | `"` | str |
| str | `"` | string |
| str | `\` | str\\ |
| str | `other("\n\)` | str |
| str\\ | `other(\n)` | str |
| start | `'` | chr |
| chr | `\` | chr\\ |
| chr | `other('\n\)` | chr1 |
| chr\\ | `other(\n)` | chr1 |
| chr1 | `'` | char |
| start | `(` | sep |
| start | `)` | sep |
| start | `{` | sep |
| start | `}` | sep |
| start | `;` | sep |
| start | `,` | sep |
| start | `=` | = |
| = | `=` | op |
| start | `!` | ! |
| ! | `=` | op |
| start | `<` | \< |
| \< | `=` | op |
| \< | `<` | op |
| start | `>` | \> |
| \> | `=` | op |
| \> | `>` | op |
| start | `+` | + |
| + | `=` | op |
| + | `+` | op |
| start | `-` | - |
| - | `=` | op |
| - | `-` | op |
| start | `*` | \* |
| \* | `=` | op |
| start | `%` | % |
| % | `=` | op |
| start | `&` | & |
| & | `&` | op |
| start | `\|` | \| |
| \| | `\|` | op |
| start | `/` | / |
| / | `=` | op |
| / | `/` | // |
| // | `other(\n)` | // |
| / | `*` | /\* |
| /\* | `*` | /\*\* |
| /\* | `other(*)` | /\* |
| /\*\* | `*` | /\*\* |
| /\*\* | `/` | \*/ |
| /\*\* | `other(*/)` | /\* |
| start | `#` | dir |
| dir | `other(\n)` | dir |

## Keywords

An identifier accepted by the DFA becomes a Keyword token when it is one of these words:

```
bool  char  cin  cout  double  else  endl  false  float  for  if  int  main  namespace  return  std  string  true  using  while
```
