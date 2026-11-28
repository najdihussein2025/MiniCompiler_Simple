// CodeRunner.h
// Compiles and runs a program of one of the four languages with the real toolchain, without
// blocking the caller: every step is a QProcess started with an argument list (never one
// shell string), and finished() is emitted when the last step ends.
//
//   C++     g++ -std=c++17 -O0 main.cpp -o main.exe, then main.exe
//   Java    javac -d <dir> Main.java (the public class names the file), then java -cp <dir> Main
//   C#      a console project kept in <temp>/CompilerStudio/dotnet/<framework>/, created and
//           restored once ("Preparing .NET (first run only)…"); Program.cs is swapped, then
//           dotnet build and dotnet <the built dll>
//   Python  python -m py_compile main.py (syntax errors count as compile errors), then python main.py
//
// Each run gets a fresh temporary folder that is deleted afterwards. The run step is killed
// when it exceeds the timeout or prints more than about 1 MB, and stop() kills whatever runs.
// Both sides of the pipes are UTF-8 (PYTHONIOENCODING, -Dfile.encoding, a C# module initializer
// that sets Console.OutputEncoding, ...), so accents and Arabic text survive the round trip.
#pragma once

#include "Toolchain.h"

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <memory>

class QLockFile;
class QTemporaryDir;

enum class RunStage { None, Compile, Run };

enum class RunStatus {
    Ok,             // compiled, ran and exited with code 0
    CompileError,   // the compiler (or py_compile) rejected the program
    RuntimeError,   // the program ran but exited with a non-zero code or crashed
    TimedOut,       // killed after the timeout
    OutputLimit,    // killed after printing more than RunRequest::outputLimit bytes
    Stopped,        // killed by stop()
    ToolMissing,    // the language's compiler or interpreter was not found
    FailedToStart,  // a tool was found but could not be started, or the files not written
};

struct RunRequest {
    Language language = Language::Cpp;
    QString code;
    QString stdinText;                    // fed to the program, then its stdin is closed
    int timeoutMs = 10000;                // for the program itself
    int compileTimeoutMs = 120000;        // for each compile step (a first .NET restore is slow)
    qint64 outputLimit = 1024 * 1024;     // per stream, in bytes
};

struct RunResult {
    Language language = Language::Cpp;
    RunStatus status = RunStatus::Ok;
    RunStage failedStage = RunStage::None;
    QString stdoutText;        // what the program printed (empty when it never ran)
    QString stderrText;
    QString compileOutput;     // the compiler's messages, with the temporary paths removed
    int exitCode = 0;
    qint64 compileMs = 0;      // all compile steps together
    qint64 runMs = 0;          // the program itself
    bool truncated = false;    // stdout or stderr was cut at the output limit
    QString message;           // one sentence for the status line, e.g. "Timed out after 10 s"

    // The program ran to its end (successfully or not), so its output can be compared.
    bool ran() const { return status == RunStatus::Ok || status == RunStatus::RuntimeError; }
};

// "OK", "Compile error", "Runtime error", "Timed out", ...
QString runStatusText(RunStatus status);

class CodeRunner : public QObject {
    Q_OBJECT
public:
    explicit CodeRunner(QObject* parent = nullptr);
    ~CodeRunner() override;

    void setToolchain(const Toolchain& toolchain) { tools = toolchain; }
    const Toolchain& toolchain() const { return tools; }

    bool isRunning() const { return running; }

    // Starts a run; finished() is always emitted later, never from inside start(). Ignored
    // (returns false) while another run is in progress.
    bool start(const RunRequest& request);

    // Kills the current step; finished() follows with RunStatus::Stopped.
    void stop();

    // Starts a run and waits for it in a local event loop (for minicc and the tests).
    RunResult runAndWait(const RunRequest& request);

    // <system temp>/CompilerStudio: the parent of every run folder and of the .NET cache.
    static QString tempRoot();

signals:
    void progress(const QString& message);   // "Compiling with g++…", "Running…", ...
    void finished(const RunResult& result);

private:
    struct Step {
        RunStage stage = RunStage::Run;
        QString program;
        QStringList args;
        QString workDir;
        QString progress;
        int timeoutMs = 0;
    };

    bool prepare(QString& error);   // writes the files and fills `steps`
    bool prepareCpp(QString& error);
    bool prepareJava(QString& error);
    bool prepareCSharp(QString& error);
    bool preparePython(QString& error);

    void startStep();
    void killProcess();
    void readOutput(QProcess::ProcessChannel channel);
    void onStepFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);
    void finishLater(RunResult result);
    void cleanUp();
    QString cleanPaths(QString text) const;

    Toolchain tools;
    RunRequest current;
    RunResult result;
    QList<Step> steps;
    int stepIndex = 0;
    bool running = false;
    bool stopRequested = false;
    bool timedOut = false;
    bool limitHit = false;

    QProcess* process = nullptr;
    QTimer timeout;
    QElapsedTimer clock;
    QByteArray outBytes;
    QByteArray errBytes;
    std::unique_ptr<QTemporaryDir> workDir;
    std::unique_ptr<QLockFile> dotnetLock;   // one C# build at a time in the shared project
    QString dotnetDir;
};
