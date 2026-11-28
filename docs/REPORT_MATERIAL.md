# Report material

Notes and figures for the written report. They are not part of the program.

## Running and comparing the programs

### What it adds

Until now the studio showed the translated program but could not prove it means the same
thing. The Run feature closes that loop. It compiles and runs the **source** program and the
**translated** program with the real toolchains (g++, javac/java, dotnet, python), feeds both
the same input, and compares what they print. Brief 4.4 asks for a translation "that keeps the
meaning". Equal outputs on the same input are direct, observable evidence of that, for every
example and in all 12 directions (see `docs/TESTING.md`: 93 of 93 runs match).

It is also a good illustration of where a translator stops and a language's semantics begin.
The comparison found two programs whose translations differ. Both depend on overflow: C++
`int` wraps, Python integers do not, and C++ `char` is 8 bits while Java's is 16.

### How it works

```
editor text ──► CodeRunner (source language) ──► stdout ─┐
     │                                                    ├─► compareOutputs ─► banner + diff
     └─► Compiler (translation) ──► CodeRunner (target) ─► stdout ─┘
```

- **`CodeRunner`** (`src/runner/`) is independent of the GUI and uses only Qt Core. It writes
  the program to a fresh temporary folder, runs the compile step and then the run step as
  `QProcess`es, and reports stdout, stderr, the exit code, the times, and *which stage failed*
  (compile or run). Everything is asynchronous, so the window never freezes. Arguments are
  always passed as a list, never as one shell string.

| Language | Compile step | Run step |
|---|---|---|
| C++ | `g++ -std=c++17 -O0 -o main.exe main.cpp` | `main.exe` |
| Java | `javac -encoding UTF-8 -d . Main.java` (the file is named after the public class) | `java -cp <dir> Main` |
| C# | `dotnet build` of a cached project (created and restored once, Program.cs swapped) | `dotnet bin/Runner.dll` |
| Python | `python -m py_compile main.py` (so syntax errors count as compile errors) | `python main.py` |

- **Safety limits**: a 10 s timeout (configurable), a 1 MB cap on captured output, and a Stop
  button. A kill ends the whole process tree (on Windows, `taskkill /T`).
- **UTF-8 on both sides**: `PYTHONIOENCODING`/`-X utf8` for Python and `-Dfile.encoding` /
  `-Dstdout.encoding` for Java. For C#, a module initializer compiled next to Program.cs sets
  `Console.OutputEncoding`, so the user's code and its line numbers are untouched. C++ writes
  bytes as they are. No console code page (`chcp`) is involved, because the programs write into
  pipes, not into a console window.
- **Same number format everywhere**: C# runs with `InvariantGlobalization`, and Java with
  `-Duser.language=en -Duser.country=US`, so a French or Arabic Windows region does not turn
  `3.5` into `3,5` on one side only.
- **Comparison** (`compareOutputs`) ignores trailing whitespace, CRLF vs LF, and blank lines at
  the end. It reports the first differing line.
- **Toolchain detection** (`Toolchain.cpp`) runs on a worker thread at startup. It checks the
  paths set in Settings, then the PATH, then the usual install folders, and starts each
  candidate once with `--version`, so a broken shim is not reported as installed.

The same feature is available on the command line: `minicc --run` and
`minicc --translate-run` (the latter exits non-zero when the outputs differ).

### Design decisions worth a sentence

- **C#: `dotnet build` + `dotnet Runner.dll`, not `dotnet run`.** `dotnet run` compiles and runs
  in one process, so a compile error could not be told apart from a runtime error. A timeout
  would also kill only the outer `dotnet`. Two steps give the same result with the stage known.
- **A cached .NET project.** Creating and restoring a project takes 10–20 s. Doing it once per
  machine (`%TEMP%\CompilerStudio\dotnet\<framework>`) brings a C# run down to 2–4 s. A lock
  file keeps two builds (two windows, or the GUI and minicc) from overwriting each other's
  Program.cs.
- **Runs are sequential in Run Both & Compare.** The two programs never compete for the CPU,
  so the times shown are comparable. A run that uses up its timeout does not affect the other
  side.

## AI-assistance notes

The Run feature (runner, CLI, GUI integration, tests, these docs) was written with the help of
Claude Code (Anthropic, model Claude Opus 5.5) on 28 November 2026. Facts for an honest
statement:

- **The brief came from the author**: the buttons, the CodeRunner interface, the
  per-language commands, the limits (10 s, 1 MB, UTF-8), the toolchain status, the Run tab
  layout, the CLI options and the tests. The assistant implemented it and adapted it in a few
  places, each one explained above (C# build + dll instead of `dotnet run`, `py_compile` as
  Python's compile step).
- **Verification was done by running things**, not by reading code: the runner tests (64
  checks), the 12-direction example run (93/93), and the GUI driven through Windows UI
  Automation with screenshots (hello match, and a mismatch with its diff).
- **A bug found by testing**: the first version left orphaned JVMs running after a timeout
  (Oracle's `javapath` launcher starts the real JVM as a child). This was found by checking
  for leftover processes after the tests, and fixed as described in `docs/TESTING.md`.
- **The two translation differences** (int overflow → Python, char overflow → Java) were found
  while looking for a real mismatch to test the diff view. They are reported, not fixed: they
  depend on overflow behaviour that C++ leaves undefined or implementation-defined.
- **Not verified**: the feature was built and tested on one Windows 11 PC that has all four
  toolchains. Skipping a missing toolchain is in the code and in the tests, but it was not seen
  on a machine where a toolchain is actually missing. Linux/macOS were not tried. The
  click-to-jump was clicked in the GUI for a g++ error only. For javac, dotnet and Python it
  rests on the tests of the line parser.

## Screenshots to retake

The Compiler page changed, so every screenshot of it is out of date:

1. **Compiler page, overview**: new toolbar (Run Source, Run Both & Compare, the toolchain
   status `g++ ✓ · Java ✓ · .NET ✓ · Python ✓`, Settings…), the Program Input box under the
   editor, and the fifth pipeline step **› Run**.
2. **Output tab** (e.g. *Java Output*): now has the **Run Output** button.
3. **Diagnostics tab**, **Tokens tab**, **Parse Tree tab**, **Symbol Table tab**: the tab bar
   has a seventh tab, **Run**, and the left half has the new toolbar and input box. Retake any
   screenshot that shows the whole window.

New screenshots to add:

4. **Run tab, outputs match**: `01_hello.cpp`, C++ → Java, Run Both & Compare. Green banner,
   both outputs, green Run dot.
5. **Run tab, outputs differ**: the `char c = 'A'; c = c + 200;` program, C++ → Java. Red banner,
   the first differing line tinted, the diff table.
6. **Run tab, compile error**: put a deliberate error in the source (e.g. `int x = ;`) and click
   **Run Source**. It runs the editor's text even when the translation fails, and shows g++'s
   messages under *Compile error*.
7. **Input sample**: `05_input.cpp` with its input in the Program Input box, after Run Both.
8. **Settings dialog** (Settings… next to the toolchain status).
9. Optional: a terminal with `minicc --translate-run tests\samples\01_hello.cpp --to java`.

The Automata Lab screenshots are not affected by this feature.

## 3D narrated explainer (Automata Lab)

Details, the full usage guide and the list of screenshots to take are in
`docs/3D_EXPLAINER.md`.

### What it adds

The Automata Lab already replayed Thompson's construction, the subset construction and Moore's
minimisation step by step, with a short text per step. The 3D explainer turns each replay into
an animated, narrated scene. A 2D / 3D toggle switches the drawing to a Qt Quick 3D scene; Play
replays the steps while the camera zooms onto what each step is about, and a step only moves on
when both its animation and its narration are over. Each algorithm has its own picture: in
Thompson's construction new machines fly in and the machines an operator combines snap
together; in the subset construction the input NFA is drawn above the DFA being built,
`move(T, a)` sends amber particles along the `a`-arrows and the ε-closure spreads cyan light
along the ε-arrows before the set condenses into its DFA state; in Moore's algorithm the states
are separated by group, each round shows two states that a symbol tells apart, and at the end
equivalent states slide together and merge. A word test is replayed as a token travelling the
path, ending with a green ACCEPTED pulse or a red token where the run got stuck. A fixed colour
language (cyan: current set / ε-closure, amber: symbol read, green: accepting, red: rejected)
is used throughout.

### Design

```
algorithms (unchanged) ─► AlgorithmStep + StepDetail ─► ExplanationBuilder (core, tested)
        ─► StepAnimator / ExplainerController / SceneModel (C++) ─► QML scene (Qt Quick 3D)
ExplainerPanel ─► SpeechEngine (Windows voices or Piper), AiExplainer (optional Ollama)
```

The algorithms were not changed. Each recorded step now also carries a `StepDetail` record with
the facts of that step (new states and transitions, the sets of the subset construction, the
groups that split in a Moore round and two witness states, the merged groups), and a word run
records where it got stuck (`SimulationResult::stuckAt`). Everything after that only reads
these records. `StepAnimator` turns one step into data on the scene models (tones, pop-ins,
particles, boxes); QML only draws and animates that data and computes nothing about the
automaton. All arrows share one template mesh bent by a vertex shader, so arrows can move, draw
in, dash and glow without rebuilding meshes. The 3D part is a CMake option that switches itself
off when the Qt modules are missing; the Lab then keeps its 2D view.

### How the narration stays factual

The sentences are written by `ExplanationBuilder`, a pure C++ class in the core library, from
fixed templates filled only with the facts in the step records and the simulation result. It
never guesses and never reads the old explanation text back, so the same input always gives the
same sentence. For example, for `(a|b)*abb`: "From {q0, q1, q2, q3, q4, q5} reading 'b' we
reach q7. The ε-closure adds q1, q2, q3, q4, q5 and q9, giving {q1, q2, q3, q4, q5, q7, q9}, a
new state D2." and "After 'aa' we are in D1. D1 has no transition on 'c', so the automaton gets
stuck. 'c' isn't in the alphabet {a, b}." The sentence is shown as a subtitle and in the
Algorithm Steps panel, and read aloud by the offline Windows voices (QTextToSpeech, SAPI).
The optional "Ask why" box sends a question with the same facts to a local Ollama model, whose
system prompt allows only those facts and at most two sentences; its answers are labelled "AI
rephrased", and on any error, timeout or missing server the template sentence is shown instead.

### Testing

The suite `explanation` of `core_tests` (`tests/explanation_tests.cpp`) builds the NFA, DFA and
minimal DFA of the four example regexes and checks that every step gets one or two complete
sentences with no missing fact. For `(a|b)*abb` it checks exact sentences for the subset
construction and the Moore merge, and the verdicts of an accepted word (`aabb`, ends in D4), a
word stuck on a symbol outside the alphabet (`aacc`, stuck at index 2 in D1) and a word ending
in a non-accepting state (`aab`); the other regexes cover a word stuck on a symbol of the
alphabet, a word stuck before reading anything, and the empty word. The 3D scene was checked by
eye, in the app and with the `--explainer-snapshot` command. Not verified: a real Ollama answer
(Ollama was not installed), a real Piper voice (no voice model), and a sustained 60 fps.

### AI-assistance notes

The 3D explainer was implemented with Claude Code (Anthropic) as a coding assistant, following
the author's written specification. The author specified the requirements, approved the
installs (the Qt add-on modules qtquick3d, qtshadertools, qtspeech and qtmultimedia) and
reviewed the results. The algorithms were not changed; they only record extra facts. All
narration is template-based and unit-tested, and the optional language model only rephrases
from the facts it is given and is clearly labelled.
