# The Java lexer DFA

Built by `buildLexerDfa()` in `src/core/lexer/LexerDfa.cpp` and stored in the automaton array under ID 2.

* 30 states, 63 transitions, start state `start`

## States

| # | State | Accepts |
|---|---|---|
| 0 | start |  |
| 1 | id | Identifier |
| 2 | int | IntLiteral |
| 3 | dot |  |
| 4 | float | FloatLiteral |
| 5 | 2.5f | FloatLiteral |
| 6 | str |  |
| 7 | str\\ |  |
| 8 | string | StringLiteral |
| 9 | chr |  |
| 10 | chr\\ |  |
| 11 | chr1 |  |
| 12 | char | CharLiteral |
| 13 | sep | Separator |
| 14 | op | Operator |
| 15 | = | Operator |
| 16 | ! | Operator |
| 17 | \< | Operator |
| 18 | \> | Operator |
| 19 | + | Operator |
| 20 | - | Operator |
| 21 | \* | Operator |
| 22 | % | Operator |
| 23 | & |  |
| 24 | \| |  |
| 25 | / | Operator |
| 26 | // | Comment |
| 27 | /\* |  |
| 28 | /\*\* |  |
| 29 | \*/ | Comment |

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
| float | `f` | 2.5f |
| float | `F` | 2.5f |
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
| start | `.` | sep |
| start | `[` | sep |
| start | `]` | sep |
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

## Keywords

An identifier accepted by the DFA becomes a Keyword token when it is one of these words:

```
Double  Float  Integer  Scanner  String  System  boolean  char  class  double  else  false  float  for  if  import  int  new  public  return  static  true  void  while
```
