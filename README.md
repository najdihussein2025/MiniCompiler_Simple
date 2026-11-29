# Compiler Studio — Implementation of a Language through Automata and Formal Grammar

Theory of Computation course project · Hussein Najdi · Antonine University

A C++17 / Qt 6 application that reads a program written in one of four small languages
(C++, Java, C#, Python), analyses it with an automaton and a grammar, and
writes the same program in another of these languages.

```
source text ──► Lexer (DFA) ──► tokens ──► Parser (grammar) ──► parse tree + AST
            ──► Semantic analysis (symbol table, types) ──► Code generator ──► target program
```

The Compiler page's **Code** tab keeps source and translated code side by side.
Type code, open a `.cpp`, `.java`, `.cs` or `.py` file, or choose a built-in sample,
then click **Translate**. The analysis tabs and **Run Results** use the full workspace.
Switching tabs keeps the code and results available.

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

### Extra: running and comparing the programs

The translation can be checked by really running it. The **Compiler** page compiles and runs
programs with the real toolchains and shows the results in the **Run** tab:

| Button | What it does |
|---|---|
| **Run Source** (next to Translate) | compiles and runs the program in the editor, in the **From** language |
| **Run Output** (in the *Output* tab) | runs the translated program, in the **To** language. It is enabled only after a successful translation of the current text and languages |
| **Run Both & Compare** (F6) | after a successful translation, runs both programs with the same input and compares what they print |
| **Stop** | kills the running compiler or program |

- **Program Input (stdin)**, under the editor, is fed to both programs (`cin`, `Scanner`,
  `Console.ReadLine`, `input()`). The samples that read input fill it in for you.
- The **Run** tab shows the source run on the left and the translated run on the right: a
  header (language · exit code · time), stdout, stderr in red, and compiler messages under
  **Compile error**. Click an error line (or a line of a stack trace) to jump to that line in
  the editor or in the translated program.
- After **Run Both & Compare**, a green **Outputs match ✓** or a red **Outputs differ** banner
  appears. When they differ, a line-by-line table highlights the first differing line. Trailing
  whitespace and CRLF / LF differences are ignored.
- The pipeline under the editor gains a fifth step: Lexer › Parser › Semantic › *target* › **Run**.
- A program is stopped after **10 s** (infinite loops, waiting for input) or after printing
  about **1 MB**. Both limits are reported in the header.

**Toolchains.** The page checks at startup which ones are installed and shows it next to
From / To, e.g. `g++ ✓ · Java ✓ · .NET ✗ · Python ✓`. Hover over an entry to see the path and
version, or what to install. A language without its toolchain cannot be run.

| Language | Needs | Notes |
|---|---|---|
| C++ | `g++` with C++17 | the MinGW that `setup.ps1` installs with Qt (`C:\Qt\Tools\mingw…\bin`) is found even when it is not on the PATH |
| Java | JDK 17 or newer (`javac` + `java`) | |
| C# | .NET SDK 6 or newer (`dotnet`) | the SDK, not just the runtime. The first C# run creates and restores a small project in `%TEMP%\CompilerStudio\dotnet` ("Preparing .NET (first run only)…", 10–20 s). Later runs reuse it |
| Python | Python 3 (`python`, or `py -3`) | the Microsoft Store stub is ignored |

**Settings…** (next to the toolchain status) lets you set the path of each tool by hand, and
the timeout. The values are saved with QSettings and also used by `minicc`.

Code: `src/runner/` (`CodeRunner` runs a program with QProcess, asynchronously. `Toolchain` finds
the tools. `OutputCompare` holds the comparison and the error-line parsing). The GUI side is
`src/gui/RunPanel.*`, `RunSettingsDialog.*` and the Run part of `CompilerPage.cpp`.

### Command line: minicc

```
minicc --translate <file> [--from X] --to Y                        print the translation
minicc --run <file> [--lang X] [--stdin FILE] [--timeout S]        compile and run a program
minicc --translate-run <file> [--from X] --to Y [--stdin FILE]     run both and compare
```

`X` and `Y` are `cpp`, `java`, `cs` or `py`. `--from` and `--lang` default to the file's
extension. Without `--stdin`, a `<name>.stdin` file next to the program is used when there is
one. `--translate-run` exits with 0 when the outputs match, 1 when they differ, 2 on a usage or
translation error, and 3 when a program could not be compiled or run. Example:

```
build\minicc.exe --translate-run tests\samples\01_hello.cpp --to java
```

The written descriptions of the automata and grammars are in `docs/lexer_dfas/` and
`docs/grammars/`. The test programs are in `tests/samples/` (valid ones, and `e…` ones that
each show one error).

## Build and run (Windows, VS Code)

1. First time only: `powershell -ExecutionPolicy Bypass -File .\setup.ps1`
   (finds or installs Qt 6, MinGW, CMake and Ninja).
2. Build and open the app: `.\run.ps1` (or **Ctrl+Shift+B** in VS Code).
3. Run the tests: `.\run.ps1 -Tests` (`core_tests`, then `runner_tests`, which compiles and
   runs real programs and skips any language whose toolchain is missing).
4. Run every example in all 12 directions and compare the outputs:
   `powershell -ExecutionPolicy Bypass -File .\tools\translate_run_all.ps1`. This takes about
   6 minutes. See `docs/TESTING.md`.

To run the translated programs, install the toolchains listed under *running and comparing
the programs* above. The translator itself does not need them.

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
src/runner/          compiling and running programs with g++, javac/java, dotnet, python (Qt Core)
src/cli/             minicc, the command line
src/gui/             the Qt application: Compiler and Automata Lab pages
tests/               unit tests (core_tests), runner tests (tests/runner) and sample programs
tools/               environment script, translate_run_all.ps1
docs/                the lexer DFAs and the grammars, TESTING.md, REPORT_MATERIAL.md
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
