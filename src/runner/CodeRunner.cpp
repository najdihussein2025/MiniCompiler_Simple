// CodeRunner.cpp
#include "CodeRunner.h"

#include "OutputCompare.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <algorithm>

namespace {

#ifdef Q_OS_WIN
const char* const EXE_SUFFIX = ".exe";
const char PATH_SEPARATOR = ';';
#else
const char* const EXE_SUFFIX = "";
const char PATH_SEPARATOR = ':';
#endif

// The project the C# programs are built in. It never changes, so it is restored only once;
// AppendTargetFrameworkToOutputPath=false puts the dll at bin/Runner.dll.
// InvariantGlobalization keeps the decimal point a '.', whatever the Windows region says.
const char* const CSPROJ = R"(<Project Sdk="Microsoft.NET.Sdk">
  <!-- Written by Compiler Studio: Program.cs is replaced before every run. -->
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>%1</TargetFramework>
    <AssemblyName>Runner</AssemblyName>
    <RootNamespace>Runner</RootNamespace>
    <ImplicitUsings>disable</ImplicitUsings>
    <Nullable>disable</Nullable>
    <LangVersion>latest</LangVersion>
    <InvariantGlobalization>true</InvariantGlobalization>
    <SatelliteResourceLanguages>en</SatelliteResourceLanguages>
    <UseAppHost>false</UseAppHost>
    <OutputPath>bin\</OutputPath>
    <AppendTargetFrameworkToOutputPath>false</AppendTargetFrameworkToOutputPath>
    <GenerateDocumentationFile>false</GenerateDocumentationFile>
  </PropertyGroup>
</Project>
)";

// Compiled next to Program.cs. A module initializer runs before Main, so the program's own
// code is untouched and its line numbers stay the same in error messages.
const char* const UTF8_CONSOLE = R"(// Written by Compiler Studio: UTF-8 on both pipes, so accents and Arabic text survive.
internal static class CompilerStudioConsole
{
    [System.Runtime.CompilerServices.ModuleInitializer]
    internal static void UseUtf8()
    {
        var utf8 = new System.Text.UTF8Encoding(false);
        try { System.Console.OutputEncoding = utf8; } catch (System.Exception) { }
        try { System.Console.InputEncoding = utf8; } catch (System.Exception) { }
    }
}
)";

bool writeFile(const QString& path, const QByteArray& bytes, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        error = QObject::tr("Could not write %1: %2").arg(path, file.errorString());
        return false;
    }
    file.write(bytes);
    return true;
}

// Writes the file only when its content changed, so the build does not see a new timestamp.
bool writeIfChanged(const QString& path, const QByteArray& bytes, QString& error)
{
    QFile existing(path);
    if (existing.open(QIODevice::ReadOnly) && existing.readAll() == bytes)
        return true;
    existing.close();
    return writeFile(path, bytes, error);
}

// Run folders whose deletion failed (Windows keeps a just-killed .exe locked for a moment)
// are removed by a later session.
void removeStaleRunFolders(const QString& runsDir)
{
    static bool done = false;
    if (done)
        return;
    done = true;
    const QDateTime limit = QDateTime::currentDateTime().addSecs(-6 * 3600);
    const QFileInfoList folders = QDir(runsDir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& folder : folders) {
        if (folder.lastModified() < limit)
            QDir(folder.absoluteFilePath()).removeRecursively();
    }
}

QString seconds(int ms)
{
    return ms % 1000 == 0 ? QString::number(ms / 1000) : QString::number(ms / 1000.0, 'f', 1);
}

}   // namespace

QString runStatusText(RunStatus status)
{
    switch (status) {
    case RunStatus::Ok:            return QObject::tr("OK");
    case RunStatus::CompileError:  return QObject::tr("Compile error");
    case RunStatus::RuntimeError:  return QObject::tr("Runtime error");
    case RunStatus::TimedOut:      return QObject::tr("Timed out");
    case RunStatus::OutputLimit:   return QObject::tr("Output limit");
    case RunStatus::Stopped:       return QObject::tr("Stopped");
    case RunStatus::ToolMissing:   return QObject::tr("Toolchain missing");
    case RunStatus::FailedToStart: return QObject::tr("Failed to start");
    }
    return QString();
}

CodeRunner::CodeRunner(QObject* parent) : QObject(parent)
{
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, this, [this]() {
        if (process == nullptr)
            return;
        timedOut = true;
        killProcess();
    });
}

CodeRunner::~CodeRunner()
{
    if (process != nullptr) {
        process->disconnect(this);
        killProcess();
        process->waitForFinished(2000);
        delete process;
        process = nullptr;
    }
    cleanUp();
}

QString CodeRunner::tempRoot()
{
    return QDir(QDir::tempPath()).filePath("CompilerStudio");
}

// Kills the current step and everything it started. On Windows QProcess::kill() only ends the
// process itself: a launcher such as Oracle's javapath\java.exe, which starts the real JVM as a
// child, would leave that JVM running. taskkill /T ends the whole tree; it runs before kill(),
// while the parent still links the tree together.
void CodeRunner::killProcess()
{
    if (process == nullptr || process->state() == QProcess::NotRunning)
        return;
#ifdef Q_OS_WIN
    const qint64 pid = process->processId();
    const QString taskkill = QStandardPaths::findExecutable("taskkill");
    if (pid > 0 && !taskkill.isEmpty()) {
        QProcess killer;
        killer.setStandardOutputFile(QProcess::nullDevice());
        killer.setStandardErrorFile(QProcess::nullDevice());
        killer.start(taskkill, {"/T", "/F", "/PID", QString::number(pid)});
        killer.waitForFinished(5000);
    }
#endif
    process->kill();
}

bool CodeRunner::start(const RunRequest& request)
{
    if (running)
        return false;
    running = true;
    current = request;
    result = RunResult();
    result.language = request.language;
    steps.clear();
    stepIndex = 0;
    stopRequested = false;

    if (!tools.available(request.language)) {
        result.status = RunStatus::ToolMissing;
        result.failedStage = RunStage::Compile;
        result.message = installHint(request.language);
        finishLater(result);
        return true;
    }
    QString error;
    if (!prepare(error)) {
        result.status = RunStatus::FailedToStart;
        result.failedStage = RunStage::Compile;
        result.message = error;
        finishLater(result);
        return true;
    }
    startStep();
    return true;
}

void CodeRunner::stop()
{
    if (!running)
        return;
    stopRequested = true;
    if (process != nullptr)
        killProcess();
}

RunResult CodeRunner::runAndWait(const RunRequest& request)
{
    RunResult outcome;
    QEventLoop loop;
    const QMetaObject::Connection connection =
        connect(this, &CodeRunner::finished, &loop, [&](const RunResult& done) {
            outcome = done;
            loop.quit();
        });
    if (!start(request)) {
        disconnect(connection);
        outcome.language = request.language;
        outcome.status = RunStatus::FailedToStart;
        outcome.message = tr("Another program is still running.");
        return outcome;
    }
    loop.exec();
    disconnect(connection);
    return outcome;
}

bool CodeRunner::prepare(QString& error)
{
    const QString runsDir = QDir(tempRoot()).filePath("runs");
    if (!QDir().mkpath(runsDir)) {
        error = tr("Could not create %1").arg(runsDir);
        return false;
    }
    removeStaleRunFolders(runsDir);
    workDir = std::make_unique<QTemporaryDir>(QDir(runsDir).filePath("run-XXXXXX"));
    if (!workDir->isValid()) {
        error = tr("Could not create a temporary folder: %1").arg(workDir->errorString());
        return false;
    }
    switch (current.language) {
    case Language::Cpp:    return prepareCpp(error);
    case Language::Java:   return prepareJava(error);
    case Language::CSharp: return prepareCSharp(error);
    case Language::Python: return preparePython(error);
    }
    return false;
}

bool CodeRunner::prepareCpp(QString& error)
{
    const QString dir = workDir->path();
    if (!writeFile(QDir(dir).filePath("main.cpp"), current.code.toUtf8(), error))
        return false;
    const QString exe = QString("main") + EXE_SUFFIX;
    steps << Step{RunStage::Compile, tools.gxx.program,
                  {"-std=c++17", "-O0", "-fdiagnostics-color=never", "-o", exe, "main.cpp"},
                  dir, tr("Compiling with g++…"), current.compileTimeoutMs};
    steps << Step{RunStage::Run, QDir(dir).filePath(exe), {}, dir, tr("Running…"), current.timeoutMs};
    return true;
}

bool CodeRunner::prepareJava(QString& error)
{
    const QString dir = workDir->path();
    const QString mainClass = javaMainClass(current.code);
    const QString file = mainClass + ".java";
    if (!writeFile(QDir(dir).filePath(file), current.code.toUtf8(), error))
        return false;
    steps << Step{RunStage::Compile, tools.javac.program,
                  {"-encoding", "UTF-8", "-J-Duser.language=en", "-J-Dfile.encoding=UTF-8",
                   "-J-Dstdout.encoding=UTF-8", "-J-Dstderr.encoding=UTF-8", "-d", ".", file},
                  dir, tr("Compiling with javac…"), current.compileTimeoutMs};
    steps << Step{RunStage::Run, tools.java.program,
                  {"-Dfile.encoding=UTF-8", "-Dstdout.encoding=UTF-8", "-Dstderr.encoding=UTF-8",
                   "-Dstdin.encoding=UTF-8", "-Dsun.stdout.encoding=UTF-8",
                   "-Dsun.stderr.encoding=UTF-8", "-Duser.language=en", "-Duser.country=US",
                   "-cp", dir, mainClass},
                  dir, tr("Running…"), current.timeoutMs};
    return true;
}

bool CodeRunner::prepareCSharp(QString& error)
{
    dotnetDir = QDir(QDir(tempRoot()).filePath("dotnet")).filePath(tools.dotnetFramework);
    if (!QDir().mkpath(dotnetDir)) {
        error = tr("Could not create %1").arg(dotnetDir);
        return false;
    }
    // The project is shared, so two builds at once (two windows, the GUI and minicc) would
    // overwrite each other's Program.cs.
    dotnetLock = std::make_unique<QLockFile>(QDir(dotnetDir).filePath(".lock"));
    dotnetLock->setStaleLockTime(0);
    if (!dotnetLock->tryLock(3000)) {
        dotnetLock.reset();
        error = tr("Another C# program is being built in %1. Try again in a moment.").arg(dotnetDir);
        return false;
    }

    const QString project = QDir(dotnetDir).filePath("Runner.csproj");
    if (!writeIfChanged(project, QString(CSPROJ).arg(tools.dotnetFramework).toUtf8(), error) ||
        !writeIfChanged(QDir(dotnetDir).filePath("CompilerStudioConsole.cs"), UTF8_CONSOLE, error) ||
        !writeFile(QDir(dotnetDir).filePath("Program.cs"), current.code.toUtf8(), error))
        return false;
    // The old dll must not run if this build fails.
    QFile::remove(QDir(dotnetDir).filePath("bin/Runner.dll"));

    const QString dotnet = tools.dotnet.program;
    if (!QFileInfo::exists(QDir(dotnetDir).filePath("obj/project.assets.json"))) {
        steps << Step{RunStage::Compile, dotnet, {"restore", project, "-nologo", "-v:q"},
                      dotnetDir, tr("Preparing .NET (first run only)…"),
                      std::max(current.compileTimeoutMs, 300000)};
    }
    steps << Step{RunStage::Compile, dotnet,
                  {"build", project, "--no-restore", "-nologo", "-v:q",
                   "-clp:NoSummary;ErrorsOnly", "-p:GenerateFullPaths=false"},
                  dotnetDir, tr("Compiling with dotnet build…"), current.compileTimeoutMs};
    steps << Step{RunStage::Run, dotnet, {QDir(dotnetDir).filePath("bin/Runner.dll")},
                  workDir->path(), tr("Running…"), current.timeoutMs};
    return true;
}

bool CodeRunner::preparePython(QString& error)
{
    const QString dir = workDir->path();
    if (!writeFile(QDir(dir).filePath("main.py"), current.code.toUtf8(), error))
        return false;
    steps << Step{RunStage::Compile, tools.python.program, {"-X", "utf8", "-m", "py_compile", "main.py"},
                  dir, tr("Checking the syntax…"), current.compileTimeoutMs};
    steps << Step{RunStage::Run, tools.python.program, {"-X", "utf8", "-B", "main.py"}, dir,
                  tr("Running…"), current.timeoutMs};
    return true;
}

void CodeRunner::startStep()
{
    const Step& step = steps.at(stepIndex);
    emit progress(step.progress);

    outBytes.clear();
    errBytes.clear();
    timedOut = false;
    limitHit = false;

    process = new QProcess(this);
    process->setWorkingDirectory(step.workDir);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    env.insert("PYTHONUNBUFFERED", "1");   // what was printed before a timeout is not lost
    env.insert("PYTHONDONTWRITEBYTECODE", "1");
    env.insert("DOTNET_CLI_TELEMETRY_OPTOUT", "1");
    env.insert("DOTNET_NOLOGO", "1");
    env.insert("DOTNET_SKIP_FIRST_TIME_EXPERIENCE", "1");
    env.insert("DOTNET_CLI_UI_LANGUAGE", "en");
    env.insert("VSLANG", "1033");          // English MSBuild messages
    env.insert("MSBUILDDISABLENODEREUSE", "1");
    // g++'s folder first: cc1plus needs it, and on Windows the built program needs the
    // libstdc++ DLLs that live there.
    if (tools.gxx.found()) {
        const QString gxxDir = QDir::toNativeSeparators(QFileInfo(tools.gxx.program).absolutePath());
        env.insert("PATH", gxxDir + PATH_SEPARATOR + env.value("PATH"));
    }
    process->setProcessEnvironment(env);

    connect(process, &QProcess::readyReadStandardOutput, this,
            [this]() { readOutput(QProcess::StandardOutput); });
    connect(process, &QProcess::readyReadStandardError, this,
            [this]() { readOutput(QProcess::StandardError); });
    connect(process, &QProcess::finished, this, &CodeRunner::onStepFinished);
    connect(process, &QProcess::errorOccurred, this, &CodeRunner::onProcessError);

    clock.start();
    timeout.start(step.timeoutMs);
    process->start(step.program, step.args);
    if (step.stage == RunStage::Run && !current.stdinText.isEmpty())
        process->write(current.stdinText.toUtf8());
    process->closeWriteChannel();
}

void CodeRunner::readOutput(QProcess::ProcessChannel channel)
{
    if (process == nullptr)
        return;
    process->setReadChannel(channel);
    const QByteArray data = process->readAll();
    QByteArray& buffer = channel == QProcess::StandardOutput ? outBytes : errBytes;
    const qint64 room = current.outputLimit - buffer.size();
    if (data.size() <= room) {
        buffer += data;
        return;
    }
    buffer += data.left(std::max<qint64>(room, 0));
    result.truncated = true;
    // A compiler that prints a lot is left alone; a program in a print loop is stopped.
    if (steps.at(stepIndex).stage == RunStage::Run && !limitHit) {
        limitHit = true;
        killProcess();
    }
}

void CodeRunner::onProcessError(QProcess::ProcessError error)
{
    // Only a failed start has no finished() signal after it.
    if (error != QProcess::FailedToStart || process == nullptr)
        return;
    timeout.stop();
    const Step& step = steps.at(stepIndex);
    result.status = RunStatus::FailedToStart;
    result.failedStage = step.stage;
    result.message = tr("Could not start %1: %2").arg(step.program, process->errorString());
    process->deleteLater();
    process = nullptr;
    finishLater(result);
}

void CodeRunner::onStepFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (process == nullptr)
        return;
    timeout.stop();
    const qint64 elapsed = clock.elapsed();
    readOutput(QProcess::StandardOutput);
    readOutput(QProcess::StandardError);
    process->deleteLater();
    process = nullptr;

    const Step& step = steps.at(stepIndex);
    const bool compiling = step.stage == RunStage::Compile;
    if (compiling)
        result.compileMs += elapsed;
    else
        result.runMs = elapsed;

    // Decoded only now, so a character split between two reads is not broken.
    const QString out = QString::fromUtf8(outBytes);
    const QString err = QString::fromUtf8(errBytes);
    if (compiling) {
        const QString messages = cleanPaths((out + err).trimmed());
        if (!messages.isEmpty())
            result.compileOutput += (result.compileOutput.isEmpty() ? "" : "\n") + messages;
    } else {
        result.stdoutText = out;
        result.stderrText = cleanPaths(err);
    }
    const bool killed = stopRequested || timedOut || limitHit;
    result.exitCode = killed ? -1 : exitCode;

    if (stopRequested) {
        result.status = RunStatus::Stopped;
        result.failedStage = step.stage;
        result.message = tr("Stopped.");
    } else if (timedOut) {
        result.status = RunStatus::TimedOut;
        result.failedStage = step.stage;
        result.message = compiling ? tr("The compiler timed out after %1 s.").arg(seconds(step.timeoutMs))
                                   : tr("Timed out after %1 s: the program was stopped "
                                        "(an infinite loop, or waiting for input?).")
                                         .arg(seconds(step.timeoutMs));
    } else if (limitHit) {
        result.status = RunStatus::OutputLimit;
        result.failedStage = RunStage::Run;
        result.message = tr("The program printed more than %1 KB and was stopped.")
                             .arg(current.outputLimit / 1024);
    } else if (compiling && (exitStatus != QProcess::NormalExit || exitCode != 0)) {
        result.status = RunStatus::CompileError;
        result.failedStage = RunStage::Compile;
        result.message = tr("%1 reported errors.").arg(QFileInfo(step.program).baseName());
        if (result.compileOutput.isEmpty())
            result.compileOutput = tr("(the compiler exited with code %1 and printed nothing)").arg(exitCode);
    } else if (compiling) {
        ++stepIndex;
        startStep();
        return;
    } else if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        result.status = RunStatus::RuntimeError;
        result.failedStage = RunStage::Run;
        result.message = exitStatus == QProcess::CrashExit
                             ? tr("The program crashed (exit code %1).").arg(exitCode)
                             : tr("The program exited with code %1.").arg(exitCode);
    } else {
        result.status = RunStatus::Ok;
        result.failedStage = RunStage::None;
        result.message = tr("Exited with code 0.");
    }
    finishLater(result);
}

void CodeRunner::finishLater(RunResult done)
{
    cleanUp();
    // Queued, so finished() never fires inside start() and callers can rely on the order.
    QTimer::singleShot(0, this, [this, done]() {
        running = false;
        emit finished(done);
    });
}

void CodeRunner::cleanUp()
{
    if (workDir) {
        // Windows can keep a just-killed program's files locked for a moment: try again a
        // little later, and removeStaleRunFolders() catches whatever is still left.
        const QString path = workDir->path();
        workDir->setAutoRemove(false);
        if (!workDir->remove()) {
            for (int delay : {500, 3000})
                QTimer::singleShot(delay, [path]() { QDir(path).removeRecursively(); });
        }
        workDir.reset();
    }
    if (dotnetLock) {
        dotnetLock->unlock();
        dotnetLock.reset();
    }
}

// Error messages name files by their full temporary path; only the file name is useful.
QString CodeRunner::cleanPaths(QString text) const
{
    QStringList dirs;
    if (workDir)
        dirs << workDir->path();
    if (current.language == Language::CSharp && !dotnetDir.isEmpty())
        dirs << dotnetDir;
    for (const QString& dir : dirs) {
        for (const QString& form : {QDir::toNativeSeparators(dir), QDir::fromNativeSeparators(dir)}) {
            text.replace(form + "\\", QString(), Qt::CaseInsensitive);
            text.replace(form + "/", QString(), Qt::CaseInsensitive);
        }
    }
    // dotnet build ends every message with " [<project>]".
    static const QRegularExpression project(R"( *\[[^\]\n]*Runner\.csproj\])");
    text.remove(project);
    return text;
}
