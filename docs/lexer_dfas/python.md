# The Python lexer DFA

Built by `buildLexerDfa()` in `src/core/lexer/LexerDfa.cpp` and stored in the automaton array under ID 4.

* 24 states, 46 transitions, start state `start`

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
| 8 | str' |  |
| 9 | str'\\ |  |
| 10 | 'string' | StringLiteral |
| 11 | sep | Separator |
| 12 | op | Operator |
| 13 | = | Operator |
| 14 | ! |  |
| 15 | \< | Operator |
| 16 | \> | Operator |
| 17 | + | Operator |
| 18 | - | Operator |
| 19 | \* | Operator |
| 20 | % | Operator |
| 21 | / | Operator |
| 22 | // | Operator |
| 23 | # | Comment |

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
| start | `'` | str' |
| str' | `'` | 'string' |
| str' | `\` | str'\\ |
| str' | `other('\n\)` | str' |
| str'\\ | `other(\n)` | str' |
| start | `(` | sep |
| start | `)` | sep |
| start | `:` | sep |
| start | `,` | sep |
| start | `.` | sep |
| start | `=` | = |
| = | `=` | op |
| start | `!` | ! |
| ! | `=` | op |
| start | `<` | \< |
| \< | `=` | op |
| start | `>` | \> |
| \> | `=` | op |
| start | `+` | + |
| + | `=` | op |
| start | `-` | - |
| - | `=` | op |
| start | `*` | \* |
| \* | `=` | op |
| \* | `*` | op |
| start | `%` | % |
| % | `=` | op |
| start | `/` | / |
| / | `=` | op |
| / | `/` | // |
| // | `=` | op |
| start | `#` | # |
| # | `other(\n)` | # |

## Keywords

An identifier accepted by the DFA becomes a Keyword token when it is one of these words:

```
False  True  and  elif  else  exit  float  for  if  import  in  input  int  not  or  pass  print  range  str  while
```
