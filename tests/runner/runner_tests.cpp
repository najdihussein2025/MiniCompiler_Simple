// runner_tests: CodeRunner against the real toolchains, plus its text helpers.
//
// For every language whose toolchain is installed: a hello program, a compile error, a runtime
// error (non-zero exit), a timeout (infinite loop), a stdin echo, UTF-8 output and UTF-8 input.
// A language whose toolchain is missing is reported as SKIP and does not fail the run. Stop and
// the output limit are checked once, with the first language that is available.
//
// Same style as core_tests: no framework, one line per failure, non-zero exit when anything failed.

#include "runner/CodeRunner.h"
#include "runner/OutputCompare.h"
#include "runner/Toolchain.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QTimer>

#include <cstdio>
#include <string>

namespace {

int passed = 0;
int failed = 0;
int skipped = 0;

void print(const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stdout);
    std::fflush(stdout);
}

void check(bool ok, const QString& what)
{
    if (ok) {
        ++passed;
    } else {
        ++failed;
        print("FAIL [runner] " + what + "\n");
    }
}

// The text both sides should agree on: what compareOutputs compares.
QString normalized(const QString& text)
{
    return comparableLines(text).join('\n');
}

// Short "what went wrong" for a failed check.
QString describe(const RunResult& run)
{
    QString text = QString("status=%1 stage=%2 exit=%3 message=\"%4\"")
                       .arg(runStatusText(run.status))
                       .arg(int(run.failedStage))
                       .arg(run.exitCode)
                       .arg(run.message);
    if (!run.compileOutput.isEmpty())
        text += "\n  compiler: " + run.compileOutput.left(400);
    if (!run.stderrText.isEmpty())
        text += "\n  stderr: " + run.stderrText.left(400);
    if (!run.stdoutText.isEmpty())
        text += "\n  stdout: " + run.stdoutText.left(200);
    return text;
}

// One program per test and language.
struct Programs {
    Language language;
    QString hello;          // prints exactly "Hello, runner!"
    QString compileError;   // the error is on line 3 (Python: line 1)
    int compileErrorLine;
    QString runtimeError;   // exits with a non-zero code
    QString infiniteLoop;
    QString echo;           // reads one line, prints "echo: <line>"
    QString utf8;           // prints "café · مرحبا"
};

const QString UTF8_TEXT = QString::fromUtf8("café · مرحبا");

QList<Programs> programs()
{
    const QString utf8 = UTF8_TEXT;
    return {
        {Language::Cpp,
         "#include <iostream>\nint main() {\n    std::cout << \"Hello, runner!\" << std::endl;\n    return 0;\n}\n",
         "#include <iostream>\nint main() {\n    int x = ;\n    return 0;\n}\n", 3,
         "#include <iostream>\nint main() {\n    std::cerr << \"failing\" << std::endl;\n    return 3;\n}\n",
         "int main() {\n    volatile unsigned long n = 0;\n    while (true) { n = n + 1; }\n}\n",
         "#include <iostream>\n#include <string>\nint main() {\n    std::string line;\n"
         "    std::getline(std::cin, line);\n    std::cout << \"echo: \" << line << std::endl;\n}\n",
         "#include <iostream>\nint main() {\n    std::cout << \"" + utf8 + "\" << std::endl;\n}\n"},
        {Language::Java,
         "public class Main {\n    public static void main(String[] args) {\n"
         "        System.out.println(\"Hello, runner!\");\n    }\n}\n",
         "public class Main {\n    public static void main(String[] args) {\n        int x = ;\n    }\n}\n", 3,
         "public class Main {\n    public static void main(String[] args) {\n"
         "        int[] a = new int[1];\n        a[2] = 1;\n    }\n}\n",
         "public class Main {\n    public static void main(String[] args) {\n"
         "        long n = 0;\n        while (true) { n++; }\n    }\n}\n",
         "import java.util.Scanner;\npublic class Main {\n    public static void main(String[] args) {\n"
         "        Scanner in = new Scanner(System.in);\n"
         "        System.out.println(\"echo: \" + in.nextLine());\n    }\n}\n",
         // A class name other than Main: the runner must save it as Greeter.java.
         "public class Greeter {\n    public static void main(String[] args) {\n"
         "        System.out.println(\"" + utf8 + "\");\n    }\n}\n"},
        {Language::CSharp,
         "using System;\nclass Program\n{\n    static void Main() { Console.WriteLine(\"Hello, runner!\"); }\n}\n",
         "using System;\nclass Program {\n    static void Main() { int x = ; }\n}\n", 3,
         "using System;\nclass Program\n{\n    static void Main() { throw new InvalidOperationException(\"boom\"); }\n}\n",
         "using System;\nclass Program\n{\n    static void Main() { long n = 0; while (true) { n++; } }\n}\n",
         "using System;\nclass Program\n{\n    static void Main() { Console.WriteLine(\"echo: \" + Console.ReadLine()); }\n}\n",
         "using System;\nclass Program\n{\n    static void Main() { Console.WriteLine(\"" + utf8 + "\"); }\n}\n"},
        {Language::Python,
         "print(\"Hello, runner!\")\n",
         "print(\"never\"\n", 1,
         "raise ValueError(\"boom\")\n",
         "n = 0\nwhile True:\n    n += 1\n",
         "line = input()\nprint(\"echo: \" + line)\n",
         "print(\"" + utf8 + "\")\n"},
    };
}

// True once every run folder is gone (waiting up to 5 s for the runner's delayed retries). A
// process left running after a kill keeps its working directory, so on Windows its folder
// cannot be deleted: this is how the tests notice an orphaned child (e.g. a JVM whose
// launcher was killed instead of the JVM itself).
bool runFoldersRemoved()
{
    const QDir runs(QDir(CodeRunner::tempRoot()).filePath("runs"));
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 5000) {
        if (runs.entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty())
            return true;
        QEventLoop loop;
        QTimer::singleShot(100, &loop, &QEventLoop::quit);
        loop.exec();
    }
    return false;
}

RunResult run(CodeRunner& runner, Language language, const QString& code, const QString& input = {},
              int timeoutMs = 10000)
{
    RunRequest request;
    request.language = language;
    request.code = code;
    request.stdinText = input;
    request.timeoutMs = timeoutMs;
    return runner.runAndWait(request);
}

void testLanguage(CodeRunner& runner, const Programs& p)
{
    const QString name = toolchainLabel(p.language);
    if (!runner.toolchain().available(p.language)) {
        ++skipped;
        print("SKIP [runner] " + name + ": toolchain not installed. " + installHint(p.language) + "\n");
        return;
    }
    QElapsedTimer clock;
    clock.start();

    RunResult hello = run(runner, p.language, p.hello);
    check(hello.status == RunStatus::Ok && hello.failedStage == RunStage::None && hello.exitCode == 0 &&
              normalized(hello.stdoutText) == "Hello, runner!",
          name + " hello prints \"Hello, runner!\" and exits 0: " + describe(hello));

    RunResult compile = run(runner, p.language, p.compileError);
    ErrorLocation where;
    bool located = false;
    for (const QString& line : compile.compileOutput.split('\n')) {
        if (parseErrorLocation(line, where) && where.line == p.compileErrorLine) {
            located = true;
            break;
        }
    }
    check(compile.status == RunStatus::CompileError && compile.failedStage == RunStage::Compile &&
              compile.stdoutText.isEmpty(),
          name + " compile error is reported at the compile stage: " + describe(compile));
    check(located, name + " compile error names line " + QString::number(p.compileErrorLine) +
                       " in a clickable form: " + compile.compileOutput.left(400));
    check(!compile.compileOutput.contains(CodeRunner::tempRoot(), Qt::CaseInsensitive),
          name + " compiler messages do not show the temporary folder: " + compile.compileOutput.left(300));

    RunResult crash = run(runner, p.language, p.runtimeError);
    check(crash.status == RunStatus::RuntimeError && crash.failedStage == RunStage::Run &&
              crash.exitCode != 0,
          name + " runtime error gives a non-zero exit at the run stage: " + describe(crash));

    RunResult loop = run(runner, p.language, p.infiniteLoop, {}, 2000);
    check(loop.status == RunStatus::TimedOut && loop.failedStage == RunStage::Run,
          name + " infinite loop times out: " + describe(loop));
    check(loop.runMs >= 1900 && loop.runMs < 6000,
          name + " the timeout is about 2 s (took " + QString::number(loop.runMs) + " ms)");
    check(runFoldersRemoved(), name + " nothing is left running after the timeout (the run folder "
                                      "was deleted)");

    RunResult echo = run(runner, p.language, p.echo, "42 abc\n");
    check(echo.status == RunStatus::Ok && normalized(echo.stdoutText) == "echo: 42 abc",
          name + " echoes its stdin: " + describe(echo));

    RunResult accents = run(runner, p.language, p.utf8);
    check(accents.status == RunStatus::Ok && normalized(accents.stdoutText) == UTF8_TEXT,
          name + " prints UTF-8 (accents and Arabic) intact: " + describe(accents));

    RunResult utf8Echo = run(runner, p.language, p.echo, UTF8_TEXT + "\n");
    check(utf8Echo.status == RunStatus::Ok && normalized(utf8Echo.stdoutText) == "echo: " + UTF8_TEXT,
          name + " reads UTF-8 from stdin intact: " + describe(utf8Echo));

    print(QString("runner: %1 checked in %2 ms\n").arg(name).arg(clock.elapsed()));
}

// Stop and the output limit, with the first available language.
void testStopAndLimit(CodeRunner& runner)
{
    for (const Programs& p : programs()) {
        if (!runner.toolchain().available(p.language))
            continue;
        const QString name = toolchainLabel(p.language);

        // Stop 300 ms after the program itself started (the compile step can take longer).
        const QMetaObject::Connection connection =
            QObject::connect(&runner, &CodeRunner::progress, &runner, [&runner](const QString& message) {
                if (message == QObject::tr("Running…"))
                    QTimer::singleShot(300, &runner, [&runner]() { runner.stop(); });
            });
        RunResult stopped = run(runner, p.language, p.infiniteLoop, {}, 20000);
        QObject::disconnect(connection);
        check(stopped.status == RunStatus::Stopped && stopped.runMs < 5000,
              name + " stop() kills a running program: " + describe(stopped));
        check(runFoldersRemoved(), name + " nothing is left running after stop()");

        QString flood;
        switch (p.language) {
        case Language::Cpp:
            flood = "#include <iostream>\nint main() { while (true) std::cout << \"xxxxxxxxxxxxxxxx\\n\"; }\n";
            break;
        case Language::Java:
            flood = "public class Main { public static void main(String[] a) { while (true) System.out.println(\"xxxxxxxxxxxxxxxx\"); } }\n";
            break;
        case Language::CSharp:
            flood = "using System; class Program { static void Main() { while (true) Console.WriteLine(\"xxxxxxxxxxxxxxxx\"); } }\n";
            break;
        case Language::Python:
            flood = "while True:\n    print(\"xxxxxxxxxxxxxxxx\")\n";
            break;
        }
        RunResult limited = run(runner, p.language, flood, {}, 20000);
        check(limited.status == RunStatus::OutputLimit && limited.truncated &&
                  limited.stdoutText.toUtf8().size() <= 1024 * 1024,
              name + " a print loop is stopped at the 1 MB output limit: " +
                  describe(limited).left(300));
        return;
    }
    ++skipped;
    print("SKIP [runner] stop / output limit: no toolchain installed\n");
}

// A program that starts a child process: the timeout must end the child too (Windows: taskkill /T).
void testChildProcessesAreKilled(CodeRunner& runner)
{
#ifdef Q_OS_WIN
    if (!runner.toolchain().available(Language::Python)) {
        ++skipped;
        print("SKIP [runner] child processes: Python not installed\n");
        return;
    }
    const QString code = "import subprocess, sys\n"
                         "subprocess.Popen([sys.executable, '-c', 'while True: pass'])\n"
                         "while True:\n    pass\n";
    RunResult tree = run(runner, Language::Python, code, {}, 2000);
    check(tree.status == RunStatus::TimedOut, "a program with a child process times out: " + describe(tree));
    check(runFoldersRemoved(), "the timeout also ends the program's child processes");
#else
    Q_UNUSED(runner);
#endif
}

void testHelpers()
{
    OutputComparison same = compareOutputs("a\r\nb  \r\n\r\n", "a\nb\n");
    check(same.match && same.firstDifference == -1, "CRLF, trailing spaces and final blank lines are ignored");

    OutputComparison differ = compareOutputs("a\nb\nc\n", "a\nB\nc\n");
    check(!differ.match && differ.firstDifference == 1, "the first differing line is found (index 1)");

    OutputComparison shorter = compareOutputs("a\nb\n", "a\n");
    check(!shorter.match && shorter.firstDifference == 1, "a missing last line is a difference");

    OutputComparison emptyLine = compareOutputs("a\n\nb\n", "a\nb\n");
    check(!emptyLine.match && emptyLine.firstDifference == 1, "an empty line in the middle counts");

    struct Case {
        const char* line;
        const char* file;
        int lineNumber;
        int column;
    };
    const Case cases[] = {
        {"main.cpp:12:5: error: expected primary-expression", "main.cpp", 12, 5},
        {"Main.java:7: error: ';' expected", "Main.java", 7, 0},
        {"\tat Main.main(Main.java:4)", "Main.java", 4, 0},
        {"Program.cs(3,30): error CS1525: Invalid expression term ';'", "Program.cs", 3, 30},
        {"  File \"main.py\", line 9, in <module>", "main.py", 9, 0},
        {"  File \"C:\\Temp\\run-1\\main.py\", line 2", "main.py", 2, 0},
    };
    for (const Case& c : cases) {
        ErrorLocation where;
        const bool ok = parseErrorLocation(QString::fromUtf8(c.line), where);
        check(ok && where.file == c.file && where.line == c.lineNumber && where.column == c.column,
              QString("parseErrorLocation(\"%1\") gives %2:%3:%4 (got %5:%6:%7)")
                  .arg(c.line, c.file)
                  .arg(c.lineNumber)
                  .arg(c.column)
                  .arg(where.file)
                  .arg(where.line)
                  .arg(where.column));
    }
    ErrorLocation none;
    check(!parseErrorLocation("Hello, C++!", none), "plain output is not taken for an error position");

    check(javaMainClass("public class Main {}") == "Main", "javaMainClass: public class Main");
    check(javaMainClass("// class Fake\nclass Helper {}\npublic final class App {}") == "App",
          "javaMainClass: the public class wins, comments are ignored");
    check(javaMainClass("class Solo { }") == "Solo", "javaMainClass: no public class, first class");
    check(javaMainClass("int x;") == "Main", "javaMainClass: falls back to Main");
}

}   // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    // The GUI's names: toolchain paths set in its Settings are used here too.
    QCoreApplication::setOrganizationName("CompilerStudio");
    QCoreApplication::setApplicationName("Compiler Studio");

    testHelpers();

    CodeRunner runner;
    QElapsedTimer clock;
    clock.start();
    runner.setToolchain(detectToolchain(loadToolOverrides()));
    QStringList found;
    for (Language language : allLanguages())
        found << toolchainLabel(language) + (runner.toolchain().available(language) ? " \u2713" : " \u2717");
    print("toolchain: " + found.join(" \u00b7 ") + QString(" (detected in %1 ms)\n").arg(clock.elapsed()));

    for (const Programs& p : programs())
        testLanguage(runner, p);
    testStopAndLimit(runner);
    testChildProcessesAreKilled(runner);

    print(QString("runner: %1 checks passed, %2 failed, %3 skipped\n").arg(passed).arg(failed).arg(skipped));
    print(failed == 0 ? "ALL RUNNER TESTS PASSED\n" : "SOME RUNNER TESTS FAILED\n");
    return failed == 0 ? 0 : 1;
}
