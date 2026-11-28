# Testing

There are three levels of tests. The first one needs nothing but the compiler. The other two
run real programs, so they need the toolchains listed in the README (g++, a JDK, the .NET SDK,
Python 3).

| What | Command | Needs | Time |
|---|---|---|---|
| `core_tests`: the compiler itself | `.\run.ps1 -Tests` (first) | — | < 1 s |
| `runner_tests`: running programs | `.\run.ps1 -Tests` (second) or `build\runner_tests.exe` | Qt, the toolchains | about 1 min |
| every example, 12 directions | `powershell -ExecutionPolicy Bypass -File .\tools\translate_run_all.ps1` | Qt, all four toolchains | about 6 min |

`ctest` in the build folder runs `core_tests` and `runner_tests`.

## 1. core_tests

Unit tests of the automata, lexer, parser, semantic analysis and generators, then an end-to-end
pass over `tests/samples`. Each valid sample is translated and compared with its
`.expected.java`. Each `e…` sample must fail at the stage, line and message stored in its
`.expected.txt`. No framework is used: a failing check prints one `FAIL` line, and the exit code
is non-zero. This part is unchanged by the Run feature (119 end-to-end checks, all passing).

## 2. runner_tests (tests/runner/runner_tests.cpp)

These tests check `CodeRunner` against the real toolchains. **A language whose toolchain is not
installed is skipped, not failed**: the test prints `SKIP [runner] <language>: toolchain not
installed` together with what to install, and goes on.

For each of C++, Java, C# and Python:

| Test | Program | Expected |
|---|---|---|
| hello | prints `Hello, runner!` | status OK, exit 0, exact output |
| compile error | `int x = ;` on line 3 (Python: an unclosed `print(` on line 1) | status *Compile error*, stage *compile*; a message line that `parseErrorLocation` turns into that line number (what the GUI's click-to-jump uses); no temporary folder path in the messages |
| runtime error | C++ `return 3`, Java index out of bounds, C# unhandled exception, Python `raise` | status *Runtime error*, stage *run*, non-zero exit code |
| timeout | an infinite loop, timeout 2 s | status *Timed out* after about 2 s, and **nothing left running**: the run folder is deleted, which Windows refuses while a process still has it as its working directory |
| stdin echo | reads one line, prints `echo: <line>` | `echo: 42 abc` |
| UTF-8 output | prints `café · مرحبا` (Java: from a class named `Greeter`, so it must be saved as `Greeter.java`) | the same text, intact |
| UTF-8 input | echoes `café · مرحبا` from stdin | intact |

These run once, with the first available language:

- **Stop**: `stop()` 300 ms after the program starts gives *Stopped*, and nothing is left running.
- **Output limit**: a print loop is stopped at 1 MB with *Output limit*, and the captured text is ≤ 1 MB.
- **Child processes** (Windows, Python): a program that starts a busy child process times out,
  and the child is killed too.

These test the text helpers and need no toolchain:

- `compareOutputs`: CRLF vs LF, trailing spaces and final blank lines are ignored. The first
  differing line is found. A missing line or an extra empty line counts as a difference.
- `parseErrorLocation`: g++ (`main.cpp:12:5:`), javac (`Main.java:7:`), Java stack traces
  (`at Main.main(Main.java:4)`), dotnet (`Program.cs(3,30):`), Python (`File "main.py", line 9`).
- `javaMainClass`: the public class wins, comments are ignored, and the fallback is `Main`.

Result on the development PC (Windows 11, g++ 13.1 MinGW, JDK 25, .NET SDK 10.0.300,
Python 3.14): **64 checks passed, 0 failed, 0 skipped**.

### Why the "nothing left running" checks exist

The first version of the runner killed only the process it had started. On Windows, `java` on
the PATH is Oracle's forwarding launcher (`Common Files\Oracle\Java\javapath\java.exe`). It
starts the real JVM as a *child* process, so a timed-out Java program kept running in the
background. There are now two fixes, and the tests cover both:

1. the toolchain detection asks `java` for its `java.home` and runs the real JDK executables;
2. on Windows a kill is `taskkill /T /F /PID …` (the whole process tree), followed by
   `QProcess::kill()`.

## 3. Every example in all 12 directions

`tools/translate_run_all.ps1` runs each numbered sample of the GUI's sample list (the `e…`
samples are meant to fail and are left out) through `minicc --translate-run` for each of the
three other languages, and prints a table. A `<name>.stdin` next to a sample is fed to both
programs. Use `-Build build-run` for another build folder, `-Report file.md` to save the table,
and `-Verbose` to print minicc's whole output for each mismatch.

Result on the development PC (28 November 2026):

| Direction | Match | Direction | Match |
|---|---|---|---|
| C++ → Java | 10/10 | C# → C++ | 7/7 |
| C++ → C# | 10/10 | C# → Java | 7/7 |
| C++ → Python | 10/10 | C# → Python | 7/7 |
| Java → C++ | 7/7 | Python → C++ | 7/7 |
| Java → C# | 7/7 | Python → Java | 7/7 |
| Java → Python | 7/7 | Python → C# | 7/7 |

**93 of 93 runs matched** (341 s).

### Differences found outside the samples

These programs are not in the samples. Running them showed two cases where the translation
prints something different. Both rely on overflow, which C++ leaves undefined or
implementation-defined. Both are worth a sentence in the report:

| Program | C++ prints | Translation prints |
|---|---|---|
| `int big = 2147483647; big = big + 1;` → Python | `-2147483648` (wraps) | `2147483648` (Python integers do not wrap). C# and Java wrap like C++ |
| `char c = 'A'; c = c + 200;` → Java | a tab (signed 8-bit `char` wraps to 9) | `ĉ` (Java's `char` is 16 bits) |

## Manual check in the GUI

1. Open `01_hello.cpp` (the default sample), From C++ To Java, and click **Run Both & Compare**.
   Both sides print `Hello, C++!`, `Course: Theory of Computation` and
   `Year: 2026, next year: 2027`. The banner is green *Outputs match ✓*, and the pipeline dot
   **Run** is green.
2. Edit the source: **Run Output** turns grey until you translate again.
3. Replace the program with the `char` example above and click **Run Both & Compare**. The
   banner is red *Outputs differ ✗ — first difference at line 5*, the line is tinted on both
   sides and in the diff table, and the **Run** dot is red.
4. Open `05_input.cpp`: the Program Input box fills with `05_input.stdin`, and both runs read it.
