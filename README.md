# Compiler Studio — Implementation of a Language through Automata and Formal Grammar

Theory of Computation course project · Hussein Najdi · Antonine University

A C++17 / Qt 6 application that reads a program written in one of four small languages
(C++, Java, C#, Python), analyses it with an automaton and a grammar, and
writes the same program in another of these languages.

```
source text ──► Lexer (DFA) ──► tokens ──► Parser (grammar) ──► parse tree + AST
            ──► Semantic analysis (symbol table, types) ──► Code generator ──► target program
```

## Where each requirement is

| Brief | Requirement | Page in the app | Code |
|---|---|---|---|
| 4.1 | Automata in C++, stored in an **array of structures**, with **insert / delete / search by ID** | — (no GUI page; core only) | `src/core/automata/Automaton.h` (the struct), `AutomatonStore.h/.cpp` (`Automaton items[32]`, `insert`, `remove`, `indexOfId` / `findById`) |
| 4.2 | Read the program as a string and cut it into **tokens** with a **selected automaton** | **Compiler** → "Lexer" choice + **Tokens** tab | `src/core/lexer/LexerDfa.cpp` (one DFA per language, IDs 1–4), `Lexer.cpp` (runs the DFA as a transition table) |
| 4.3 | A **formal grammar**, a **syntax check**, and the **derivation (parse) tree** | **Compiler** → **Parse Tree** tab (errors in **Diagnostics**) | `src/core/parser/Grammar.cpp` + `*Grammar.cpp` (productions), `*Parser.cpp` (recursive descent, one function per non-terminal), `ParseTree.h` |
| 4.4 | **Semantic analysis**, then **translation** that keeps the meaning | **Compiler** → **Symbol Table**, **Diagnostics**, **Output** tabs | `src/core/semantic/SemanticAnalyzer.cpp`, `SymbolTable.cpp`; `src/core/codegen/*Generator.cpp` |
| 4.5 | **GUI in C++** showing the automaton, tokens, derivation tree and translation; **drawing of automata and transitions** | **Compiler**, **Automata Lab** | `src/gui/` (Qt Widgets); `AutomatonView.cpp` draws the automata, `ParseTreeView.cpp` the tree |

### Extra: the Automata Lab

Not asked by the brief, but built on Chapter 2. Type a regular expression and press **Build**:
the lab runs three algorithms one after the other and lets you replay each one step by step
(Reset / Prev / Next / Play, with an explanation of every step).

| Stage tab | Algorithm | Course |
|---|---|---|
| **NFA · Thompson** | regular expression → ε-NFA | Ch. 2, slides 58–65 |
| **DFA · Subset construction** | ε-NFA → DFA (each DFA state is a set of NFA states) | Ch. 2, slides 80–89 |
| **Minimal DFA · Moore** | DFA → minimal DFA (partition refinement) | Ch. 2, slides 100–107 |

"States: 14 → 5 → 4" shows how many states each stage has. Under the drawing is the transition
table (→ start, * accepting). **Test a word** runs a word on the selected automaton and shows
its path and the verdict; **Save to store** puts the DFA into the automaton store, where
the Compiler page's Lexer list can use it. Code:
`src/core/automata/RegexToNfa.cpp`, `NfaToDfa.cpp`, `DfaMinimizer.cpp`;
`src/gui/AutomataLabPage.cpp` (+ `StepPanel`, `SimulationPanel`, `TransitionTable`).

The written descriptions of the automata and grammars are in `docs/lexer_dfas/` and
`docs/grammars/`. The test programs are in `tests/samples/` (valid ones, and `e…` ones that
each show one error).

## Build and run (Windows, VS Code)

1. First time only: `powershell -ExecutionPolicy Bypass -File .\setup.ps1`
   (finds or installs Qt 6, MinGW, CMake and Ninja).
2. Build and open the app: `.\run.ps1` (or **Ctrl+Shift+B** in VS Code).
3. Run the tests: `.\run.ps1 -Tests`

With Qt Creator: open `CMakeLists.txt`, pick the *Desktop Qt 6 MinGW 64-bit* kit, run
`CompilerStudio`.

## Folder structure

```
src/core/automata/   Automaton (struct), AutomatonStore (array of structures), Thompson,
                     subset construction, minimisation
src/core/lexer/      the four lexer DFAs, the lexer, Python's indentation tokens
src/core/parser/     the four grammars, the recursive-descent parsers, parse tree, AST
src/core/semantic/   symbol table and semantic analysis
src/core/codegen/    one generator per target language
src/core/Compiler.*  runs the stages one after the other
src/gui/             the Qt application: Compiler and Automata Lab pages
tests/               unit tests (core_tests) and sample programs
docs/                the lexer DFAs and the grammars, written out
```

### Extra: the 3D narrated explainer

The Automata Lab can also show its three algorithms as an animated, narrated 3D scene
(Qt Quick 3D). A **2D / 3D** toggle in the stage row switches between the old drawing and the
scene. **Play** goes to 3D, folds away the transition table and replays the steps: the camera
zooms onto each step, new states and arrows pop in, `move(T, a)` and the ε-closure are shown
with particles and light, and Moore's groups split apart and merge. **Test a word** sends a
token along the path and ends with ACCEPTED or REJECTED. Every step, move and verdict gets one
or two sentences written from the step's facts (`ExplanationBuilder`, tested in `core_tests`),
shown as a subtitle and read aloud by the offline Windows voices (**NARRATION** card: voice,
rate, speed 0.5× / 1× / 2×, Cinematic mode, Settings). An optional **Ask why** box rephrases
an answer with a local Ollama model; without it the app works fully offline.

It is built with `.\run.ps1` like the rest. It needs the Qt modules Quick, QuickWidgets,
Quick3D and TextToSpeech (CMake option `ENABLE_3D_EXPLAINER`, ON by default). When they are
missing, the option switches itself off with a warning and the Lab keeps its 2D view. Details,
architecture and the screenshot list: `docs/3D_EXPLAINER.md`.
